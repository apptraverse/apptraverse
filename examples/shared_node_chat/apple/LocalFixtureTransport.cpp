#include <algorithm>
#include <deque>
#include <map>
#include <mutex>

#include "apptraverse/aether_connection.h"
#include "apptraverse/chat_session.h"

namespace apptraverse {
namespace {

constexpr char kHostId[] = "00000000-0000-4000-8000-000000000001";
constexpr char kViewId[] = "00000000-0000-4000-8000-000000000002";
constexpr char kProbeMessage[] = "fixture UI: Привет 🌍 你好";
constexpr char kKeyboardMessage[] = "fixture keyboard message";
constexpr char kReplyMessage[] = "fixture peer: Здравствуйте 🌎 世界";

// Like the RAM acceptance transport, delivery happens on the receiving
// session's worker. The mutex protects queues and is released before dispatch.
struct FixtureHub {
  struct Packet {
    std::string source;
    std::vector<std::uint8_t> bytes;
  };
  std::mutex mutex;
  std::map<std::string, std::deque<Packet>> inbox;
};

class FixtureTransport final : public IConnectionTransport {
 public:
  FixtureTransport(std::shared_ptr<FixtureHub> hub, std::string endpoint)
      : hub_{std::move(hub)}, endpoint_{std::move(endpoint)} {
    std::lock_guard lock{hub_->mutex};
    hub_->inbox.try_emplace(endpoint_);
  }

  ~FixtureTransport() override {
    if (peer_) peer_->Stop();
    std::lock_guard lock{hub_->mutex};
    hub_->inbox.erase(endpoint_);
  }

  void SetReceiver(Receiver receiver) override { receiver_ = std::move(receiver); }
  bool Send(std::string const& destination,
            std::vector<std::uint8_t> const& bytes) override {
    std::lock_guard lock{hub_->mutex};
    auto target = hub_->inbox.find(destination);
    if (target == hub_->inbox.end()) return false;
    target->second.push_back({endpoint_, bytes});
    return true;
  }
  LinkAvailability Availability(std::string const&) const override {
    return LinkAvailability::Unknown;
  }
  void Service(ConnectionTime) override {
    std::deque<FixtureHub::Packet> packets;
    {
      std::lock_guard lock{hub_->mutex};
      packets.swap(hub_->inbox.at(endpoint_));
    }
    if (receiver_) {
      for (auto const& packet : packets) receiver_(packet.source, packet.bytes);
    }
  }
  void NetworkChanged(NetworkObservation) override {}
  bool Ready() const override { return true; }
  TransportPhase Phase() const override { return TransportPhase::Connected; }
  std::string const& EndpointId() const override { return endpoint_; }
  std::string Name() const override { return "apple-fixture-memory"; }
  bool WatchPeer(std::string const& endpoint) override {
    return endpoint == kHostId || endpoint == kViewId;
  }

  void StartPeer(std::filesystem::path const& profile);

 private:
  std::shared_ptr<FixtureHub> hub_;
  std::string endpoint_;
  Receiver receiver_;
  bool room_requested_{};
  bool reply_requested_{};
  std::unique_ptr<chat::ChatSession> peer_;
};

class FixturePresence final : public IPresenceSource {
 public:
  void Service(ConnectionTime) override {}
  void NetworkChanged(NetworkObservation) override {}
  void Watch(PresenceTarget) override {}
  void Unwatch(PresenceTarget const&) override {}
  std::vector<PresenceReading> Observations() const override { return {}; }
};

void FixtureTransport::StartPeer(std::filesystem::path const& profile) {
  peer_ = std::make_unique<chat::ChatSession>(
      profile, "Fixture Host",
      [this] {
        auto const view = peer_->View();
        if (view.ready && !room_requested_) {
          room_requested_ = true;
          peer_->CreateRoom();
        }
        auto const is_probe = [](auto const& message) {
          return message.author_uid == kViewId &&
                 (message.text == kProbeMessage || message.text == kKeyboardMessage);
        };
        if (!reply_requested_ && std::any_of(view.message_records.begin(),
                                            view.message_records.end(), is_probe)) {
          reply_requested_ = true;
          peer_->Send(kReplyMessage);
        }
      },
      chat::ChatSession::PrepareProfile{}, chat::ChatSession::FlushProfile{},
      [hub = hub_](std::filesystem::path const&) -> ConnectionAdapters {
        return {std::make_unique<FixtureTransport>(hub, kHostId),
                std::make_unique<FixturePresence>()};
      });
  peer_->Start();
}

}  // namespace

// Substitutes the factory at static link time for the Apple fixture targets.
// Neither Apple product links this file. No SDK identity or socket is opened.
ConnectionAdapters MakeAetherConnectionAdapters(
    std::filesystem::path profile, std::string, std::string, bool, bool,
    std::shared_ptr<std::atomic<bool>>, std::string) {
  auto transport =
      std::make_unique<FixtureTransport>(std::make_shared<FixtureHub>(), kViewId);
  transport->StartPeer(profile.parent_path() / "fixture-peer");
  return {std::move(transport), std::make_unique<FixturePresence>()};
}

}  // namespace apptraverse
