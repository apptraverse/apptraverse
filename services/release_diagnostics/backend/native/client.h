#pragma once
#include "document.h"
#include <chrono>
#include <functional>

namespace note {
class Connection {
 public:
  using Handler = std::function<void(bool, Bytes)>;
  Connection(fs::path const& path, std::string endpoint, std::string registration_parent_uid = {});
  void Call(unsigned command, Bytes data, Handler callback);
  void Tick();
  bool Busy() const { return bool(callback_); }
  std::string Diagnostics() const { return peer_.Diagnostics(); }

 private:
  update_lab::AetherPeer peer_;
  std::string endpoint_;
  Frame pending_{};
  Handler callback_;
  std::uint64_t request_{};
  std::chrono::steady_clock::time_point retry_{}, expires_{};
};

class Editor {
 public:
  Editor(fs::path path, std::string endpoint, std::string app,
         std::string platform, std::string version);
  void Tick();
  bool Edit(std::string text);
  void Authenticate(bool register_account, std::string_view email, std::string_view password);
  std::string const& Text() const { return text_; }
  std::string const& Status() const { return status_; }
  bool SignedIn() const { return !token_.empty(); }
  bool NeedsLogin() const { return token_.empty() || needs_login_; }

 private:
  bool Save();
  void Synchronize();
  fs::path path_;
  update_lab::FileLock lock_;
  std::optional<Connection> connection_;
  std::string app_, platform_, version_;
  std::string token_, email_, base_, text_, pending_;
  std::string status_{"Sign in to sync"};
  std::uint64_t revision_{}, sequence_{};
  bool has_pending_{false}, needs_login_{false}, durable_{true}, recorded_{false};
  std::chrono::steady_clock::time_point next_{};
};
}
