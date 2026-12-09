#pragma once
#include <functional>
#include <map>
#include <string>
#include <utility>
#include "apptraverse/byte_link.h"

namespace apptraverse {
// Model-worker-affine independent service receivers on one native connection.
// Unbinding a callback retains raw framing for that UID until connection stop.
class RawServiceRouter {
 public:
  bool Configure(std::string uid, IByteLink::Receiver receive,
                  std::function<void()> reset = {}) {
    if (uid.empty()) return false;
    services_[std::move(uid)] = {std::move(receive), std::move(reset)};
    return true;
  }
  bool Contains(std::string const& uid) const { return services_.contains(uid); }
  void Receive(std::string const& uid, std::vector<std::uint8_t> const& bytes) {
    auto found = services_.find(uid);
    if (found == services_.end()) return;
    auto receive = found->second.receive;
    if (receive) receive(uid, bytes);
  }
  void Reset(std::string const& uid) {
    auto found = services_.find(uid);
    if (found == services_.end()) return;
    auto reset = found->second.reset;
    if (reset) reset();
  }
  void Clear() { services_.clear(); }
 private:
  struct Handler { IByteLink::Receiver receive; std::function<void()> reset; };
  std::map<std::string, Handler> services_;
};
}
