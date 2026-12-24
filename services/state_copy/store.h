// SPDX-License-Identifier: Apache-2.0
#pragma once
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
  explicit Store(const std::filesystem::path& path);
  sqlite3* db_ = nullptr;
};

}  // namespace apptraverse::state_copy
