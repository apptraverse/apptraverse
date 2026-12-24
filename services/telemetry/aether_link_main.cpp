// SPDX-License-Identifier: Apache-2.0
#include <cerrno>
#include <charconv>
#include <fstream>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <regex>
#include <string_view>
#include <thread>
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>

#include "apptraverse/aether_connection.h"

namespace {
constexpr std::size_t kMaxFrame = 16384;
constexpr std::string_view kHex = "0123456789abcdef";

bool ValidUid(std::string const& uid) {
  static const std::regex pattern{"[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}"};
  return uid != "00000000-0000-0000-0000-000000000000" && std::regex_match(uid, pattern);
}

bool Parse(std::string const& line, std::string& peer, std::vector<std::uint8_t>& data) {
  if (line.size() < 39 || line[36] != ' ' || (line.size() - 37) % 2 ||
      line.size() > 37 + kMaxFrame * 2) return false;
  peer = line.substr(0, 36);
  if (!ValidUid(peer)) return false;
  data.clear();
  for (std::size_t i = 37; i < line.size(); i += 2) {
    auto hi = kHex.find(line[i]);
    auto lo = kHex.find(line[i + 1]);
    if (hi == kHex.npos || lo == kHex.npos) return false;
    data.push_back(static_cast<std::uint8_t>(hi * 16 + lo));
  }
  return true;
}

void Emit(std::string const& source, std::vector<std::uint8_t> const& bytes) {
  if (bytes.empty() || bytes.size() > kMaxFrame) return;
  std::string line = source + ' ';
  for (auto byte : bytes) {
    line += kHex[byte >> 4];
    line += kHex[byte & 15];
  }
  std::cout << line << std::endl;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc != 6 || !ValidUid(argv[1]) ||
      (std::string_view{argv[3]} != "client" && std::string_view{argv[3]} != "service")) {
    std::cerr << "Usage: apptraverse_telemetry_link PARENT_UID PROFILE client|service REG_PORT ROOT_PUBLIC_KEY_HEX_OR_DASH\n";
    return 2;
  }
  std::string_view port_text{argv[4]};
  std::uint16_t port{};
  auto parsed = std::from_chars(port_text.data(), port_text.data() + port_text.size(), port);
  if (parsed.ec != std::errc{} || parsed.ptr != port_text.data() + port_text.size()) return 2;
  apptraverse::AetherLoopbackRegistration loopback{port, {}};
  std::string_view public_key{argv[5]};
  if (public_key != "-") {
    if (!port || public_key.size() != 64) return 2;
    auto& key = loopback.signing_key.emplace();
    for (std::size_t i = 0; i < key.size(); ++i) {
      auto hi = kHex.find(public_key[i * 2]);
      auto lo = kHex.find(public_key[i * 2 + 1]);
      if (hi == kHex.npos || lo == kHex.npos) return 2;
      key[i] = static_cast<std::uint8_t>(hi * 16 + lo);
    }
  }
  umask(0077);
  auto path = std::filesystem::path{argv[2]};
  std::filesystem::create_directories(path);
  auto lock = open((path / ".telemetry.lock").c_str(), O_CREAT | O_NOFOLLOW | O_RDONLY, 0600);
  if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB) < 0 ||
      fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK) < 0) {
    std::cerr << "Telemetry profile lock or input unavailable\n";
    return 1;
  }
  auto config_path = path / "network";
  auto config = std::string{argv[1]} + " " + argv[3] + " " + std::to_string(port) + " " + argv[5];
  if (std::filesystem::exists(config_path)) {
    std::ifstream file{config_path};
    std::string stored;
    if (!std::getline(file, stored) || stored != config) {
      std::cerr << "Profile belongs to a different Telemetry configuration\n";
      return 2;
    }
  } else {
    if (std::filesystem::exists(path / "identity")) {
      std::cerr << "Use a new Telemetry profile\n";
      return 2;
    }
    std::ofstream file{config_path};
    file << config << '\n';
    file.close();
    if (!file) return 1;
  }
  // Own the SDK process-local telemetry sink. An empty Keeper UID disables upload.
  auto link = apptraverse::MakeDirectAetherTransport(apptraverse::OpenAetherConnection(
      path / "identity", std::string{"apptraverse-telemetry-"} + argv[3], {}, true, true,
      {}, argv[1], {}, apptraverse::AetherStreamRouting::CloudRelay, loopback));
  bool ready = false;
  std::string input, peer;
  std::vector<std::uint8_t> data;
  while (true) {
    link->Service(apptraverse::ReadConnectionTime());
    auto const phase = link->Phase();
    if (phase == apptraverse::TransportPhase::Failed) {
      std::cerr << "Aether identity selection failed\n";
      return 1;
    }
    if (!ready && link->Ready()) {
      link->SetReceiver(Emit);
      ready = true;
      std::cout << "UID " << link->EndpointId() << std::endl;
    }
    auto newline = input.find('\n');
    if (newline != std::string::npos) {
      if (!Parse(input.substr(0, newline), peer, data)) return 2;
      if (phase == apptraverse::TransportPhase::Connected && link->SendTransient(peer, data))
        input.erase(0, newline + 1);
    } else {
      char chunk[4096];
      auto count = read(STDIN_FILENO, chunk, sizeof chunk);
      if (count == 0) return input.empty() ? 0 : 2;
      if (count > 0) input.append(chunk, static_cast<std::size_t>(count));
      if (count < 0 && errno != EAGAIN && errno != EINTR) return 1;
      if (input.size() > 38 + kMaxFrame * 2 + sizeof chunk) return 2;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds{5});
  }
}
