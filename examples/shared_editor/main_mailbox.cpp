#include "editor_mailbox.h"
#include "../update_lab/wire.h"

#include <charconv>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include "apptraverse/aether_connection.h"
#include "apptraverse/connection_runtime.h"
#include "apptraverse/noninteractive_crt.h"

namespace {
volatile std::sig_atomic_t stop_requested = 0;
void Signal(int) { stop_requested = 1; }
char const* usage =
    "Usage: shared_editor_mailbox_headless --profile PATH [--store PATH]\n"
    "       [--run-for-ms N] [--ready-timeout-ms N]\n"
    "Registers an ordinary native Æther endpoint and serves its persistent\n"
    "addressed editor mailbox until Ctrl+C/SIGTERM. Default store: PROFILE/mailbox.\n"
    "Publications are JSON lines: ready, uid, stored, delivered, pending.\n"
    "Exit codes: 0 clean stop; 2 usage; 3 directory; 4 connection; 5 mailbox.\n";
bool Number(std::string const& text, std::uint64_t& value) {
  auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  return !text.empty() && parsed.ec == std::errc{} &&
      parsed.ptr == text.data() + text.size() && value > 0 && value <= 86400000;
}
}

int main(int argc, char** argv) {
  using namespace apptraverse;
  using namespace apptraverse::example::shared_editor;
  EnableNoninteractiveCrt();
  if (argc == 2 && std::string{argv[1]} == "--help") {
    std::cout << usage;
    return 0;
  }
  std::filesystem::path profile, store;
  std::uint64_t run_for_ms = 0, ready_timeout_ms = 30000;
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (++i >= argc) { std::cerr << usage; return 2; }
    std::string value = argv[i];
    if (arg == "--profile") profile = std::filesystem::u8path(value);
    else if (arg == "--store") store = std::filesystem::u8path(value);
    else if (arg == "--run-for-ms") {
      if (!Number(value, run_for_ms)) { std::cerr << usage; return 2; }
    } else if (arg == "--ready-timeout-ms") {
      if (!Number(value, ready_timeout_ms)) { std::cerr << usage; return 2; }
    } else { std::cerr << usage; return 2; }
  }
  if (profile.empty()) { std::cerr << usage; return 2; }
  if (store.empty()) store = profile / "mailbox";
  std::error_code error;
  profile = std::filesystem::absolute(profile, error);
  if (error) { std::cerr << "Cannot resolve SDK profile\n"; return 3; }
  store = std::filesystem::absolute(store, error);
  if (error) { std::cerr << "Cannot resolve mailbox store\n"; return 3; }
  std::filesystem::create_directories(profile, error);
  if (error) { std::cerr << "Cannot create SDK profile\n"; return 3; }
  std::filesystem::create_directories(store, error);
  if (error) { std::cerr << "Cannot create mailbox store\n"; return 3; }
  update_lab::FileLock profile_lock{profile / "editor-mailbox.lock"};
  if (!profile_lock.acquired()) {
    std::cerr << "Mailbox SDK profile is already open\n";
    return 3;
  }

  std::signal(SIGINT, Signal);
  std::signal(SIGTERM, Signal);
  auto adapters = MakeAetherConnectionAdapters(profile / "sdk", "shared-editor-mailbox");
  if (!adapters.transport || !adapters.presence) {
    std::cerr << "Connection adapters unavailable\n";
    return 4;
  }
  ConnectionRuntime connection{std::move(adapters)};
  auto& transport = connection.Transport();
  std::unique_ptr<EditorMailboxService> service;
  MailboxStats last{};
  bool published = false;
  auto const start = std::chrono::steady_clock::now();
  std::cout << "{\"type\":\"mailbox\",\"ready\":false}" << std::endl;
  while (!stop_requested) {
    auto const elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();
    if (run_for_ms && static_cast<std::uint64_t>(elapsed) >= run_for_ms) {
      if (!service) { std::cerr << "Mailbox did not become ready\n"; return 4; }
      break;
    }
    auto const time = ReadConnectionTime();
    connection.Service(time);
    if (transport.Phase() == TransportPhase::Failed) {
      std::cerr << "Native Æther connection failed\n";
      return 4;
    }
    if (!service && transport.Ready())
      service = std::make_unique<EditorMailboxService>(transport, store);
    if (!service && static_cast<std::uint64_t>(elapsed) >= ready_timeout_ms) {
      std::cerr << "Native Æther registration timed out\n";
      return 4;
    }
    if (service) {
      service->Service(time.monotonic_us);
      if (service->failed()) {
        std::cerr << "Mailbox native storage/protocol failure\n";
        return 5;
      }
      auto const stats = service->Stats();
      if (!published || stats != last) {
        std::cout << "{\"type\":\"mailbox\",\"ready\":true,\"uid\":\""
            << transport.EndpointId() << "\",\"stored\":" << stats.stored
            << ",\"delivered\":" << stats.delivered << ",\"pending\":"
            << stats.pending << "}" << std::endl;
        published = true;
        last = stats;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds{10});
  }
  std::cout << "{\"type\":\"stopped\",\"signal\":"
            << (stop_requested ? "true" : "false") << "}" << std::endl;
  return 0;
}
