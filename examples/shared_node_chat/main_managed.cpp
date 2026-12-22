#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <unistd.h>

#include "apptraverse/chat_session.h"
#include "apptraverse/managed_ipc.h"

namespace {

namespace fs = std::filesystem;
namespace managed = apptraverse::managed;
using apptraverse::chat::ChatMessageView;
using apptraverse::chat::ChatSession;
using apptraverse::chat::ChatView;

constexpr auto kCommandTimeout = std::chrono::seconds{30};
#ifdef APPTRAVERSE_MANAGED_CHAT_REACTIONS
constexpr bool kReactions = true;
#else
constexpr bool kReactions = false;
#endif

struct CloseFile {
  void operator()(std::FILE* file) const { std::fclose(file); }
};
using Output = std::unique_ptr<std::FILE, CloseFile>;

Output OpenWireOutput() {
  int const wire = ::dup(STDOUT_FILENO);
  if (wire < 0) return {};
  // Model and SDK diagnostics must never be interpreted as protocol bytes.
  auto* file = ::dup2(STDERR_FILENO, STDOUT_FILENO) < 0 ? nullptr : ::fdopen(wire, "wb");
  if (!file) ::close(wire);
  return Output{file};
}

struct DemoOptions {
  std::string name = "Managed Chat";
  std::string host_uid;
  std::string replica_uid;
  std::string message;
  std::string react_to;
  bool like = false;
  bool inspect_state = false;
};

bool ParseOptions(int argc, char** argv, DemoOptions& options) {
  if (auto const* host = std::getenv("APPTRAVERSE_APP_CHAT_JOIN_UID"))
    options.host_uid = host;
  if (auto const* replica = std::getenv("APPTRAVERSE_APP_CHAT_REPLICA_UID"))
    options.replica_uid = replica;
  for (int i = 1; i < argc; ++i) {
    std::string_view const argument{argv[i]};
    if (argument == "--inspect-state") {
      options.inspect_state = true;
      continue;
    }
    if (++i >= argc) return false;
    if (argument == "--name") options.name = argv[i];
    else if (argument == "--join") options.host_uid = argv[i];
    else if (argument == "--replica") options.replica_uid = argv[i];
    else if (argument == "--send") options.message = argv[i];
    else if (kReactions && argument == "--react-to") options.react_to = argv[i];
    else if (kReactions && argument == "--reaction" && std::string_view{argv[i]} == "like")
      options.like = true;
    else return false;
  }
  if (options.like != !options.react_to.empty()) return false;
  if (!options.replica_uid.empty() &&
      (!options.host_uid.empty() || !managed::ValidUid(options.replica_uid))) return false;
  return options.host_uid.empty() ? options.message.empty() && !options.like
                                  : managed::ValidUid(options.host_uid);
}

// Keep the established TextEvent and checkpoint schema. Version one renders
// the authored event as a readable text message.
constexpr std::string_view kLikePrefix{"Liked a message ["};

std::string_view LikedMessageId(std::string_view text) {
  if (!text.starts_with(kLikePrefix) || !text.ends_with(']')) return {};
  auto const id = text.substr(kLikePrefix.size(), text.size() - kLikePrefix.size() - 1);
  if (id.size() <= managed::kUidSize + 1 || id[managed::kUidSize] != ':' ||
      !managed::ValidUid(id.substr(0, managed::kUidSize))) return {};
  auto const number = id.substr(managed::kUidSize + 1);
  if (!std::ranges::all_of(number, [](char c) { return c >= '0' && c <= '9'; }))
    return {};
  return id;
}

void DisplayMessages(ChatView const& view, std::set<std::string>& displayed) {
  for (auto const& message : view.message_records) {
    if (displayed.contains(message.id)) continue;
    if constexpr (kReactions) {
      if (auto const target_id = LikedMessageId(message.text); !target_id.empty()) {
        auto const target = std::ranges::find(view.message_records, target_id, &ChatMessageView::id);
        if (target == view.message_records.end()) continue;
        displayed.insert(message.id);
        std::cerr << "CHAT_REACTION " << std::quoted(message.author_uid) << ' '
                  << std::quoted(target->text) << " \"like\"\n";
        continue;
      }
    }
    displayed.insert(message.id);
    std::cerr << "CHAT_MESSAGE " << std::quoted(message.author_uid) << ' '
              << std::quoted(message.text) << '\n';
  }
}

void SubmitLike(ChatSession& session, ChatView const& view,
                std::string const& target_text, bool& submitted) {
  auto const target = std::ranges::find_if(view.message_records, [&](auto const& message) {
    return message.text == target_text && LikedMessageId(message.text).empty();
  });
  if (target == view.message_records.end()) return;
  submitted = true;
  auto payload = std::string{kLikePrefix} + target->id + ']';
  auto const already_liked = std::ranges::any_of(view.message_records, [&](auto const& message) {
    return message.author_uid == view.local_uid && message.text == payload;
  });
  if (already_liked) {
    std::cerr << "CHAT_REACTION_SENT\n";
    return;
  }
  session.Send(std::move(payload), [](bool sent) {
    std::cerr << (sent ? "CHAT_REACTION_SENT\n" : "CHAT_REACTION_FAILED\n");
  });
}

struct Checkpoint {
  std::vector<std::uint8_t> bytes;
  std::vector<managed::Packet> packets;
};

bool Serve(ChatSession& session, std::shared_ptr<managed::IpcChannel> const& channel,
           managed::Command command, std::FILE& output, bool allow_empty) {
  auto result = std::make_shared<std::promise<std::optional<Checkpoint>>>();
  auto done = result->get_future();
  bool const ready = command.operation == managed::Operation::Initialize;
  auto const mode = ready || command.operation == managed::Operation::Stop
      ? ChatSession::CheckpointMode::Save : ChatSession::CheckpointMode::InspectSaved;
  std::optional<managed::Packet> packet;
  if (command.operation == managed::Operation::Deliver) packet = std::move(command.data);
  if (!channel->Submit(std::move(packet), [&session, channel, result, ready, mode,
                                          allow_empty](bool delivered) {
        if (!delivered) {
          result->set_value(std::nullopt);
          return;
        }
        session.CheckpointState([channel, result, ready, allow_empty](auto state) {
          if (!state || (!allow_empty && state->empty()) || state->size() > managed::kMaxState) {
            result->set_value(std::nullopt);
            return;
          }
          Checkpoint checkpoint{std::move(*state), {}};
          if (!ready) checkpoint.packets = channel->TakeOutput();
          result->set_value(std::move(checkpoint));
        }, mode);
      })) return false;
  if (done.wait_for(kCommandTimeout) != std::future_status::ready) return false;
  auto checkpoint = done.get();
  return checkpoint && managed::WriteCheckpoint(output, ready, checkpoint->bytes, checkpoint->packets);
}

bool Run(DemoOptions const& options, std::FILE& input, std::FILE& output,
         bool wait_for_commit) {
  managed::Command command;
  if (managed::ReadCommand(input, command) != managed::ReadResult::Command ||
      command.operation != managed::Operation::Initialize) return false;

  bool const has_saved_checkpoint = !command.data.bytes.empty();
  auto const endpoint = std::move(command.data.uid);
  if (endpoint == options.host_uid || endpoint == options.replica_uid) return false;

  std::mutex mutex;
  std::condition_variable changed;
  std::set<std::string> displayed_messages;
  bool send_submitted = false;
  bool reaction_submitted = false;
  auto channel = std::make_shared<managed::IpcChannel>();
  ChatSession session{{}, options.name, [&] {
    if (!options.host_uid.empty() || options.inspect_state) {
      auto const view = session.View();
      DisplayMessages(view, displayed_messages);
      if (view.ready && view.in_room && !options.message.empty() && !send_submitted) {
        send_submitted = true;
        session.Send(options.message, [](bool sent) {
          std::cerr << (sent ? "CHAT_SENT\n" : "CHAT_SEND_FAILED\n");
        });
      }
      if constexpr (kReactions) {
        if (view.ready && view.in_room && options.like && !reaction_submitted)
          SubmitLike(session, view, options.react_to, reaction_submitted);
      }
    }
    std::lock_guard lock{mutex};
    changed.notify_one();
  }, {}, {}, [&endpoint, &channel](auto const&) { return managed::MakeIpcAdapters(endpoint, channel); }};
  if (!session.ConfigureCheckpointsFromEnvironment()) {
    std::cerr << "Invalid shared node checkpoint interval\n";
    return false;
  }
  session.SetReplicaState(std::move(command.data.bytes));
  command.data = {};
  session.EnableManagedRoomRelay();
  if (!options.replica_uid.empty()) session.SetManagedRoomReplica(options.replica_uid);
  bool const allow_empty = !session.CheckpointWritesEnabled() && !has_saved_checkpoint;
  session.Start();
  auto wait_for_graph = [&](bool require_room) {
    std::unique_lock lock{mutex};
    return changed.wait_for(lock, kCommandTimeout, [&] {
      auto const view = session.View();
      return view.failed || (view.ready && (!require_room || view.in_room));
    }) && !session.View().failed;
  };
  if (!wait_for_graph(false)) return false;
  if (options.host_uid.empty()) {
    if (!session.View().in_room) session.CreateRoom();
    if (!wait_for_graph(true)) return false;
  } else if (!session.View().in_room) {
    session.JoinRoom(options.host_uid);
  } else if (session.View().invite != options.host_uid) {
    return false;
  }

  std::uint64_t revision = 1;
  auto const exchange = [&](managed::Command request) {
    return Serve(session, channel, std::move(request), output, allow_empty) &&
           (!wait_for_commit || managed::ReadCommit(input, revision++));
  };
  if (!exchange(std::move(command))) return false;
  while (managed::ReadCommand(input, command) == managed::ReadResult::Command) {
    auto const operation = command.operation;
    if (operation == managed::Operation::Initialize ||
        !exchange(std::move(command))) return false;
    if (operation == managed::Operation::Stop) return true;
  }
  return false;
}

}  // namespace

int main(int argc, char** argv) {
  DemoOptions options;
  if (!ParseOptions(argc, argv, options)) {
    std::cerr << "Usage: " << fs::path{argv[0]}.filename().string()
              << " [--name NAME] [--inspect-state] [--replica UID | --join HOST_UID [--send MESSAGE]";
    if constexpr (kReactions) std::cerr << " [--react-to MESSAGE --reaction like]";
    std::cerr << "]\n";
    return 2;
  }
  auto output = OpenWireOutput();
  auto const* state_ipc = std::getenv("APPTRAVERSE_MANAGED_STATE_IPC");
  bool const wait_for_commit = state_ipc && std::string_view{state_ipc} == "1";
  if (!output || !Run(options, *stdin, *output, wait_for_commit)) {
    std::cerr << "Managed SharedNode failed to complete its checkpoint protocol\n";
    return 1;
  }
}
