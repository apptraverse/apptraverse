// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <chrono>
#include <deque>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

struct sqlite3;

namespace apptraverse::state_copy {

inline constexpr std::size_t kMaxFrame = 512 * 1024;
bool IsUid(std::string_view value);

class Store {
 public:
  static std::unique_ptr<Store> Open(const std::filesystem::path& path, std::string& error);
  ~Store();
  Store(const Store&) = delete;
  Store& operator=(const Store&) = delete;

  // Local provisioning. A UID can administer exactly its own namespace.
  bool Enroll(std::string_view app_uid, std::string& error);
  // Single worker. The actor comes exclusively from the transport.
  std::string Handle(std::string_view actor, std::string_view frame);

 private:
  struct Recent {
    std::string actor;
    std::string frame;
    std::string status;
    std::chrono::steady_clock::time_point expires;
  };
  explicit Store(const std::filesystem::path& path);
  sqlite3* db_ = nullptr;
  std::deque<Recent> recent_;
};

}  // namespace apptraverse::state_copy
