// SPDX-License-Identifier: Apache-2.0
#include <charconv>
#include <chrono>
#include <csignal>
#include <iostream>
#include <optional>
#include <thread>
#include <vector>

#include "apptraverse/aether_connection.h"

namespace {
using namespace apptraverse;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr std::size_t kMaxFrame = 512 * 1024;
bool IsHex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }

bool IsUid(std::string_view value) {
  if (value.size() != 36 || value == "00000000-0000-0000-0000-000000000000") return false;
  for (std::size_t index = 0; index < value.size(); ++index) {
    const auto separator = index == 8 || index == 13 || index == 18 || index == 23;
    if (separator ? value[index] != '-' : !IsHex(value[index])) return false;
  }
  return true;
}

volatile std::sig_atomic_t stopped = 0;
void Stop(int) { stopped = 1; }

int Fail(std::string_view error) {
  std::cerr << error << '\n';
  return 1;
}

bool ParseLoopback(std::string_view port, std::string_view hex,
                   AetherLoopbackRegistration& loopback) {
  auto parsed = std::from_chars(port.data(), port.data() + port.size(), loopback.port);
  if (parsed.ec != std::errc{} || parsed.ptr != port.data() + port.size() ||
      !loopback.port || hex.size() != 64) return false;
  auto& key = loopback.signing_key.emplace();
  for (auto& byte : key) {
    parsed = std::from_chars(hex.data(), hex.data() + 2, byte, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != hex.data() + 2) return false;
    hex.remove_prefix(2);
  }
  return true;
}

std::unique_ptr<IConnectionTransport> Connect(const char* profile, const char* parent,
                                              const AetherLoopbackRegistration& loopback,
                                              std::string peer = {}) {
  auto only_peer = [peer = std::move(peer)](const std::string& source) {
    return peer.empty() || source == peer;
  };
  return MakeDirectAetherTransport(OpenAetherConnection(
      profile, "state-copy", {}, true, true, {}, parent, std::move(only_peer),
      AetherStreamRouting::CloudRelay, loopback));
}

bool Tick(IConnectionTransport& transport) {
  transport.Service(ReadConnectionTime());
  return transport.Phase() != TransportPhase::Failed;
}

bool Ready(IConnectionTransport& transport) {
  const auto deadline = Clock::now() + 125s;
  while (!stopped && Clock::now() < deadline) {
    if (!Tick(transport)) {
      Fail("Aether connection failed");
      return false;
    }
    if (transport.Ready() && transport.Phase() == TransportPhase::Connected) return true;
    std::this_thread::sleep_for(10ms);
  }
  if (!stopped) Fail("Aether connection timed out");
  return false;
}

int Prove(const char* profile, const char* parent, const std::string& verifier,
          const AetherLoopbackRegistration& loopback) {
  std::string nonce;
  if (!IsUid(verifier) || !std::getline(std::cin, nonce) || nonce.size() != 64 ||
      nonce.find_first_not_of("0123456789abcdef") != std::string::npos)
    return Fail("Expected an Accounts verifier and a 64-digit nonce");
  std::optional<bool> written;
  auto connection = OpenAetherConnection(
      profile, "state-copy", {}, true, true, {}, parent,
      [verifier](const std::string& peer) { return peer == verifier; },
      AetherStreamRouting::CloudRelay, loopback);
  auto transport = MakeDirectAetherTransport(connection);
  if (!Ready(*transport))
    return Fail("Accounts transport unavailable");
  if (!SendAetherServiceMessage(*connection, verifier, nonce, [&](bool ok) { written = ok; }))
    return Fail("Accounts proof was not admitted");
  const auto deadline = Clock::now() + 12s;
  while (!written && !stopped && Clock::now() < deadline && Tick(*transport)) {
    std::this_thread::sleep_for(10ms);
  }
  return written.value_or(false) ? 0 : Fail("Accounts proof write failed or timed out");
}

int Request(const char* profile, const char* parent, const std::string& service_uid,
            const AetherLoopbackRegistration& loopback) {
  if (!IsUid(service_uid)) return Fail("Invalid service UID");
  std::string frame;
  if (!std::getline(std::cin, frame)) return Fail("Expected one SC1 line on stdin");
  if (frame.ends_with('\r')) frame.pop_back();
  if (frame.size() < 41 || frame.size() > kMaxFrame || !frame.starts_with("SC1\t") ||
      !IsUid(std::string_view{frame}.substr(4, 36)) || frame[40] != '\t')
    return Fail("Invalid SC1 request prefix or size");
  const auto prefix = frame.substr(0, 41);
  std::string reply;
  auto transport = Connect(profile, parent, loopback, service_uid);
  if (!Ready(*transport)) return 1;

  transport->SetReceiver([&](const auto& source, const auto& bytes) {
    if (source != service_uid || bytes.size() <= prefix.size() || bytes.size() > kMaxFrame) return;
    const std::string_view received{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    if (received.starts_with(prefix)) reply = received;
  });
  const std::vector<std::uint8_t> bytes{frame.begin(), frame.end()};
  bool submitted = false;
  auto next_attempt = Clock::now();
  const auto deadline = Clock::now() + 30s;
  while (reply.empty() && !stopped && Clock::now() < deadline && Tick(*transport)) {
    const auto now = Clock::now();
    if (reply.empty() && now >= next_attempt && transport->Send(service_uid, bytes)) {
      submitted = true;
      next_attempt = now + 5s;
    }
    std::this_thread::sleep_for(10ms);
  }
  transport->SetReceiver({});
  if (reply.empty()) {
    if (submitted) return Fail("No reply; request outcome unknown");
    return Fail("Request was not admitted by Aether transport");
  }
  std::cout << reply << '\n';
  const std::string_view status{reply.data() + prefix.size(), reply.size() - prefix.size()};
  return status == "OK" || status.starts_with("OK\t") ? 0 : 3;
}
}  // namespace

int main(int argc, char* argv[]) {
  std::signal(SIGINT, Stop);
  std::signal(SIGTERM, Stop);
  AetherLoopbackRegistration loopback;
  if (argc > 1 && std::string_view{argv[1]} == "--loopback") {
    if (argc < 5 || !ParseLoopback(argv[2], argv[3], loopback)) {
      std::cerr << "Expected --loopback PORT ROOT_PUBLIC_KEY_HEX\n";
      return 2;
    }
    argc -= 3;
    argv += 3;
  }
  const std::string_view command = argc > 1 ? argv[1] : "";
  if ((command == "identity" || command == "request" || command == "prove") &&
      argc >= 4 && !IsUid(argv[3]))
    return Fail("Explicit registration parent UID required");
  if (command == "identity" && argc == 4) {
    auto transport = Connect(argv[2], argv[3], loopback);
    if (!Ready(*transport)) return 1;
    std::cout << transport->EndpointId() << '\n';
    return 0;
  }
  if (command == "prove" && argc == 5) return Prove(argv[2], argv[3], argv[4], loopback);
  if (command == "request" && argc == 5) return Request(argv[2], argv[3], argv[4], loopback);
  std::cerr << "Snapshots client\n"
               "Usage: apptraverse_state_copy identity PROFILE REGISTRATION_PARENT_UID\n"
               "       apptraverse_state_copy prove PROFILE PARENT VERIFIER_UID < nonce\n"
               "       apptraverse_state_copy request PROFILE REGISTRATION_PARENT_UID SERVICE_UID < frame\n"
               "For an isolated registrar, prefix network commands with --loopback PORT ROOT_PUBLIC_KEY_HEX\n";
  return 2;
}
