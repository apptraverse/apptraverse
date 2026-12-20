#include <atomic>
#include <chrono>
#include <csignal>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <optional>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "apptraverse/aether_connection.h"
#include "apptraverse/chat_session.h"
#include "profile_lease.h"

namespace {
namespace fs = std::filesystem;
using namespace std::chrono_literals;
using apptraverse::chat::ChatSession;
using apptraverse::chat::ChatView;
using apptraverse::chat::ParticipantView;
using apptraverse::chat::Presence;

std::atomic_flag interrupted;
void Interrupt(int) { interrupted.test_and_set(std::memory_order_relaxed); }

char const* Status(Presence presence) {
  switch (presence) {
    case Presence::Online: return "online";
    case Presence::Offline: return "offline";
    default: return "unknown";
  }
}

struct Input {
  std::mutex mutex;
  std::deque<std::string> lines;
  bool closed{};
};

std::shared_ptr<Input> ReadLines() {
  auto input = std::make_shared<Input>();
  std::thread([input] {
    for (std::string line; std::getline(std::cin, line);) {
      std::lock_guard lock{input->mutex};
      input->lines.push_back(std::move(line));
    }
    std::lock_guard lock{input->mutex};
    input->closed = true;
  }).detach();
  return input;
}

// Control commands use the running process's profile and leave stdin for text.
bool WriteFile(fs::path const& path, std::string const& text) {
  auto temp = path;
  temp += ".tmp";
  {
    std::ofstream file{temp, std::ios::binary};
    if (!(file << text)) return false;
    file.close();
    if (!file) return false;
  }
  std::error_code error;
  fs::rename(temp, path, error);
  return !error;
}

int Control(fs::path const& directory, std::string command) {
  if (!fs::is_directory(directory)) {
    std::cerr << "No running session for this profile\n";
    return 1;
  }
  std::random_device random;
  auto const stem = std::to_string(random()) + "-" + std::to_string(random());
  auto const request = directory / (stem + ".request");
  auto const reply = directory / (stem + ".reply");
  if (!WriteFile(request, command)) return 1;
  auto const deadline = std::chrono::steady_clock::now() + 8s;
  do {
    std::ifstream response{reply};
    std::string status;
    if (std::getline(response, status)) {
      std::string line;
      while (std::getline(response, line)) std::cout << line << '\n';
      response.close();
      fs::remove(reply);
      return status == "OK" ? 0 : 1;
    }
    std::this_thread::sleep_for(20ms);
  } while (std::chrono::steady_clock::now() < deadline);
  fs::remove(request);
  std::cerr << "Session did not answer\n";
  return 1;
}

void ProcessCommands(fs::path const& directory, ChatSession& session, bool host) {
  for (auto const& entry : fs::directory_iterator(directory)) {
    if (entry.path().extension() != ".request") continue;
    std::ifstream request{entry.path()};
    std::string command;
    std::getline(request, command);
    request.close();
    if (!fs::remove(entry.path())) continue;
    auto reply = entry.path();
    reply.replace_extension(".reply");
    auto finish = [reply](bool ok) {
      WriteFile(reply, ok ? "OK\n" : "ERROR\nCommand rejected\n");
    };
    if (host && command == "list") {
      auto const view = session.View();
      std::string result = "OK\n";
      for (auto const& peer : view.participants) {
        if (peer.uid != view.local_uid)
          result += peer.uid + "\t" + peer.name + "\t" + Status(peer.presence) + "\n";
      }
      WriteFile(reply, result);
    } else if (host && command.starts_with("disconnect ")) {
      session.RemoveParticipant(command.substr(11), std::move(finish));
    } else if (!host && command == "leave") {
      session.LeaveRoom(std::move(finish));
    } else {
      finish(false);
    }
  }
}

void ReportPeers(ChatView const& view, std::map<std::string, ParticipantView>& previous) {
  std::map<std::string, ParticipantView> current;
  for (auto const& peer : view.participants) {
    if (peer.uid == view.local_uid) continue;
    auto const found = previous.find(peer.uid);
    if (peer.initial_state_confirmed &&
        (found == previous.end() || !found->second.initial_state_confirmed)) {
      std::cout << "CONNECTED " << peer.uid << ' ' << peer.name << '\n';
    }
    if (found == previous.end() || found->second.presence != peer.presence) {
      std::cout << "PRESENCE " << peer.uid << ' ' << Status(peer.presence) << '\n';
    }
    current.emplace(peer.uid, peer);
  }
  for (auto const& [uid, peer] : previous) {
    if (!current.contains(uid)) std::cout << "DISCONNECTED " << uid << ' ' << peer.name << '\n';
  }
  previous = std::move(current);
}

int Run(fs::path const& profile, bool host, std::string name, std::string host_uid) {
  std::error_code error;
  bool const old_profile = fs::exists(profile / "replica" / "user.bin", error);
  if (error || old_profile) {
    std::cerr << (error ? "Cannot inspect replica profile: " + error.message()
                        : "This profile belongs to an earlier experiment. Choose a new profile.")
              << '\n';
    return 1;
  }
  fs::create_directories(profile, error);
  if (error) {
    std::cerr << "Cannot create profile: " << error.message() << '\n';
    return 1;
  }
  shared_text::ProfileLease lease{profile / "session.lock", error};
  if (error) {
    std::cerr << "Cannot acquire profile: " << error.message() << '\n';
    return 1;
  }
  auto const control = profile / "control";
  // Only the lease holder may reset this directory. Never replay commands
  // queued for a process that has since exited.
  fs::remove_all(control, error);
  if (!error) fs::create_directory(control, error);
  if (error) {
    std::cerr << "Cannot prepare session control: " << error.message() << '\n';
    return 1;
  }
  struct Cleanup {
    fs::path directory;
    ~Cleanup() {
      std::error_code error;
      fs::remove_all(directory, error);
    }
  } cleanup{control};

  std::signal(SIGINT, Interrupt);
  std::signal(SIGTERM, Interrupt);
#ifdef SIGBREAK
  std::signal(SIGBREAK, Interrupt);
#endif
  std::cout << std::unitbuf;
  std::atomic<bool> view_changed{true};
  ChatSession session{profile / "aether", std::move(name), [&] {
      view_changed.store(true, std::memory_order_release);
    }, {}, {},
      [](auto const& path) {
        return apptraverse::MakeAetherConnectionAdapters(path, "shared-text");
      }};
  session.EnableSharedText();
  session.SetReplicaStore(profile / "replica");
  session.Start();
  auto input = host ? ReadLines() : std::shared_ptr<Input>{};
  bool started = false;
  bool joined = false;
  std::string last_status;
  std::optional<Presence> last_host_presence;
  std::map<std::string, ParticipantView> peers;
  std::set<std::string> seen;
  ChatView view;
  while (!interrupted.test(std::memory_order_relaxed)) {
    bool const changed = view_changed.exchange(false, std::memory_order_acquire);
    if (changed) view = session.View();
    if (!view.status.empty() && view.status != last_status) {
      last_status = view.status;
      std::cerr << last_status << '\n';
    }
    if (view.status_code == apptraverse::chat::ChatStatus::OpenProfileFailed ||
        view.status_code == apptraverse::chat::ChatStatus::InitializationFailed) {
      session.Stop();
      return 1;
    }
    if (view.ready && !started) {
      started = true;
      if (host) {
        if (view.in_room && view.invite != view.local_uid) {
          std::cerr << "Profile belongs to a client session\n";
          session.Stop();
          return 1;
        }
        std::cout << "UID " << view.local_uid << '\n';
        if (!view.in_room) session.CreateRoom();
      } else if (!view.in_room) {
        session.JoinRoom(host_uid);
      } else if (view.invite != host_uid) {
        std::cerr << "Profile already belongs to another host\n";
        session.Stop();
        return 1;
      }
    }

    ProcessCommands(control, session, host);
    if (host && changed) ReportPeers(view, peers);
    if (!host && view.in_room && changed) {
      for (auto const& peer : view.participants) {
        if (peer.uid != host_uid) continue;
        if (last_host_presence != peer.presence) {
          std::cout << "PRESENCE " << peer.uid << ' ' << Status(peer.presence) << '\n';
          last_host_presence = peer.presence;
        }
        break;
      }
      for (auto const& record : view.message_records) {
        if (!seen.insert(record.id).second) continue;
        if (record.received_at_utc_us && record.sent_at_utc_us != 0) {
          auto const elapsed = *record.received_at_utc_us -
                               static_cast<std::int64_t>(record.sent_at_utc_us);
          std::cout << "APPEND " << elapsed << " us " << record.text << '\n';
        } else {
          std::cout << "SNAPSHOT " << record.text << '\n';
        }
      }
      joined = true;
    } else if (!host && !view.in_room && joined) {
      std::cout << "LEFT\n";
      break;
    }

    if (host && view.in_room) {
      std::deque<std::string> lines;
      bool closed;
      {
        std::lock_guard lock{input->mutex};
        lines.swap(input->lines);
        closed = input->closed;
      }
      for (auto& line : lines) {
        session.AppendText(std::move(line), [](bool ok) {
          if (!ok) std::cerr << "Append rejected\n";
        });
      }
      if (closed) break;
    }
    std::this_thread::sleep_for(10ms);
  }
  session.Stop();
  return 0;
}
}  // namespace

int RunCommand(std::vector<std::string> const& args) {
  if (args.size() >= 3) {
    std::string_view const mode = args[1];
    fs::path const profile =
        fs::absolute(fs::path{std::u8string{args[2].begin(), args[2].end()}});
    if (mode == "host" && args.size() == 3) return Run(profile, true, "Host", {});
    if (mode == "join" && args.size() == 5 && !args[4].empty())
      return Run(profile, false, args[4], args[3]);
    if (mode == "list" && args.size() == 3) return Control(profile / "control", "list");
    if (mode == "leave" && args.size() == 3) return Control(profile / "control", "leave");
    if (mode == "disconnect" && args.size() == 4)
      return Control(profile / "control", "disconnect " + args[3]);
  }

  std::cerr << "Usage: shared_text host PROFILE\n"
               "       shared_text join PROFILE HOST_UID NAME\n"
               "       shared_text list HOST_PROFILE\n"
               "       shared_text disconnect HOST_PROFILE CLIENT_UID\n"
               "       shared_text leave CLIENT_PROFILE\n";
  return 2;
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
  SetConsoleCP(CP_UTF8);
  SetConsoleOutputCP(CP_UTF8);
  std::vector<std::string> args;
  args.reserve(argc);
  for (int i = 0; i < argc; ++i) {
    auto const value = std::filesystem::path{argv[i]}.u8string();
    args.emplace_back(value.begin(), value.end());
  }
  return RunCommand(args);
}
#else
int main(int argc, char** argv) {
  return RunCommand({argv, argv + argc});
}
#endif
