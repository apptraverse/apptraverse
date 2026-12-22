#include <algorithm>
#include <cstdlib>
#include <deque>
#include <map>
#include <mutex>
#include <string_view>

#include "apptraverse/aether_connection.h"
#include "apptraverse/chat_session.h"

namespace apptraverse {
namespace {

constexpr char kHostId[] = "00000000-0000-4000-8000-000000000001";
constexpr char kViewId[] = "00000000-0000-4000-8000-000000000002";
constexpr char kProbeMessage[] = "fixture UI: Hello 🌍 你好";
constexpr char kKeyboardMessage[] = "fixture keyboard message";
constexpr char kReplyMessage[] = "fixture peer: Greetings 🌎 世界";
constexpr char kSeedTranscript[] = "fixture seed scroll history";
constexpr char kAppendTranscript[] = "fixture append scroll history";
constexpr char kAppendedRow[] = "fixture scroll history appended";
constexpr unsigned kTranscriptRows = 18;

std::string TranscriptRow(unsigned index) {
  auto const marker = "fixture scroll row " + std::to_string(index);
  return marker + " — " +
         "Hello 🌎 世界. This synthetic line wraps so the native viewport can "
         "be anchored inside a message beyond its first visual line. "
         "Hello 🌎 世界. A second wrapped span keeps the byte offset observable. " + marker;
}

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

  void StartPeer(std::filesystem::path const& profile, bool transcript_fixture);

 private:
  void ProvideTranscript(chat::ChatView const& view);
  std::shared_ptr<FixtureHub> hub_;
  std::string endpoint_;
  Receiver receiver_;
  bool room_requested_{};
  bool reply_requested_{};
  bool transcript_fixture_{};
  bool seed_requested_{};
  bool append_requested_{};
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

void FixtureTransport::ProvideTranscript(chat::ChatView const& view) {
  auto received = [&](std::string_view text) {
    return std::any_of(view.message_records.begin(), view.message_records.end(),
                       [&](auto const& message) { return message.text == text; });
  };
  if (!seed_requested_ && received(kSeedTranscript)) {
    seed_requested_ = true;
    if (!received(TranscriptRow(1))) {
      for (unsigned index = 1; index <= kTranscriptRows; ++index)
        peer_->Send(TranscriptRow(index));
    }
  }
  if (!append_requested_ && received(kAppendTranscript)) {
    append_requested_ = true;
    if (!received(kAppendedRow)) peer_->Send(kAppendedRow);
  }
}

void FixtureTransport::StartPeer(std::filesystem::path const& profile,
                                 bool transcript_fixture) {
  transcript_fixture_ = transcript_fixture;
  peer_ = std::make_unique<chat::ChatSession>(
      profile, "Fixture Host",
      [this] {
        auto const view = peer_->View();
        if (view.ready && !room_requested_) {
          room_requested_ = true;
          if (!view.in_room) peer_->CreateRoom();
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
        if (transcript_fixture_ && view.in_room) ProvideTranscript(view);
      },
      chat::ChatSession::PrepareProfile{}, chat::ChatSession::FlushProfile{},
      [hub = hub_](std::filesystem::path const&) -> ConnectionAdapters {
        return {std::make_unique<FixtureTransport>(hub, kHostId),
                std::make_unique<FixturePresence>()};
      });
  // Only this alternative fixture peer saves a synthetic replica. The Apple
  // client still starts with an empty transcript and can rejoin the same IDs.
  if (transcript_fixture_) peer_->SetReplicaStore(profile / "replica");
  peer_->Start();
}

}  // namespace

// Substitutes the factory at static link time for the Apple fixture targets.
// Neither Apple product links this file. No SDK identity or socket is opened.
ConnectionAdapters MakeAetherConnectionAdapters(
    std::filesystem::path profile, std::string, std::string, bool, bool,
    std::shared_ptr<std::atomic<bool>>, std::string, AetherStreamRouting) {
  auto transport =
      std::make_unique<FixtureTransport>(std::make_shared<FixtureHub>(), kViewId);
  auto const mode = std::getenv("APPTRAVERSE_CHAT_ACCEPTANCE_SCROLL_FIXTURE");
  bool const transcript_fixture = mode && std::string_view{mode} == "1";
  auto peer_profile = profile.parent_path() / "fixture-peer";
  if (transcript_fixture) {
    auto const client_profile = profile.parent_path().parent_path();
    auto peer_directory = client_profile.filename();
    peer_directory += "-fixture-peer";
    peer_profile = client_profile.parent_path() / peer_directory;
  }
  transport->StartPeer(peer_profile, transcript_fixture);
  return {std::move(transport), std::make_unique<FixturePresence>()};
}

}  // namespace apptraverse
