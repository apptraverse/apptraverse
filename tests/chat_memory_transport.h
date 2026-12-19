#pragma once

#include <algorithm>
#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "apptraverse/chat_session.h"

namespace apptraverse::chat::test {

struct Hub {
  struct Packet {
    std::string source;
    std::vector<std::uint8_t> bytes;
  };
  std::mutex mutex;
  std::map<std::string, std::deque<Packet>> inbox;
  std::atomic<bool> busy_during_receive{};
};
class Transport final : public IConnectionTransport {
  std::string id_;
  Hub* hub_{};
  Receiver receiver_;
  bool receiving_{};

 public:
  explicit Transport(Hub* hub = nullptr, std::string id = "ram-chat-endpoint")
      : id_{std::move(id)}, hub_{hub} {
    if (hub_) {
      std::lock_guard lock{hub_->mutex};
      hub_->inbox[id_] = {};
    }
  }
  ~Transport() {
    if (hub_) {
      std::lock_guard lock{hub_->mutex};
      hub_->inbox.erase(id_);
    }
  }
  void SetReceiver(Receiver receiver) override {
    receiver_ = std::move(receiver);
  }
  bool Send(std::string const& destination,
            std::vector<std::uint8_t> const& bytes) override {
    if (!hub_) return true;
    if (receiving_ && hub_->busy_during_receive) return false;
    std::lock_guard lock{hub_->mutex};
    auto target = hub_->inbox.find(destination);
    if (target == hub_->inbox.end()) return false;
    target->second.push_back({id_, bytes});
    return true;
  }
  LinkAvailability Availability(std::string const&) const override {
    return LinkAvailability::Unknown;
  }
  void Service(ConnectionTime) override {
    if (!hub_) return;
    std::deque<Hub::Packet> packets;
    {
      std::lock_guard lock{hub_->mutex};
      packets.swap(hub_->inbox[id_]);
    }
    receiving_ = true;
    for (auto& packet : packets)
      if (receiver_) receiver_(packet.source, packet.bytes);
    receiving_ = false;
  }
  void NetworkChanged(NetworkObservation) override {}
  bool Ready() const override { return true; }
  TransportPhase Phase() const override { return TransportPhase::Connected; }
  std::string const& EndpointId() const override { return id_; }
  std::string Name() const override { return "inert-memory"; }
  bool WatchPeer(std::string const&) override { return true; }
};
class Presence final : public IPresenceSource {
 public:
  explicit Presence(Hub* hub = nullptr) : hub_{hub} {}
  void Service(ConnectionTime now) override { now_ = now; }
  void NetworkChanged(NetworkObservation) override {}
  void Watch(PresenceTarget target) override {
    if (std::find(watched_.begin(), watched_.end(), target) == watched_.end())
      watched_.push_back(std::move(target));
  }
  void Unwatch(PresenceTarget const& target) override { std::erase(watched_, target); }
  std::vector<PresenceReading> Observations() const override {
    if (!hub_) return {};
    std::lock_guard lock{hub_->mutex};
    std::vector<PresenceReading> result;
    for (auto const& target : watched_) {
      auto const state = hub_->inbox.contains(target.id) ? PresenceState::Online
                                                         : PresenceState::Offline;
      result.push_back({{target, "memory", state, 0, 1000000}, now_.monotonic_us});
    }
    return result;
  }
 private:
  Hub* hub_;
  ConnectionTime now_{};
  std::vector<PresenceTarget> watched_;
};
inline ChatSession::AdaptersFactory Adapters(Hub& hub, std::string id) {
  return [&hub, id = std::move(id)](auto const&) {
    return ConnectionAdapters{std::make_unique<Transport>(&hub, id),
                              std::make_unique<Presence>(&hub)};
  };
}

}  // namespace apptraverse::chat::test
