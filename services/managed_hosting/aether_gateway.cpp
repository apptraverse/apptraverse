// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <memory>
#include <string_view>
#include <thread>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apptraverse/aether_connection.h"

namespace {
using Bytes = std::vector<std::uint8_t>;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr std::size_t kMaxFrame = 768 * 1024;
constexpr std::size_t kRequestIdSize = 32;
volatile std::sig_atomic_t stopped = 0;
void Stop(int) { stopped = 1; }

bool Hex(unsigned char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

bool Uid(std::string_view text) {
  if (text.size() != 36 || text == "00000000-0000-0000-0000-000000000000")
    return false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (text[i] != '-') return false;
    } else if (!Hex(text[i])) {
      return false;
    }
  }
  return true;
}

bool Valid(Bytes const& data) {
  return data.size() > kRequestIdSize && data.size() <= kMaxFrame &&
         std::all_of(data.begin(), data.begin() + kRequestIdSize, Hex);
}

int Run(std::string_view mode, std::string const& profile, std::string const& root,
        std::string const& target) {
  auto const streaming = mode == "stream";
  auto const requesting = mode == "request" || streaming;
  Bytes request;
  auto read_request = [&] {
    request.clear();
    for (std::istreambuf_iterator<char> it{std::cin}, end;
         it != end && request.size() <= kMaxFrame; ++it) {
      if (streaming && *it == '\n') {
        ++it;
        break;
      }
      request.push_back(static_cast<std::uint8_t>(*it));
    }
  };
  if (requesting) {
    if (!Uid(target)) return 2;
    read_request();
    if (!Valid(request)) return 2;
  }
  auto connection = apptraverse::OpenAetherConnection(
      profile, "managed-hosting", {}, true, true, {}, root,
      {}, apptraverse::AetherStreamRouting::CloudRelay);
  auto link = apptraverse::MakeDirectAetherTransport(connection);
  Bytes reply;
  bool bound = false;
  bool ready = false;
  auto deadline = Clock::now() + 125s;
  auto next_send = Clock::now();
  auto receive = [&](auto const& source, auto const& bytes) {
    if (!Valid(bytes)) return;
    if (requesting && source == target &&
        std::equal(request.begin(), request.begin() + kRequestIdSize, bytes.begin())) {
      reply = bytes;
    }
  };
  int result = 0;
  while (!stopped) {
    link->Service(apptraverse::ReadConnectionTime());
    if (link->Phase() == apptraverse::TransportPhase::Failed ||
        Clock::now() >= deadline) {
      std::cerr << "Æther operation failed or timed out\n";
      result = 1;
      break;
    }
    if (mode != "identity" && link->Ready() && !bound) {
      link->SetReceiver(receive);
      bound = true;
    }
    if (link->Phase() == apptraverse::TransportPhase::Connected && !ready) {
      ready = true;
      if (!requesting) std::cout << link->EndpointId() << std::endl;
      if (mode == "identity") break;
    }
    if (!reply.empty()) {
      std::cout.write(reinterpret_cast<char const*>(reply.data()), reply.size());
      if (!streaming) break;
      std::cout << std::endl;
      reply.clear();
      read_request();
      if (request.empty()) break;
      if (!Valid(request)) { result = 2; break; }
      next_send = Clock::now();
      deadline = next_send + 125s;
    }
    if (requesting && ready && Clock::now() >= next_send) {
      auto admitted = link->Send(target, request);
      next_send = Clock::now() + (admitted ? 2s : 100ms);
    }
    std::this_thread::sleep_for(10ms);
  }
  if (bound) link->SetReceiver({});
  return result;
}
}  // namespace

int main(int argc, char** argv) {
  std::string_view mode = argc > 1 ? argv[1] : "";
  if (!((mode == "identity" && argc == 4) ||
        ((mode == "request" || mode == "stream") && argc == 5)) ||
      !Uid(argv[3])) {
    std::cerr << "Usage: apptraverse_hosting_aether identity PROFILE ROOT_UID\n"
                 "       apptraverse_hosting_aether request|stream PROFILE ROOT_UID SERVICE_UID\n";
    return 2;
  }
  umask(0077);
  std::error_code error;
  std::filesystem::create_directories(argv[2], error);
  struct stat profile{};
  if (error || lstat(argv[2], &profile) || !S_ISDIR(profile.st_mode) ||
      profile.st_uid != geteuid() || (profile.st_mode & 0077)) {
    std::cerr << "Æther profile must be a private directory owned by the process user\n";
    return 2;
  }
  auto lock_path = std::filesystem::path{argv[2]} / "hosting.lock";
  auto lock = open(lock_path.c_str(), O_CREAT | O_RDONLY | O_CLOEXEC | O_NOFOLLOW, 0600);
  if (lock < 0) {
    std::cerr << "Could not open the Æther profile lock\n";
    return 1;
  }
  if (flock(lock, LOCK_EX | LOCK_NB)) {
    close(lock);
    std::cerr << "Æther profile is already in use\n";
    return 1;
  }
  std::signal(SIGINT, Stop);
  std::signal(SIGTERM, Stop);
  auto result = Run(mode, argv[2], argv[3], argc == 5 ? argv[4] : "");
  close(lock);
  return result;
}
