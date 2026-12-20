#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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
using apptraverse::chat::ChatSession;

constexpr auto kCommandTimeout = std::chrono::seconds{30};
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
  std::string message;
};

bool ParseOptions(int argc, char** argv, DemoOptions& options) {
  for (int i = 1; i < argc; ++i) {
    std::string_view const argument{argv[i]};
    if (++i >= argc) return false;
    if (argument == "--name") options.name = argv[i];
    else if (argument == "--join") options.host_uid = argv[i];
    else if (argument == "--send") options.message = argv[i];
    else return false;
  }
  return options.host_uid.empty() ? options.message.empty()
                                  : managed::ValidUid(options.host_uid);
}

bool SeedCheckpoint(fs::path const& replica, fs::path const& checkpoint,
                    std::vector<std::uint8_t> const& bytes) {
  std::error_code error;
  fs::create_directories(replica.parent_path(), error);
  if (error || !fs::create_directory(replica, error)) return false;
  fs::create_directories(checkpoint.parent_path(), error);
  if (error) return false;
  if (bytes.empty()) return true;
  std::ofstream output{checkpoint, std::ios::binary};
  output.write(reinterpret_cast<char const*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  output.close();
  return static_cast<bool>(output);
}

struct Checkpoint {
  std::vector<std::uint8_t> bytes;
  std::vector<managed::Packet> packets;
};

std::optional<Checkpoint> CollectCheckpoint(fs::path const& file, managed::IpcChannel& channel,
                                            bool include_output) {
  std::error_code error;
  auto const size = fs::file_size(file, error);
  if (error || size == 0 || size > managed::kMaxState) return std::nullopt;
  Checkpoint checkpoint;
  checkpoint.bytes.resize(size);
  std::ifstream input{file, std::ios::binary};
  input.read(reinterpret_cast<char*>(checkpoint.bytes.data()), static_cast<std::streamsize>(size));
  if (!input) return std::nullopt;
  if (include_output) checkpoint.packets = channel.TakeOutput();
  return checkpoint;
}

bool Serve(ChatSession& session, std::shared_ptr<managed::IpcChannel> const& channel,
           fs::path const& file, managed::Command command, std::FILE& output) {
  auto result = std::make_shared<std::promise<std::optional<Checkpoint>>>();
  auto done = result->get_future();
  bool const ready = command.operation == managed::Operation::Initialize;
  std::optional<managed::Packet> packet;
  if (command.operation == managed::Operation::Deliver) packet = std::move(command.data);
  if (!channel->Submit(std::move(packet), [&session, channel, file, result, ready](bool delivered) {
        if (!delivered) {
          result->set_value(std::nullopt);
          return;
        }
        session.Checkpoint([channel, file, result, ready](bool saved) {
          result->set_value(saved ? CollectCheckpoint(file, *channel, !ready) : std::nullopt);
        });
      })) return false;
  if (done.wait_for(kCommandTimeout) != std::future_status::ready) return false;
  auto checkpoint = done.get();
  return checkpoint && managed::WriteCheckpoint(output, ready, checkpoint->bytes, checkpoint->packets);
}

bool Run(DemoOptions const& options, std::FILE& input, std::FILE& output,
         fs::path const& work) {
  managed::Command command;
  if (managed::ReadCommand(input, command) != managed::ReadResult::Command ||
      command.operation != managed::Operation::Initialize) return false;

  auto const profile = work / "profile";
  auto const replica = work / "replica";
  auto const checkpoint = replica / "local" / "chat-checkpoint" / "user.bin";
  if (!SeedCheckpoint(replica, checkpoint, command.data.bytes)) return false;
  auto const endpoint = std::move(command.data.uid);
  command.data = {};

  std::mutex mutex;
  std::condition_variable changed;
  std::set<std::string> displayed_messages;
  bool send_submitted = false;
  auto channel = std::make_shared<managed::IpcChannel>();
  ChatSession session{profile, options.name, [&] {
    if (!options.host_uid.empty()) {
      auto const view = session.View();
      for (auto const& message : view.message_records) {
        if (displayed_messages.insert(message.id).second)
          std::cerr << "CHAT_MESSAGE " << std::quoted(message.author_uid) << ' '
                    << std::quoted(message.text) << '\n';
      }
      if (view.ready && view.in_room && !options.message.empty() && !send_submitted) {
        send_submitted = true;
        session.Send(options.message, [](bool sent) {
          std::cerr << (sent ? "CHAT_SENT\n" : "CHAT_SEND_FAILED\n");
        });
      }
    }
    std::lock_guard lock{mutex};
    changed.notify_one();
  }, {}, {}, [&endpoint, &channel](auto const&) { return managed::MakeIpcAdapters(endpoint, channel); }};
  session.SetReplicaStore(replica);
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
  }

  if (!Serve(session, channel, checkpoint, std::move(command), output)) return false;
  while (managed::ReadCommand(input, command) == managed::ReadResult::Command) {
    auto const operation = command.operation;
    if (operation == managed::Operation::Initialize ||
        !Serve(session, channel, checkpoint, std::move(command), output)) return false;
    if (operation == managed::Operation::Stop) return true;
  }
  return false;
}

}  // namespace

int main(int argc, char** argv) {
  DemoOptions options;
  if (!ParseOptions(argc, argv, options)) {
    std::cerr << "Usage: shared_node_chat_managed [--name NAME] [--join HOST_UID [--send MESSAGE]]\n";
    return 2;
  }
  auto output = OpenWireOutput();
  auto const* work = std::getenv("APPTRAVERSE_MANAGED_WORK");
  if (!output || !Run(options, *stdin, *output, work && *work ? work : "/work")) {
    std::cerr << "Managed SharedNode failed to complete its checkpoint protocol\n";
    return 1;
  }
}
