#include "apptraverse/memory_link.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "apptraverse/p2p_message_fragments.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/single_file_user_storage.h"

namespace apptraverse::test {
namespace {

#define CHECK(condition)                                                    \
  do {                                                                      \
    if (!(condition)) {                                                     \
      std::cerr << "CHECK failed: " #condition << " at " << __FILE__ << ':' \
                << __LINE__ << '\n';                                        \
      std::exit(1);                                                         \
    }                                                                       \
  } while (false)

constexpr std::uint64_t kRetry = 100;

class AppendSyncTextEvent;
class SyncRoom : public NodeFor<SyncRoom, SharedNode> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::test::LiveSyncRoom", SyncRoom,
                           SharedNode, 0)
 protected:
  SyncRoom() { living.insert(this); }

 public:
  explicit SyncRoom(ae::ObjProp prop) : NodeFor{prop} { living.insert(this); }
  ~SyncRoom() { living.erase(this); }
  inline static std::set<SyncRoom*> living;
  AE_OBJECT_REFLECT(AE_MMBR(text))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, text);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, text);
  }
  void Apply(AppendSyncTextEvent const& event);
  void InsertSeed(Event::ptr event, std::uint64_t timestamp) {
    InsertEvent({.event = std::move(event),
                 .order = {.timestamp_us = timestamp},
                 .retained_since_us = timestamp});
  }
  std::string text;
};

class AppendSyncTextEvent : public EventFor<SyncRoom, AppendSyncTextEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::test::AppendLiveSyncText",
                           AppendSyncTextEvent, Event, 0)
 protected:
  AppendSyncTextEvent() = default;

 public:
  explicit AppendSyncTextEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(text), AE_MMBR(room_reference))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, text, room_reference);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, text, room_reference);
  }
  std::string text;
  // The embedded native graph may carry a stale copy of this known Node.
  // Event import must reuse its identity, not overwrite the live replica.
  SharedNode::ptr room_reference;
};

void SyncRoom::Apply(AppendSyncTextEvent const& event) {
  text += event.text;
  NoteMaterializedChange();
}

class AttachSyncRoomEvent;
class ExpectSyncRoomEvent;
struct ExpectedSyncRoom {
  ae::ObjId id;
  std::string source;
  AE_REFLECT_MEMBERS(id, source)
};

class SyncApplication : public NodeFor<SyncApplication> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::test::LiveSyncApplication",
                           SyncApplication, Node, 0)
 protected:
  SyncApplication() { living.insert(this); }

 public:
  explicit SyncApplication(ae::ObjProp prop) : NodeFor{prop} {
    living.insert(this);
  }
  ~SyncApplication() { living.erase(this); }
  inline static std::set<SyncApplication*> living;
  AE_OBJECT_REFLECT(AE_MMBR(rooms), AE_MMBR(expected_rooms))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, rooms, expected_rooms);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, rooms, expected_rooms);
  }
  void Attach(SharedNode::ptr room);
  void Expect(ae::ObjId id, std::string source);
  void Apply(AttachSyncRoomEvent const& event);
  void Apply(ExpectSyncRoomEvent const& event);
  std::vector<SharedNode::ptr> rooms;
  std::vector<ExpectedSyncRoom> expected_rooms;
};

class AttachSyncRoomEvent
    : public EventFor<SyncApplication, AttachSyncRoomEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::test::AttachLiveSyncRoom",
                           AttachSyncRoomEvent, Event, 0)
 protected:
  AttachSyncRoomEvent() = default;

 public:
  explicit AttachSyncRoomEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(room))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, room);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, room);
  }
  SharedNode::ptr room;
};

class ExpectSyncRoomEvent
    : public EventFor<SyncApplication, ExpectSyncRoomEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::test::ExpectLiveSyncRoom",
                           ExpectSyncRoomEvent, Event, 0)
 protected:
  ExpectSyncRoomEvent() = default;

 public:
  explicit ExpectSyncRoomEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(expected))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, expected);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, expected);
  }
  ExpectedSyncRoom expected;
};

void SyncApplication::Attach(SharedNode::ptr room) {
  auto event = AttachSyncRoomEvent::ptr::Create(ae::CreateWith{*domain});
  event->room = std::move(room);
  Commit(std::move(event));
}
void SyncApplication::Apply(AttachSyncRoomEvent const& event) {
  rooms.push_back(event.room);
  expected_rooms.erase(
      std::remove_if(
          expected_rooms.begin(), expected_rooms.end(),
          [&](auto const& expected) { return expected.id == event.room.id(); }),
      expected_rooms.end());
}

void SyncApplication::Expect(ae::ObjId id, std::string source) {
  auto const existing =
      std::find_if(expected_rooms.begin(), expected_rooms.end(),
                   [id](auto const& expected) { return expected.id == id; });
  CHECK(existing == expected_rooms.end());
  auto event = ExpectSyncRoomEvent::ptr::Create(ae::CreateWith{*domain});
  event->expected = {id, std::move(source)};
  Commit(std::move(event));
}

void SyncApplication::Apply(ExpectSyncRoomEvent const& event) {
  expected_rooms.push_back(event.expected);
}

APPTRAVERSE_REGISTER(SyncRoom);
APPTRAVERSE_REGISTER(AppendSyncTextEvent);
APPTRAVERSE_REGISTER(SyncApplication);
APPTRAVERSE_REGISTER(AttachSyncRoomEvent);
APPTRAVERSE_REGISTER(ExpectSyncRoomEvent);

struct Durable {
  ae::RamDomainStorage storage;
  ae::ObjId app_id;
  std::size_t saves{0};
  std::filesystem::path profile;

  void Load(ae::RamDomainStorage& checkpoint) const {
    if (profile.empty()) {
      checkpoint = storage;
    } else {
      CHECK(LoadUserStorageFile(checkpoint, profile));
    }
  }
};

struct CheckpointDirectory {
  CheckpointDirectory() {
    auto const root = std::filesystem::canonical(std::filesystem::temp_directory_path());
    auto const token = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0; attempt != 16; ++attempt) {
      auto candidate = root / ("apptraverse-sync-" + std::to_string(token) +
                               "-" + std::to_string(attempt));
      std::error_code error;
      if (std::filesystem::create_directory(candidate, error)) {
        path = std::move(candidate);
        return;
      }
      CHECK(!error);
    }
    CHECK(false);
  }

  ~CheckpointDirectory() {
    std::error_code error;
    std::filesystem::remove(path / "user.bin.pending", error);
    std::filesystem::remove(path / "user.bin", error);
    std::filesystem::remove(path, error);
    CHECK(!error);
  }

  std::filesystem::path path;
};

struct Sent {
  std::string source;
  std::string destination;
  SharedSyncMessage message;
  std::vector<std::uint8_t> bytes;
};

class CountingLink final : public IByteLink {
 public:
  using Observer = std::function<void(std::string const&, std::string const&,
                                      SharedSyncMessage const&,
                                      std::vector<std::uint8_t> const&)>;
  CountingLink(MemoryLink& link, Observer observer)
      : link_{link}, observer_{std::move(observer)} {}
  void SetReceiver(Receiver receiver) override {
    link_.SetReceiver([this, receiver = std::move(receiver)](
                          auto const& source, auto const& bytes) {
      if (!receiver) return;
      if (!fragmented) {
        receiver(source, bytes);
        return;
      }
      auto message = fragments.Receive(bytes, 0);
      if (message) receiver(source, *message);
    });
  }
  bool Send(std::string const& destination,
            std::vector<std::uint8_t> const& bytes) override {
    if (send_budget && *send_budget == 0) {
      return false;
    }
    SharedSyncMessage message;
    bool const parsed = DeserializeSharedSyncMessage(bytes, message);
    CHECK(parsed);
    observer_(link_.EndpointId(), destination, message, bytes);
    bool accepted = true;
    if (fragmented) {
      P2pMessageWriter writer{bytes};
      while (!writer.done()) {
        auto fragment = writer.Next(256);
        CHECK(!fragment.empty());
        accepted = link_.Send(destination, fragment) && accepted;
        writer.Advance();
      }
    } else {
      accepted = link_.Send(destination, bytes);
    }
    if (accepted && send_budget) {
      --*send_budget;
    }
    if (accepted && on_accepted) on_accepted();
    return accepted;
  }
  LinkAvailability Availability(std::string const& endpoint) const override {
    return link_.Availability(endpoint);
  }
  // Models a transport admitting only a bounded number of whole messages.
  // A budget refusal consumes neither capacity nor an outgoing-frame ledger
  // slot.
  std::optional<std::size_t> send_budget;
  std::function<void()> on_accepted;
  bool fragmented{false};
  P2pMessageReader fragments;

 private:
  MemoryLink& link_;
  Observer observer_;
};

struct Replica {
  Durable& durable;
  ae::RamDomainStorage storage;
  std::unique_ptr<ae::Domain> domain;
  SyncApplication::ptr app;
  std::unique_ptr<MemoryLink> endpoint;
  std::unique_ptr<CountingLink> transport;
  std::unique_ptr<SharedSyncRuntime> runtime;

  Replica(MemoryLinkNetwork& network, std::string uid, Durable& disk,
          CountingLink::Observer observer, bool recoverable_delivery = false,
          std::optional<SharedSyncCheckpointPolicy> policy = std::nullopt)
      : durable{disk} {
    durable.Load(storage);
    domain = std::make_unique<ae::Domain>(storage);
    if (durable.app_id.is_valid()) {
      ae::DomainGraph graph{domain.get()};
      auto held = graph.LoadRoot(durable.app_id);
      CHECK(held && held.as<SyncApplication>());
      app = SyncApplication::ptr{domain.get(), durable.app_id, {}, held};
    } else {
      app = SyncApplication::ptr::Create(ae::CreateWith{*domain});
      app->rooms.clear();
      app->expected_rooms.clear();
      InitializeRuntimeNode(*app);
      bool const saved = Persist();
      CHECK(saved);
    }
    endpoint = std::make_unique<MemoryLink>(network, uid);
    transport = std::make_unique<CountingLink>(*endpoint, std::move(observer));
    runtime = std::make_unique<SharedSyncRuntime>(
        *domain, storage, *transport, uid, [this] { return Persist(); },
        kRetry);
    if (policy) {
      CHECK(runtime->EnableRecoverableDelivery(*policy));
    } else if (recoverable_delivery) {
      runtime->EnableRecoverableDelivery();
    }
    for (auto const& room : app->rooms) {
      runtime->RegisterNode(room);
    }
    for (auto const& expected : app->expected_rooms) {
      BindExpectation(expected);
    }
  }

  ~Replica() {
    auto const saves_before = durable.saves;
    auto* const app_address = &*app;
    std::vector<SyncRoom*> old_rooms;
    for (auto const& room : app->rooms) {
      auto* const address = domain->Find(room.id()).as<SyncRoom>();
      CHECK(address);
      old_rooms.push_back(address);
    }
    runtime.reset();
    transport.reset();
    endpoint.reset();
    app.Reset();
    domain.reset();
    CHECK(durable.saves == saves_before);
    CHECK(SyncApplication::living.count(app_address) == 0);
    for (auto* const address : old_rooms) {
      CHECK(SyncRoom::living.count(address) == 0);
    }
  }

  bool Persist() {
    ae::RamDomainStorage checkpoint;
    SavePersistedObjectGraphToRam(*app, checkpoint);
    storage = std::move(checkpoint);
    if (durable.profile.empty()) {
      durable.storage = storage;
    } else if (!SaveUserStorageFile(storage, durable.profile)) {
      return false;
    }
    durable.app_id = app.id();
    ++durable.saves;
    return true;
  }

  SyncRoom& Room(ae::ObjId id) const {
    auto room = runtime->FindNode(id);
    CHECK(room.is_valid());
    auto* typed = domain->Find(room.id()).as<SyncRoom>();
    CHECK(typed);
    return *typed;
  }

  SharedPeerState& Peer(ae::ObjId id, std::string const& uid) const {
    auto& room = Room(id);
    for (auto const& peer : room.local_state->peers) {
      if (peer->link->endpoint_uid == uid) {
        return *peer;
      }
    }
    CHECK(false);
    std::abort();
  }

  ae::ObjId Append(ae::ObjId room_id, std::string text,
                   std::uint64_t timestamp) {
    auto event = AppendSyncTextEvent::ptr::Create(ae::CreateWith{*domain});
    event->text = std::move(text);
    event->room_reference = runtime->FindNode(room_id);
    auto const id = event.id();
    bool const committed = runtime->CommitLocal(room_id, event, timestamp);
    CHECK(committed && !runtime->failed());
    return id;
  }

  void Expect(ae::ObjId id, std::string source) {
    app->Expect(id, std::move(source));
    bool const saved = Persist();
    CHECK(saved);
    BindExpectation(app->expected_rooms.back());
  }

  void BindExpectation(ExpectedSyncRoom const& expected) {
    runtime->ExpectInitialState(
        expected.id, expected.source, SyncRoom::kClassId,
        [this](SharedNode::ptr room) { app->Attach(std::move(room)); });
  }
};

struct ObservedEvent {
  ae::ObjId id;
  std::uint64_t timestamp;
  std::string text;
};

std::vector<ObservedEvent> Observe(ae::Domain& domain, SyncRoom const& room) {
  std::vector<ObservedEvent> events;
  std::string materialized = "room:";
  for (auto const& record : room.journal) {
    auto* event = domain.Find(record.event.id()).as<AppendSyncTextEvent>();
    CHECK(event);
    events.push_back(
        {record.event.id(), record.order.timestamp_us, event->text});
    materialized += event->text;
  }
  CHECK(room.text == materialized);
  return events;
}

struct Pair {
  MemoryLinkNetwork network;
  Durable disk_h, disk_b;
  std::vector<Sent> sent;
  std::unique_ptr<Replica> h, b;
  std::size_t checked_acks{0};
  bool const recoverable_delivery;
  std::optional<SharedSyncCheckpointPolicy> const receiver_policy;

  explicit Pair(bool recoverable = false, std::filesystem::path receiver_profile = {},
                std::optional<SharedSyncCheckpointPolicy> policy = std::nullopt)
      : recoverable_delivery{recoverable}, receiver_policy{policy} {
    disk_b.profile = std::move(receiver_profile);
    RestartH();
    RestartB();
  }

  CountingLink::Observer Observer() {
    return [this](auto const& source, auto const& destination,
                  auto const& message, auto const& bytes) {
      if (message.kind == SharedSyncKind::Ack) {
        CheckAck(source, destination, message);
      }
      sent.push_back({source, destination, message, bytes});
    };
  }

  void RestartH() {
    h.reset();  // No Save at destruction.
    h = std::make_unique<Replica>(network, "H", disk_h, Observer(),
                                  recoverable_delivery);
  }
  void RestartB() {
    b.reset();
    b = std::make_unique<Replica>(network, "B", disk_b, Observer(),
                                  recoverable_delivery, receiver_policy);
  }

  ae::ObjId AddRoom(std::initializer_list<char const*> endpoints = {"H", "B"}) {
    auto room = SyncRoom::ptr::Create(ae::CreateWith{*h->domain});
    room->text = "room:";
    for (auto const& uid : endpoints) {
      auto link = SharedLinkDescriptor::ptr::Create(ae::CreateWith{*h->domain});
      link->endpoint_uid = uid;
      InitializeRuntimeNode(*link);
      room->links.push_back(link);
    }
    SharedSyncRuntime::InitializeLocalState(*room);
    InitializeRuntimeNode(*room);
    h->app->Attach(room);
    h->runtime->RegisterNode(room);
    bool const persisted = h->Persist();
    CHECK(persisted);
    b->Expect(room.id(), "H");
    return room.id();
  }

  void Bootstrap(ae::ObjId id) {
    bool const queued = h->runtime->QueueInitialState(id, "B");
    CHECK(queued);
    h->runtime->Service(network.NowUs());
    Drain();
    CHECK(h->Peer(id, "B").initial_complete);
    CHECK(b->app->rooms.size() == h->app->rooms.size());
    CHECK(!h->runtime->failed() && !b->runtime->failed());
  }

  void Drain(bool reverse = false) {
    for (unsigned turns = 0; turns != 1000; ++turns) {
      auto packets = network.PendingPackets();
      if (packets.empty()) {
        return;
      }
      auto const packet = reverse ? packets.back() : packets.front();
      bool const delivered = network.Deliver(packet.id);
      CHECK(delivered);
    }
    CHECK(false);
  }

  SharedSyncMessage Decode(MemoryLinkNetwork::Packet const& packet) const {
    SharedSyncMessage result;
    bool const parsed = DeserializeSharedSyncMessage(packet.bytes, result);
    CHECK(parsed);
    return result;
  }

  MemoryLinkNetwork::Packet Packet(SharedSyncKind kind,
                                   std::string const& source,
                                   ae::ObjId event_id = {}) const {
    for (auto const& packet : network.PendingPackets()) {
      auto const message = Decode(packet);
      if (message.kind == kind && packet.source == source &&
          (!event_id.is_valid() || message.event_id == event_id)) {
        return packet;
      }
    }
    CHECK(false);
    return {};
  }

  void Service(std::uint64_t now) {
    network.AdvanceTo(now);
    h->runtime->Service(now);
    b->runtime->Service(now);
    CHECK(!h->runtime->failed() && !b->runtime->failed());
  }

  void ResumeReceiver(ae::ObjId id, std::uint64_t now) {
    CHECK(b->runtime->RequestResume(id, "H"));
    Service(now);
    Drain();
  }

  void Equal(ae::ObjId id, std::size_t count) const {
    auto const left = Observe(*h->domain, h->Room(id));
    auto const right = Observe(*b->domain, b->Room(id));
    CHECK(left.size() == count && right.size() == count);
    CHECK(h->Room(id).text == b->Room(id).text);
    for (std::size_t i = 0; i != count; ++i) {
      CHECK(left[i].id == right[i].id);
      CHECK(left[i].timestamp == right[i].timestamp);
      CHECK(left[i].text == right[i].text);
    }
  }

  void CheckAck(std::string const& source, std::string const& destination,
                SharedSyncMessage const& ack) {
    auto original =
        std::find_if(sent.begin(), sent.end(), [&](auto const& frame) {
          return frame.source == destination && frame.destination == source &&
                 frame.message.node_id == ack.node_id &&
                 frame.message.packet_id == ack.packet_id &&
                 frame.message.kind == ack.acknowledged_kind;
        });
    CHECK(original != sent.end());
    auto const& disk = source == "H" ? disk_h : disk_b;
    CHECK(disk.app_id.is_valid());
    // Read from the durable snapshot through the Application's saved edge,
    // never from the live receiver or an incidental stored orphan object.
    ae::RamDomainStorage durable;
    disk.Load(durable);
    ae::Domain domain{durable};
    ae::DomainGraph graph{&domain};
    auto held = graph.LoadRoot(disk.app_id);
    CHECK(held);
    auto* app = held.as<SyncApplication>();
    CHECK(app);
    SyncRoom* room = nullptr;
    for (auto const& item : app->rooms) {
      if (item.id() == ack.node_id) {
        room = domain.Find(item.id()).as<SyncRoom>();
      }
    }
    CHECK(room);
    if (original->message.kind == SharedSyncKind::Progress) {
      auto const* progress = room->local_state->FindProgress(destination);
      CHECK(progress && *progress == original->message.progress);
      return;
    }
    if (ack.minor == 2 && ack.acknowledged_kind == SharedSyncKind::Event) {
      auto const prefix = room->local_state->ReceivedPrefix(destination);
      CHECK(ack.received_prefix == prefix &&
            ack.stamp == original->message.stamp);
      for (std::uint64_t index = 1; index <= prefix.index; ++index) {
        auto const* stamp =
            room->local_state->FindStreamIndex(destination, index);
        CHECK(stamp && stamp->timestamp_us <= prefix.timestamp_us);
        auto const record = std::find_if(
            room->journal.begin(), room->journal.end(), [&](auto const& value) {
              return value.event.id() == stamp->event_id;
            });
        CHECK(record != room->journal.end() &&
              record->order.timestamp_us == stamp->timestamp_us);
      }
    }
    auto const actual = Observe(domain, *room);
    auto expected_storage = ae::RamDomainStorage{};
    expected_storage.state = original->message.graph.layers;
    ae::Domain expected_domain{expected_storage};
    ae::DomainGraph expected_graph{&expected_domain,
                                   ae::GraphSerializationScope::NetworkShared};
    auto expected_root =
        expected_graph.LoadRoot(original->message.graph.root_id);
    CHECK(expected_root);
    std::vector<ObservedEvent> expected;
    if (original->message.kind == SharedSyncKind::InitialState) {
      auto* initial_room = expected_root.as<SyncRoom>();
      CHECK(initial_room);
      expected = Observe(expected_domain, *initial_room);
    } else {
      auto* event = expected_root.as<AppendSyncTextEvent>();
      CHECK(event);
      expected.push_back({original->message.event_id,
                          original->message.timestamp_us, event->text});
    }
    for (auto const& item : expected) {
      auto const found = std::find_if(
          actual.begin(), actual.end(),
          [&](auto const& observed) { return observed.id == item.id; });
      CHECK(found != actual.end());
      CHECK(found->timestamp == item.timestamp && found->text == item.text);
    }
    ++checked_acks;
  }
};

void TestTrustedRelaySurvivesRestartAndPreservesOrigin() {
  Pair pair;
  Durable disk_a;
  auto const authority = [](SharedNode const&, SharedSyncMessage const& message)
      -> std::string_view {
    auto const root = message.graph.layers.find(message.event_id);
    return root != message.graph.layers.end() && root->second &&
                   root->second->contains(AppendSyncTextEvent::kClassId)
               ? "H" : "";
  };
  auto start_alice = [&] {
    auto alice = std::make_unique<Replica>(
        pair.network, "A", disk_a, [&](auto const& source, auto const& target,
                                      auto const& message, auto const& bytes) {
          pair.sent.push_back({source, target, message, bytes});
        });
    alice->runtime->SetRelayAuthority(authority);
    return alice;
  };
  auto alice = start_alice();
  pair.h->runtime->SetRelayAuthority(authority);
  pair.b->runtime->SetRelayAuthority(authority);
  auto const id = pair.AddRoom({"H", "B", "A"});
  alice->Expect(id, "H");
  CHECK(pair.h->runtime->QueueInitialState(id, "A"));
  pair.Bootstrap(id);
  CHECK(alice->Room(id).text == "room:");

  auto const event_id = pair.b->Append(id, "|Bob", 10);
  auto const* frame = pair.b->Room(id).local_state->FindLocalFrame(event_id);
  CHECK(frame != nullptr && frame->stamp.author_uid == "B");
  auto const frozen = frame->bytes;

  CHECK(alice->transport->Send("H", frozen));
  auto const unknown_relay = pair.Packet(SharedSyncKind::Event, "A", event_id);
  auto const rejected = pair.h->runtime->rejected_messages();
  CHECK(pair.network.Deliver(unknown_relay.id));
  CHECK(pair.h->runtime->rejected_messages() == rejected + 1);
  CHECK(pair.h->Room(id).text == "room:");
  CHECK(pair.network.PendingPackets().empty());

  alice.reset();
  pair.network.SetAvailability("A", LinkAvailability::Offline);
  pair.b->runtime->Service(0);
  auto const original = pair.Packet(SharedSyncKind::Event, "B", event_id);
  CHECK(original.destination == "H" && original.bytes == frozen);
  CHECK(pair.network.Deliver(original.id));
  pair.Drain();
  CHECK(pair.h->Room(id).text == "room:|Bob");
  auto const* pending = pair.h->Peer(id, "A").FindPending(event_id);
  CHECK(pending != nullptr && pending->bytes == frozen);

  pair.RestartH();
  pair.h->runtime->SetRelayAuthority(authority);
  pending = pair.h->Peer(id, "A").FindPending(event_id);
  CHECK(pending != nullptr && pending->bytes == frozen);
  alice = start_alice();
  CHECK(alice->Room(id).text == "room:");
  pair.network.SetAvailability("A", LinkAvailability::Online);
  CHECK(alice->transport->Send("H", frozen));
  auto const known_relay = pair.Packet(SharedSyncKind::Event, "A", event_id);
  CHECK(pair.network.Deliver(known_relay.id));
  auto const verified_ack = pair.Packet(SharedSyncKind::Ack, "H", event_id);
  CHECK(verified_ack.destination == "A");
  CHECK(pair.network.Drop(verified_ack.id));
  CHECK(pair.h->Room(id).text == "room:|Bob");

  pair.h->runtime->Service(pair.network.NowUs());
  auto const replay = pair.Packet(SharedSyncKind::Event, "H", event_id);
  CHECK(replay.destination == "A" && replay.bytes == frozen);
  auto const duplicate = pair.network.Duplicate(replay.id);
  CHECK(duplicate != 0 && pair.network.Deliver(replay.id) &&
        pair.network.Deliver(duplicate));
  CHECK(alice->Room(id).text == "room:|Bob");
  auto const* seen = alice->Room(id).local_state->FindStreamEvent(event_id);
  CHECK(seen != nullptr && seen->author_uid == "B");
  auto const ack = pair.Packet(SharedSyncKind::Ack, "A", event_id);
  auto forged = pair.Decode(ack);
  ++forged.stamp.index;
  std::vector<std::uint8_t> wrong_ack;
  CHECK(SerializeSharedSyncMessage(forged, wrong_ack));
  CHECK(alice->endpoint->Send("H", wrong_ack));
  CHECK(pair.network.Deliver(pair.network.PendingPackets().back().id));
  CHECK(pair.h->Peer(id, "A").FindPending(event_id) != nullptr);
  CHECK(pair.network.Deliver(ack.id));
  CHECK(pair.h->Peer(id, "A").FindPending(event_id) == nullptr);
  pair.Drain();

  // If the host is silent, another participant keeps the same durable relay
  // obligation. The host waits for an authenticated author copy before ACKing.
  pair.network.SetAvailability("H", LinkAvailability::Offline);
  auto const alice_event = alice->Append(id, "|Alice", 20);
  alice->runtime->Service(pair.network.NowUs());
  auto const to_bob = pair.Packet(SharedSyncKind::Event, "A", alice_event);
  CHECK(to_bob.destination == "B" && pair.network.Deliver(to_bob.id));
  pair.Drain();
  auto const* towards_host = pair.b->Peer(id, "H").FindPending(alice_event);
  CHECK(towards_host != nullptr && towards_host->bytes == to_bob.bytes);

  pair.network.SetAvailability("H", LinkAvailability::Online);
  pair.b->runtime->Service(pair.network.NowUs());
  auto const premature = pair.Packet(SharedSyncKind::Event, "B", alice_event);
  CHECK(premature.destination == "H" && pair.network.Deliver(premature.id));
  pair.Drain();
  CHECK(pair.h->Room(id).text == "room:|Bob");
  CHECK(pair.b->Peer(id, "H").FindPending(alice_event) != nullptr);

  alice->runtime->Service(pair.network.NowUs());
  auto const authored = pair.Packet(SharedSyncKind::Event, "A", alice_event);
  CHECK(authored.destination == "H" && pair.network.Deliver(authored.id));
  pair.Drain();
  pair.network.AdvanceTo(kRetry);
  pair.b->runtime->Service(kRetry);
  pair.Drain();
  CHECK(pair.h->Room(id).text == "room:|Bob|Alice");
  CHECK(pair.b->Peer(id, "H").FindPending(alice_event) == nullptr);
}

void TestInitialStateWinsSingleMessageBackpressure() {
  Pair pair;
  auto const id = pair.AddRoom();
  auto const seed = pair.h->Append(id, "|H10", 10);
  bool const queued = pair.h->runtime->QueueInitialState(id, "B");
  CHECK(queued);
  auto const& pending = pair.h->Peer(id, "B").pending_packets;
  CHECK(pending.size() == 2 && !pending.front().initial &&
        pending.back().initial);
  auto const frozen_initial = pending.back();
  CHECK(pair.b->app->rooms.empty());
  pair.h->transport->send_budget = 1;
  pair.Service(0);
  auto const wire = pair.network.PendingPackets();
  CHECK(wire.size() == 1);
  auto const message = pair.Decode(wire.front());
  CHECK(message.kind == SharedSyncKind::InitialState);
  CHECK(wire.front().bytes == frozen_initial.bytes);
  CHECK(message.covered_events == std::vector<ae::ObjId>{seed});
  CHECK(pair.sent.size() == 1 &&
        pair.sent.front().message.kind == SharedSyncKind::InitialState);
  pair.Drain();
  pair.Equal(id, 1);
  CHECK(pair.h->Peer(id, "B").initial_complete);
  CHECK(pair.h->Peer(id, "B").HasDelivered(seed));
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());
  pair.h->transport->send_budget = 1;
  pair.Service(kRetry);
  CHECK(pair.network.PendingPackets().empty());
  // Once initial coverage is acknowledged, the same constrained transport
  // delivers a later Event normally without replaying the covered seed.
  auto const later = pair.h->Append(id, "|H20", 20);
  pair.Service(kRetry);
  auto const next = pair.Packet(SharedSyncKind::Event, "H", later);
  CHECK(pair.Decode(next).event_id == later);
  pair.Drain();
  pair.Equal(id, 2);
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());
  CHECK(pair.checked_acks >= 2);
}

void TestInitialLossFrozenCoverageAndLateEvent() {
  Pair pair;
  auto const id = pair.AddRoom();
  auto seed = AppendSyncTextEvent::ptr::Create(ae::CreateWith{*pair.h->domain});
  seed->text = "seed";
  seed->room_reference = pair.h->runtime->FindNode(id);
  pair.h->Room(id).InsertSeed(seed, 10);
  bool queued = pair.h->runtime->QueueInitialState(id, "B");
  CHECK(queued);
  pair.Service(0);
  auto first = pair.Packet(SharedSyncKind::InitialState, "H");
  bool dropped = pair.network.Drop(first.id);
  CHECK(dropped);
  auto const later = pair.h->Append(id, "|late", 20);
  pair.Service(kRetry - 1);
  auto const early_event = pair.Packet(SharedSyncKind::Event, "H", later);
  bool delivered = pair.network.Deliver(early_event.id);
  CHECK(delivered);
  CHECK(pair.b->app->rooms.empty());
  CHECK(pair.network.PendingPackets().empty());  // No premature Event ACK.
  pair.Service(kRetry);
  auto retry = pair.Packet(SharedSyncKind::InitialState, "H");
  CHECK(retry.bytes == first.bytes);
  CHECK(pair.Decode(retry).packet_id == pair.Decode(first).packet_id);
  delivered = pair.network.Deliver(retry.id);
  CHECK(delivered);
  auto const ack = pair.Packet(SharedSyncKind::Ack, "B");
  dropped = pair.network.Drop(ack.id);
  CHECK(dropped);
  CHECK(pair.b->Room(id).text == "room:seed");
  pair.Service(2 * kRetry);
  pair.Drain(true);
  pair.Service(3 * kRetry);
  pair.Drain();
  pair.Equal(id, 2);
  CHECK(pair.h->Peer(id, "B").HasDelivered(seed.id()));
  CHECK(pair.h->Peer(id, "B").HasDelivered(later));
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());
  CHECK(pair.checked_acks >= 3);
}

void TestInitialRestartBeforeSendAndAfterApply() {
  Pair pair;
  auto const id = pair.AddRoom();
  bool const queued = pair.h->runtime->QueueInitialState(id, "B");
  CHECK(queued);
  auto const frozen = pair.h->Peer(id, "B").pending_packets.front();
  CHECK(frozen.initial);
  CHECK(pair.network.PendingPackets().empty());
  CHECK(pair.b->app->expected_rooms.size() == 1);
  pair.RestartH();  // Pending was saved before the first Send.
  pair.RestartB();  // Bootstrap config is local Application state.
  CHECK(pair.b->app->rooms.empty());
  CHECK(pair.b->app->expected_rooms.size() == 1);
  CHECK(pair.b->app->expected_rooms[0].id == id);
  CHECK(pair.b->app->expected_rooms[0].source == "H");
  pair.Service(0);
  auto const initial = pair.Packet(SharedSyncKind::InitialState, "H");
  CHECK(initial.bytes == frozen.bytes);
  CHECK(pair.Decode(initial).packet_id == frozen.packet_id);
  bool delivered = pair.network.Deliver(initial.id);
  CHECK(delivered);
  CHECK(pair.b->app->expected_rooms.empty());
  CHECK(pair.b->app->rooms.size() == 1);
  auto const ack = pair.Packet(SharedSyncKind::Ack, "B");
  bool const dropped = pair.network.Drop(ack.id);
  CHECK(dropped);
  pair.RestartB();  // Initial root + receipt survived; the ACK did not arrive.
  CHECK(pair.b->app->expected_rooms.empty());
  CHECK(pair.b->app->rooms.size() == 1);
  CHECK(pair.b->Peer(id, "H").HasReceivedInitial(frozen.packet_id));
  pair.Service(kRetry);
  auto const retry = pair.Packet(SharedSyncKind::InitialState, "H");
  CHECK(retry.bytes == frozen.bytes);
  pair.Drain();
  CHECK(pair.h->Peer(id, "B").initial_complete);
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());
  CHECK(pair.b->app->rooms.size() == 1);
  pair.Equal(id, 0);
}

void TestLiveEventLossDuplicateAndReorderedBothDirections() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const e20 = pair.h->Append(id, "|20", 20);
  pair.Service(0);
  auto first = pair.Packet(SharedSyncKind::Event, "H", e20);
  bool dropped = pair.network.Drop(first.id);
  CHECK(dropped);
  auto const e10 = pair.b->Append(id, "|10", 10);
  auto const e30 = pair.h->Append(id, "|30", 30);
  pair.Service(kRetry - 1);
  auto duplicate_packet = pair.Packet(SharedSyncKind::Event, "H", e30);
  auto const duplicate = pair.network.Duplicate(duplicate_packet.id);
  CHECK(duplicate != 0);
  pair.Drain(true);
  CHECK(pair.h->Peer(id, "B").FindPending(pair.Decode(first).packet_id));
  pair.Service(kRetry);
  auto retry = pair.Packet(SharedSyncKind::Event, "H", e20);
  CHECK(retry.bytes == first.bytes);
  pair.Drain(true);
  pair.Equal(id, 3);
  CHECK(pair.h->Room(id).text == "room:|10|20|30");
  CHECK(pair.h->Peer(id, "B").HasDelivered(e30));
  CHECK(pair.h->Peer(id, "B").HasDelivered(e20));
  CHECK(pair.b->Peer(id, "H").HasDelivered(e10));
}

void TestRefusedSendDoesNotStartAckTimeout() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const event = pair.h->Append(id, "|backpressure", 100);
  pair.h->transport->send_budget = 0;
  auto const before = pair.sent.size();
  pair.Service(0);
  CHECK(pair.sent.size() == before);
  CHECK(pair.network.PendingPackets().empty());
  CHECK(pair.h->Peer(id, "B").pending_packets.size() == 1);

  // Local refusal sent no bytes, so freeing capacity must permit the first
  // transmission before the ACK timeout of that refused attempt would expire.
  auto const accepted_at = kRetry - 1;
  pair.h->transport->send_budget = 1;
  pair.Service(accepted_at);
  CHECK(pair.sent.size() == before + 1);
  auto const first = pair.Packet(SharedSyncKind::Event, "H", event);
  bool const delivered = pair.network.Deliver(first.id);
  CHECK(delivered);
  auto const ack = pair.Packet(SharedSyncKind::Ack, "B");
  bool const lost_ack = pair.network.Drop(ack.id);
  CHECK(lost_ack);

  pair.h->transport->send_budget = 1;
  auto const before_retry = pair.sent.size();
  pair.Service(accepted_at + kRetry - 1);
  CHECK(pair.sent.size() == before_retry);
  CHECK(pair.network.PendingPackets().empty());
  CHECK(pair.h->Peer(id, "B").pending_packets.size() == 1);
  pair.Service(accepted_at + kRetry);
  CHECK(pair.sent.size() == before_retry + 1);
  auto const retry = pair.Packet(SharedSyncKind::Event, "H", event);
  CHECK(retry.bytes == first.bytes);
  CHECK(pair.Decode(retry).packet_id == pair.Decode(first).packet_id);
  pair.Drain();
  pair.Equal(id, 1);
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());

  pair.h->transport->send_budget = 1;
  auto const after_ack = pair.sent.size();
  pair.Service(accepted_at + 2 * kRetry);
  pair.Service(accepted_at + 3 * kRetry);
  CHECK(pair.sent.size() == after_ack);
}

void TestNewEventUsesFreedSlotBeforeRetry() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const first = pair.h->Append(id, "|first", 100);
  pair.h->transport->send_budget = 1;
  pair.Service(0);
  auto const in_flight = pair.Packet(SharedSyncKind::Event, "H", first);

  auto const second = pair.h->Append(id, "|second", 101);
  pair.h->transport->send_budget = 0;
  pair.Service(kRetry);
  pair.h->transport->send_budget = 1;
  pair.Service(kRetry + 1);
  auto const next = pair.Packet(SharedSyncKind::Event, "H", second);
  CHECK(next.id != in_flight.id);
  CHECK(pair.network.PendingPackets().size() == 2);

  pair.h->transport->send_budget = 1;
  pair.Service(kRetry + 2);
  CHECK(pair.network.PendingPackets().size() == 3);
  pair.Drain();
  pair.Equal(id, 2);
}

void TestSynchronousPrefixAckStopsCurrentRetries() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const first = pair.h->Append(id, "|first", 100);
  auto const second = pair.h->Append(id, "|second", 200);
  pair.Service(0);
  CHECK(pair.network.Drop(pair.Packet(SharedSyncKind::Event, "H", first).id));
  CHECK(pair.network.Deliver(
      pair.Packet(SharedSyncKind::Event, "H", second).id));
  pair.Drain();
  CHECK(pair.h->Peer(id, "B").pending_packets.size() == 2);

  // Filling the gap returns the cumulative ACK inline during the first retry.
  // The later event then disappears from the live queue during this Service.
  pair.h->transport->on_accepted = [&] { pair.Drain(); };
  auto const before = pair.sent.size();
  pair.Service(kRetry);

  CHECK(pair.sent.size() == before + 2);  // One retry, one cumulative ACK.
  CHECK(pair.sent[before].message.event_id == first);
  CHECK(pair.sent.back().message.kind == SharedSyncKind::Ack);
  CHECK(pair.sent.back().message.received_prefix.index == 2);
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());
  pair.Equal(id, 2);
}

void TestMaterializedNotificationsSurviveReorderAndIgnoreDuplicateAck() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  std::size_t h_changes = 0, b_changes = 0;
  auto const changed = [](void* ctx, Node&) {
    ++*static_cast<std::size_t*>(ctx);
  };
  pair.h->Room(id).BindMaterializedChangeNotifier(&h_changes, changed);
  pair.b->Room(id).BindMaterializedChangeNotifier(&b_changes, changed);
  auto const e20 = pair.h->Append(id, "|20", 20);
  pair.h->Append(id, "|30", 30);
  pair.b->Append(id, "|10", 10);
  CHECK(h_changes == 2 && b_changes == 1);
  pair.Service(0);
  auto const frozen = pair.Packet(SharedSyncKind::Event, "H", e20);
  pair.Drain(true);  // Mid-journal replay on both replicas.
  pair.Equal(id, 3);
  CHECK(h_changes > 2 && b_changes > 1);
  CHECK(pair.h->Room(id).MaterializedChangeContext() == &h_changes);
  CHECK(pair.b->Room(id).MaterializedChangeContext() == &b_changes);
  auto const before_h = h_changes, before_b = b_changes;
  bool const sent = pair.h->endpoint->Send("B", frozen.bytes);
  CHECK(sent);
  pair.Drain();  // Re-ACK already applied Event, no materialized change.
  pair.Service(kRetry);
  CHECK(h_changes == before_h && b_changes == before_b);
  pair.h->Room(id).ClearMaterializedChangeNotifier();
  pair.b->Room(id).ClearMaterializedChangeNotifier();
}

void TestLostAckAndReceiverRestart() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const event = pair.h->Append(id, "|once", 100);
  CHECK(pair.h->transport->Availability("B") == LinkAvailability::Unknown);
  CHECK(pair.b->transport->Availability("H") == LinkAvailability::Unknown);
  pair.Service(0);
  auto const data = pair.Packet(SharedSyncKind::Event, "H", event);
  auto const first_sends = pair.sent.size();
  bool const lost_event = pair.network.Drop(data.id);
  CHECK(lost_event);
  pair.Service(kRetry - 1);
  CHECK(pair.sent.size() == first_sends);
  pair.Service(kRetry);
  CHECK(pair.sent.size() == first_sends + 1);
  auto const after_loss = pair.Packet(SharedSyncKind::Event, "H", event);
  CHECK(after_loss.bytes == data.bytes);
  bool delivered = pair.network.Deliver(after_loss.id);
  CHECK(delivered);
  auto const ack = pair.Packet(SharedSyncKind::Ack, "B");
  bool dropped = pair.network.Drop(ack.id);
  CHECK(dropped);
  CHECK(pair.h->Peer(id, "B").pending_packets.size() == 1);
  pair.RestartB();  // Apply/persist survived; the ACK did not arrive.
  pair.Equal(id, 1);
  auto const before_ack_retry = pair.sent.size();
  pair.Service(2 * kRetry - 1);
  CHECK(pair.sent.size() == before_ack_retry);
  CHECK(pair.h->Peer(id, "B").pending_packets.size() == 1);
  pair.Service(2 * kRetry);
  CHECK(pair.sent.size() == before_ack_retry + 1);
  auto const retried = pair.Packet(SharedSyncKind::Event, "H", event);
  CHECK(retried.bytes == data.bytes);
  auto const duplicate = pair.network.Duplicate(retried.id);
  CHECK(duplicate != 0);
  pair.Drain();
  pair.Equal(id, 1);
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());
  auto const sends = pair.sent.size();
  pair.RestartH();  // Saved ACK must not become pending again.
  pair.Service(3 * kRetry);
  CHECK(pair.sent.size() == sends);
  pair.Equal(id, 1);
  auto const next = pair.h->Append(id, "|after-restart", 200);
  CHECK(pair.h->Peer(id, "B").pending_packets.size() == 1);
  pair.Service(3 * kRetry);
  CHECK(pair.sent.size() == sends + 1);
  CHECK(pair.Packet(SharedSyncKind::Event, "H", next).bytes ==
        pair.h->Peer(id, "B").pending_packets.front().bytes);
  pair.Drain();
  pair.Equal(id, 2);
}

void TestFastAckRecoversFromLastSavedCheckpoint() {
  CheckpointDirectory receiver_checkpoint;
  Pair pair{true, receiver_checkpoint.path};
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto resume_receiver = [&](std::uint64_t now) {
    CHECK(pair.b->runtime->RequestResume(id, "H"));
    auto deliver = [&](SharedSyncKind kind, char const* source) {
      pair.Service(now);
      CHECK(pair.network.Deliver(pair.Packet(kind, source).id));
    };
    deliver(SharedSyncKind::Resume, "B");
    deliver(SharedSyncKind::ResumeChallenge, "H");
    deliver(SharedSyncKind::ResumeConfirm, "B");
    deliver(SharedSyncKind::ResumeReady, "H");
  };
  resume_receiver(0);

  auto const earlier = pair.h->Append(id, "|already-saved", 100);
  pair.Service(0);
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::Event, "H", earlier).id));
  pair.Drain();
  CHECK(pair.b->runtime->CommitCheckpoint(id));
  pair.Drain();
  CHECK(!pair.h->Peer(id, "B").FindPending(earlier));

  auto const before = pair.disk_b.saves;
  auto const event = pair.h->Append(id, "|not-lost", 200);
  pair.Service(0);
  auto const original = pair.Packet(SharedSyncKind::Event, "H", event);
  CHECK(pair.network.Deliver(original.id));
  auto const fast = pair.Packet(SharedSyncKind::FastAck, "B");
  CHECK(pair.Decode(fast).packet_id == event);
  auto const stale = pair.network.Duplicate(fast.id);
  CHECK(stale != 0);
  CHECK(pair.network.Deliver(fast.id));
  pair.Equal(id, 2);
  CHECK(pair.disk_b.saves == before);
  CHECK(pair.h->Peer(id, "B").FindPending(event));

  pair.Service(kRetry);
  // The first retry interval is suppressed while B is alive. Its duplicate
  // receipt remains in flight across the restart.
  CHECK(std::count_if(pair.sent.begin(), pair.sent.end(), [&](Sent const& frame) {
    return frame.source == "H" && frame.message.kind == SharedSyncKind::Event &&
           frame.message.event_id == event;
  }) == 1);
  CHECK(std::filesystem::is_regular_file(receiver_checkpoint.path / "user.bin"));
  CHECK(pair.disk_b.storage.state.empty());
  pair.RestartB();
  CHECK(pair.b->Room(id).text == "room:|already-saved");
  CHECK(pair.b->Room(id).journal.size() == 1);
  CHECK(pair.b->Room(id).journal.front().event.id() == earlier);
  resume_receiver(kRetry);
  pair.Service(kRetry);
  auto const first_replay = pair.Packet(SharedSyncKind::Event, "H", event);
  CHECK(pair.Decode(first_replay).stamp == pair.Decode(original).stamp);
  CHECK(pair.network.Drop(first_replay.id));
  CHECK(pair.network.Deliver(stale));

  // An old fast receipt must not defer retry in the new receiver session.
  pair.Service(2 * kRetry);
  auto const replay = pair.Packet(SharedSyncKind::Event, "H", event);
  CHECK(pair.network.Duplicate(replay.id) != 0);
  pair.Drain();
  pair.Equal(id, 2);
  CHECK(pair.h->Peer(id, "B").FindPending(event));
  CHECK(std::count_if(pair.sent.begin(), pair.sent.end(), [&](Sent const& frame) {
    return frame.source == "H" && frame.message.kind == SharedSyncKind::Event &&
           frame.message.event_id == earlier;
  }) == 1);

  CHECK(pair.b->runtime->CommitCheckpoint(id));
  pair.Service(2 * kRetry);
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::Saved, "B").id));
  pair.Drain();
  CHECK(!pair.h->Peer(id, "B").FindPending(event));
  pair.RestartB();
  pair.Equal(id, 2);

  resume_receiver(2 * kRetry);
  auto const lost_saved = pair.h->Append(id, "|saved-reply-lost", 300);
  pair.Service(2 * kRetry);
  pair.Drain();
  CHECK(pair.b->runtime->CommitCheckpoint(id));
  CHECK(pair.network.Drop(pair.Packet(SharedSyncKind::Saved, "B").id));
  CHECK(pair.h->Peer(id, "B").FindPending(lost_saved));

  // A lost Saved frame leaves the original packet queued. Retrying the event
  // elicits a durable ACK because this receiver has since saved the event.
  pair.Service(6 * kRetry);
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::Event, "H", lost_saved).id));
  auto const ack = pair.Packet(SharedSyncKind::Ack, "B", lost_saved);
  CHECK(pair.network.Deliver(ack.id));
  CHECK(!pair.h->Peer(id, "B").FindPending(lost_saved));
  pair.Equal(id, 3);
}

void TestResumeReplaysAcknowledgedRetainedEventAfterRollback() {
  Pair pair{true, {}, SharedSyncCheckpointPolicy{.interval = std::chrono::microseconds{0}}};
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  pair.ResumeReceiver(id, 0);
  auto const archived = pair.disk_b.storage;
  auto const event = pair.h->Append(id, "|acknowledged-before-rollback", 100);
  pair.Service(10);
  pair.Drain();
  CHECK(!pair.h->Peer(id, "B").FindPending(event));
  pair.Equal(id, 1);
  pair.disk_b.storage = archived;
  pair.RestartB();
  pair.ResumeReceiver(id, kRetry);
  pair.Service(2 * kRetry);
  pair.Drain();
  pair.Equal(id, 1);
  CHECK(!pair.h->Peer(id, "B").FindPending(event));
}

void TestCheckpointIntervalBatchesReceiptsAndProgress() {
  Pair pair{true, {}, SharedSyncCheckpointPolicy{
      .interval = std::chrono::microseconds{50}, .publish_progress = true}};
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  pair.ResumeReceiver(id, 0);
  auto const saves = pair.disk_b.saves;

  auto const first = pair.h->Append(id, "|first", 100);
  pair.Service(10);
  pair.Drain();
  auto const second = pair.h->Append(id, "|second", 200);
  pair.Service(30);
  pair.Drain();
  pair.Equal(id, 2);
  CHECK(pair.h->Peer(id, "B").FindPending(first));
  CHECK(pair.h->Peer(id, "B").FindPending(second));

  CHECK(pair.h->runtime->PublishProgress(id));
  pair.Service(40);
  pair.Drain();
  pair.Service(59);
  CHECK(pair.disk_b.saves == saves);
  pair.Service(60);
  CHECK(pair.disk_b.saves == saves + 1);
  auto const saved = pair.Decode(pair.Packet(SharedSyncKind::Saved, "B"));
  CHECK((saved.saved_prefixes == std::vector<SharedStreamCursor>{{"H", 2, 200}}));
  auto const report = pair.Decode(pair.Packet(SharedSyncKind::Progress, "B"));
  CHECK((report.progress.received.back() == SharedStreamCursor{"H", 2, 200}));
  pair.Drain();
  CHECK(!pair.h->Peer(id, "B").FindPending(first));
  CHECK(!pair.h->Peer(id, "B").FindPending(second));
  // The existing ACK for a progress report may persist its outgoing ledger.
  // A timer alone should never produce another periodic checkpoint.
  auto const settled = pair.disk_b.saves;
  pair.Service(120);
  pair.Drain();
  CHECK(pair.disk_b.saves == settled);
  pair.RestartB();
  pair.Equal(id, 2);
}

void TestZeroCheckpointIntervalSavesBeforeEachReceipt() {
  Pair pair{true, {}, SharedSyncCheckpointPolicy{.interval = std::chrono::microseconds{0}}};
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  pair.ResumeReceiver(id, 0);
  auto const saves = pair.disk_b.saves;

  auto const first = pair.h->Append(id, "|first", 100);
  pair.Service(0);
  auto const packet = pair.Packet(SharedSyncKind::Event, "H", first);
  auto const duplicate = pair.network.Duplicate(packet.id);
  CHECK(duplicate != 0 && pair.network.Deliver(packet.id));
  CHECK(pair.disk_b.saves == saves + 1);
  auto const saved = pair.Decode(pair.Packet(SharedSyncKind::Saved, "B"));
  CHECK((saved.saved_prefixes == std::vector<SharedStreamCursor>{{"H", 1, 100}}));
  CHECK(pair.network.Deliver(duplicate));
  CHECK(pair.disk_b.saves == saves + 1);
  pair.Drain();

  auto const second = pair.h->Append(id, "|second", 200);
  pair.Service(0);
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::Event, "H", second).id));
  CHECK(pair.disk_b.saves == saves + 2);
  pair.Drain();
  CHECK(!pair.h->Peer(id, "B").FindPending(second));
  pair.Equal(id, 2);
}

void TestDisabledCheckpointNeverConfirmsUnsavedEvents() {
  Pair pair{true, {}, SharedSyncCheckpointPolicy{}};
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const saves = pair.disk_b.saves;
  auto const event = pair.h->Append(id, "|memory-only", 100);
  pair.Service(0);
  pair.Drain();
  CHECK(pair.disk_b.saves == saves);
  CHECK(pair.h->Peer(id, "B").FindPending(event));

  pair.ResumeReceiver(id, 0);
  pair.Service(kRetry);
  auto const replay = pair.Packet(SharedSyncKind::Event, "H", event);
  CHECK(pair.network.Deliver(replay.id));
  pair.Packet(SharedSyncKind::FastAck, "B", event);
  pair.Drain();
  pair.Service(10 * kRetry);
  pair.Drain();
  CHECK(!pair.b->runtime->CommitCheckpoint(id));
  CHECK(!pair.b->runtime->PublishProgress(id));
  CHECK(pair.disk_b.saves == saves);
  CHECK(pair.h->Peer(id, "B").FindPending(event));
  CHECK(std::none_of(pair.sent.begin(), pair.sent.end(), [&](Sent const& frame) {
    return frame.source == "B" && (frame.message.kind == SharedSyncKind::Saved ||
           (frame.message.kind == SharedSyncKind::Ack && frame.message.event_id == event));
  }));
  pair.Equal(id, 1);

  auto link = SharedLinkDescriptor::ptr::Create(ae::CreateWith{*pair.h->domain});
  link->endpoint_uid = "C";
  InitializeRuntimeNode(*link);
  auto join = AddSharedLinkEvent::ptr::Create(ae::CreateWith{*pair.h->domain});
  join->link = std::move(link);
  auto const admission = join.id();
  CHECK(pair.h->runtime->AdmitPeer(id, std::move(join), "C", 200));
  pair.Service(10 * kRetry);
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::Event, "H", admission).id));
  CHECK(pair.b->Peer(id, "C").link.is_valid());
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::FastAck, "B", admission).id));
  CHECK(pair.h->Peer(id, "B").FindPending(event));
  CHECK(pair.h->Peer(id, "B").FindPending(admission));
}

void TestSharedSubmitAndAuthorizedRemoval() {
  Pair pair;
  MemoryLink third{pair.network, "C"};
  auto const id = pair.AddRoom({"H", "B", "C"});
  pair.Bootstrap(id);
  pair.h->runtime->SetMembershipAuthority("H");
  pair.b->runtime->SetMembershipAuthority("H");
  auto change = AppendSyncTextEvent::ptr::Create(ae::CreateWith{*pair.h->domain});
  change->text = "local";
  change->room_reference = pair.h->runtime->FindNode(id);
  CHECK(pair.h->Room(id).Submit(change));
  CHECK(pair.h->Room(id).text == "room:local");
  CHECK(pair.b->Room(id).text == "room:");
  pair.Service(0);
  pair.Drain();
  CHECK(pair.b->Room(id).text == "room:local");
  auto denied = RemoveSharedLinkEvent::ptr::Create(ae::CreateWith{*pair.b->domain});
  denied->endpoint_uid = "C";
  CHECK(!pair.b->Room(id).Submit(denied));
  auto remove = RemoveSharedLinkEvent::ptr::Create(ae::CreateWith{*pair.h->domain});
  remove->endpoint_uid = "C";
  CHECK(pair.h->runtime->RemovePeer(id, remove));
  pair.Service(kRetry);
  pair.Drain();
  CHECK(pair.h->Room(id).links.size() == 2);
  CHECK(pair.b->Room(id).links.size() == 2);
  CHECK(pair.b->Room(id).local_state->peers.size() == 1);
  pair.RestartB();
  CHECK(pair.b->Room(id).links.size() == 2);
  CHECK(pair.b->Room(id).text == "room:local");
}

void TestCheckpointIntervalAllowsLegacySenderWithoutResume() {
  Pair pair{false, {}, SharedSyncCheckpointPolicy{.interval = std::chrono::microseconds{50}}};
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const saves = pair.disk_b.saves;
  auto const event = pair.h->Append(id, "|mixed-version", 100);
  pair.Service(0);
  pair.Drain();
  CHECK(pair.disk_b.saves == saves);
  pair.Service(50);
  CHECK(pair.disk_b.saves == saves + 1);
  CHECK(pair.h->Peer(id, "B").FindPending(event));

  pair.Service(kRetry);
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::Event, "H", event).id));
  auto const ack = pair.Packet(SharedSyncKind::Ack, "B", event);
  CHECK(pair.network.Deliver(ack.id));
  CHECK(!pair.h->Peer(id, "B").FindPending(event));
  CHECK(pair.disk_b.saves == saves + 1);
  pair.Equal(id, 1);
}

void TestFastAckReopensSessionAfterSenderRestart() {
  Pair pair{true};
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  pair.ResumeReceiver(id, 0);
  auto const event = pair.h->Append(id, "|after-sender-restart", 100);
  pair.Service(0);
  pair.Drain();
  pair.RestartH();

  pair.Service(0);
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::Event, "H", event).id));
  CHECK(pair.network.Deliver(pair.Packet(SharedSyncKind::FastAck, "B", event).id));
  pair.Packet(SharedSyncKind::ResumeChallenge, "H");
  pair.Drain();
  pair.Service(0);
  pair.Drain();
  auto const sent = pair.sent.size();
  pair.Service(kRetry);
  CHECK(pair.sent.size() == sent);
  CHECK(pair.h->Peer(id, "B").FindPending(event));
  CHECK(pair.b->runtime->CommitCheckpoint(id));
  pair.Drain();
  CHECK(!pair.h->Peer(id, "B").FindPending(event));
  pair.Equal(id, 1);
}

void TestPendingBeforeSendAndBothSidesRestart() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const h_event = pair.h->Append(id, "|H", 100);
  auto const b_event = pair.b->Append(id, "|B", 200);
  CHECK(pair.network.PendingPackets().empty());
  auto const frozen_h = pair.h->Peer(id, "B").pending_packets.front();
  auto const frozen_b = pair.b->Peer(id, "H").pending_packets.front();
  pair.RestartH();
  pair.RestartB();
  CHECK(pair.h->Peer(id, "B").pending_packets.front().bytes == frozen_h.bytes);
  CHECK(pair.b->Peer(id, "H").pending_packets.front().bytes == frozen_b.bytes);
  pair.Service(0);
  CHECK(pair.Packet(SharedSyncKind::Event, "H", h_event).bytes ==
        frozen_h.bytes);
  CHECK(pair.Packet(SharedSyncKind::Event, "B", b_event).bytes ==
        frozen_b.bytes);
  pair.Drain(true);
  pair.Equal(id, 2);
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());
  CHECK(pair.b->Peer(id, "H").pending_packets.empty());
}

void TestWrongAckOfflinePacingAndNodeIsolation() {
  Pair pair;
  auto const first_id = pair.AddRoom();
  pair.Bootstrap(first_id);
  auto const second_id = pair.AddRoom();
  pair.Bootstrap(second_id);
  auto const event1 = pair.h->Append(first_id, "|one", 100);
  auto const event2 = pair.h->Append(second_id, "|two", 200);
  pair.Service(0);
  auto const data1 = pair.Packet(SharedSyncKind::Event, "H", event1);
  auto const data2 = pair.Packet(SharedSyncKind::Event, "H", event2);
  auto const message = pair.Decode(data1);
  SharedSyncMessage forged;
  forged.kind = SharedSyncKind::Ack;
  forged.acknowledged_kind = SharedSyncKind::Event;
  forged.node_id = message.node_id;
  forged.packet_id = message.packet_id;
  forged.event_id = message.event_id;
  forged.stamp = message.stamp;
  forged.received_prefix = {"H", message.stamp.index,
                            message.stamp.timestamp_us};
  auto send_forged = [&](MemoryLink& endpoint, SharedSyncMessage const& ack) {
    std::vector<std::uint8_t> bytes;
    bool const serialized = SerializeSharedSyncMessage(ack, bytes);
    CHECK(serialized);
    bool const sent = endpoint.Send("H", bytes);
    CHECK(sent);
    auto const packet = pair.network.PendingPackets().back();
    bool const delivered = pair.network.Deliver(packet.id);
    CHECK(delivered);
  };
  MemoryLink stranger{pair.network, "stranger"};
  send_forged(stranger, forged);
  forged.node_id = second_id;
  send_forged(*pair.b->endpoint, forged);
  forged.node_id = first_id;
  forged.packet_id = ae::ObjId::GenerateUnique();
  send_forged(*pair.b->endpoint, forged);
  CHECK(pair.h->Peer(first_id, "B").pending_packets.size() == 1);
  CHECK(pair.h->Peer(second_id, "B").pending_packets.size() == 1);
  bool delivered = pair.network.Deliver(data1.id);
  CHECK(delivered);
  auto const ack1 = pair.Packet(SharedSyncKind::Ack, "B");
  delivered = pair.network.Deliver(ack1.id);
  CHECK(delivered);
  CHECK(pair.h->Peer(first_id, "B").pending_packets.empty());
  CHECK(pair.h->Peer(second_id, "B").pending_packets.size() == 1);
  bool dropped = pair.network.Drop(data2.id);
  CHECK(dropped);

  pair.network.SetAvailability("B", LinkAvailability::Offline);
  auto const sends = pair.sent.size();
  pair.Service(50 * kRetry);
  pair.Service(100 * kRetry);
  CHECK(pair.sent.size() == sends);
  CHECK(pair.h->Peer(second_id, "B").pending_packets.size() == 1);
  pair.network.SetAvailability("B", LinkAvailability::Online);
  pair.Service(100 * kRetry);
  auto const resumed = pair.Packet(SharedSyncKind::Event, "H", event2);
  CHECK(resumed.bytes == data2.bytes);
  auto const after_resume = pair.sent.size();
  pair.Service(100 * kRetry);
  pair.Service(101 * kRetry - 1);
  CHECK(pair.sent.size() == after_resume);
  pair.Service(101 * kRetry);
  CHECK(pair.sent.size() == after_resume + 1);
  pair.Drain(true);
  pair.Equal(first_id, 1);
  pair.Equal(second_id, 1);
}

void TestDuplicateInitialDoesNotReplaceLiveReplica() {
  Pair pair;
  auto const id = pair.AddRoom();
  bool const queued = pair.h->runtime->QueueInitialState(id, "B");
  CHECK(queued);
  pair.Service(0);
  auto const initial = pair.Packet(SharedSyncKind::InitialState, "H");
  bool delivered = pair.network.Deliver(initial.id);
  CHECK(delivered);
  auto const ack = pair.Packet(SharedSyncKind::Ack, "B");
  bool dropped = pair.network.Drop(ack.id);
  CHECK(dropped);
  auto const b_event = pair.b->Append(id, "|B-local", 100);
  pair.Service(0);
  pair.Drain();
  pair.Equal(id, 1);
  pair.RestartB();
  pair.Service(kRetry);
  auto const retry = pair.Packet(SharedSyncKind::InitialState, "H");
  CHECK(retry.bytes == initial.bytes);
  pair.Drain();
  pair.Equal(id, 1);
  CHECK(pair.b->Room(id).local_state->local_events.size() == 1);
  CHECK(pair.b->Room(id).local_state->local_events[0] == b_event);
}

void TestLocalDeliveryMetadataHasBoundedHistory() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  pair.h->Append(id, "|durable", 100);
  std::size_t host_objects = 0, peer_objects = 0;
  for (std::uint64_t turn = 1; turn != 33; ++turn) {
    CHECK(pair.h->runtime->PublishProgress(id));
    CHECK(pair.b->runtime->PublishProgress(id));
    pair.Service(turn * kRetry);
    pair.Drain();
    if (turn == 2) {
      host_objects = pair.disk_h.storage.state.size();
      peer_objects = pair.disk_b.storage.state.size();
    } else if (turn > 2) {
      CHECK(pair.disk_h.storage.state.size() <= host_objects);
      CHECK(pair.disk_b.storage.state.size() <= peer_objects);
    }
    // Durable delivery state is current local metadata. Its internal Events
    // must not retain every superseded ACK/progress/pending-packet payload.
    for (auto* replica : {pair.h.get(), pair.b.get()}) {
      CHECK(replica->Room(id).local_state->journal.empty());
      for (auto const& peer : replica->Room(id).local_state->peers) {
        CHECK(peer->journal.empty());
      }
    }
  }
  pair.Equal(id, 1);
  pair.RestartH();
  pair.RestartB();
  pair.Service(34 * kRetry);
  pair.Drain();
  pair.Equal(id, 1);
  CHECK(pair.h->Room(id).text == "room:|durable");
}

void TestEventOriginsUseOnlyReceiverSupply() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto prefab = AppendSyncTextEvent::ptr::Create(ae::CreateWith{*pair.b->domain});
  prefab->text.clear();
  prefab->room_reference = {};
  prefab.Save();
  CHECK(!pair.b->runtime->BindEventPrefab(prefab, pair.b->storage));
  prefab->SetObjectScope({{}, {}, true});
  prefab.Save();
  ae::RamDomainStorage supply;
  CHECK(!pair.b->runtime->BindEventPrefab(prefab, supply));
  supply.state.emplace(prefab.id(), pair.b->storage.state.at(prefab.id()));
  supply.object_scopes.emplace(prefab.id(), prefab->object_scope());
  CHECK(pair.b->runtime->BindEventPrefab(prefab, supply));
  auto sender = AppendSyncTextEvent::ptr::Create(
      ae::CreateWith{*pair.h->domain}.with_id(prefab.id()));
  sender->text.clear();
  sender->room_reference = {};
  sender->SetObjectScope(prefab->object_scope());
  sender.Save();
  CHECK(pair.h->runtime->BindEventPrefab(sender, supply));
  auto event = AppendSyncTextEvent::ptr::Create(ae::CreateWith{*pair.h->domain});
  event->text = "|from prefab";
  event->room_reference = {};
  auto const saved = pair.disk_h.saves;
  CHECK(!pair.h->runtime->CommitLocal(id, event, 100));
  CHECK(pair.disk_h.saves == saved && pair.h->Room(id).journal.empty());
  event->SetOriginId(prefab.id());
  CHECK(pair.h->runtime->CommitLocal(id, event, 100));
  pair.Service(0);
  auto const data = pair.Packet(SharedSyncKind::Event, "H", event.id());
  auto const valid = pair.Decode(data);
  CHECK(!valid.graph.layers.contains(prefab.id()));
  SharedGraphSnapshot initial;
  CHECK(CaptureSharedGraph(pair.h->Room(id), initial));
  CHECK(pair.b->runtime->ValidateBoundGraph(initial));
  {
    ae::RamDomainStorage scratch;
    scratch.state = initial.layers;
    ae::Domain domain{scratch};
    ae::DomainGraph read{&domain, ae::GraphSerializationScope::NetworkShared};
    auto held = read.LoadRoot(id);
    CHECK(held);
    auto* room = held.as<SyncRoom>();
    room->journal.front().event = Event::ptr::Declare(
        ae::CreateWith{domain}.with_id(prefab.id()));
    SharedGraphSnapshot invalid;
    CHECK(CaptureSharedGraph(*room, invalid));
    CHECK(!pair.b->runtime->ValidateBoundGraph(invalid));
  }
  CHECK(pair.network.Drop(data.id));
  auto const before = pair.b->storage.state;
  auto reject = [&](SharedSyncMessage invalid) {
    std::vector<std::uint8_t> bytes;
    CHECK(SerializeSharedSyncMessage(invalid, bytes));
    auto const rejected = pair.b->runtime->rejected_messages();
    auto const writes = pair.disk_b.saves;
    CHECK(pair.h->endpoint->Send("B", bytes));
    pair.Drain();
    CHECK(pair.b->runtime->rejected_messages() == rejected + 1);
    CHECK(pair.b->storage.state == before && pair.disk_b.saves == writes);
    CHECK(pair.b->Room(id).journal.empty());
  };
  auto shadow = valid;
  shadow.graph.layers.emplace(prefab.id(), before.at(prefab.id()));
  reject(std::move(shadow));
  auto wrong = valid;
  ae::RamDomainStorage detached;
  detached.state = wrong.graph.layers;
  ae::Domain domain{detached};
  ae::DomainGraph read{&domain, ae::GraphSerializationScope::NetworkShared};
  auto copy = read.LoadRoot(event.id());
  CHECK(copy);
  copy->SetOriginId(ae::ObjId::GenerateUnique());
  CHECK(CaptureSharedGraph(*copy, wrong.graph));
  reject(std::move(wrong));
  pair.Service(kRetry);
  pair.Drain();
  pair.Equal(id, 1);
  CHECK(pair.b->Room(id).journal.front().event->origin_id() == prefab.id());
  CHECK(!pair.disk_b.storage.state.contains(prefab.id()));
}

void TestUnsupportedVersionDoesNotMutateOrAcknowledge() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const event = pair.h->Append(id, "|versioned", 100);
  pair.Service(0);
  auto const data = pair.Packet(SharedSyncKind::Event, "H", event);
  auto unsupported = pair.Decode(data);
  unsupported.major = 2;
  bool const dropped = pair.network.Drop(data.id);
  CHECK(dropped);
  std::vector<std::uint8_t> bytes;
  bool const serialized = SerializeSharedSyncMessage(unsupported, bytes);
  CHECK(serialized);
  auto const saves = pair.disk_b.saves;
  auto const sends = pair.sent.size();
  auto const rejections = pair.b->runtime->rejected_messages();
  // Bypass CountingLink's valid-message observation for this deliberate
  // unsupported frame. Its rejection must not produce a success ACK.
  bool const sent = pair.h->endpoint->Send("B", bytes);
  CHECK(sent);
  auto const packet = pair.network.PendingPackets().back();
  bool const delivered = pair.network.Deliver(packet.id);
  CHECK(delivered);
  CHECK(pair.disk_b.saves == saves);
  CHECK(pair.sent.size() == sends);
  CHECK(pair.b->runtime->rejected_messages() == rejections + 1);
  CHECK(pair.b->Room(id).journal.empty());
  CHECK(pair.b->Room(id).text == "room:");
  CHECK(pair.network.PendingPackets().empty());
  pair.Service(kRetry);
  pair.Drain();
  pair.Equal(id, 1);
}

void TestFragmentedDatagramLossAckLossAndBothSidesRestart() {
  Pair pair;
  auto fragmented = [&] {
    pair.h->transport->fragmented = true;
    pair.b->transport->fragmented = true;
  };
  fragmented();
  auto const id = pair.AddRoom();
  bool const queued = pair.h->runtime->QueueInitialState(id, "B");
  CHECK(queued);
  pair.Service(0);
  auto packets = pair.network.PendingPackets();
  CHECK(packets.size() > 2);
  // Drop one initial fragment and duplicate another. No partial graph or ACK.
  CHECK(pair.network.Drop(packets.front().id));
  CHECK(pair.network.Duplicate(packets.back().id) != 0);
  pair.Drain(true);
  CHECK(pair.b->app->rooms.empty());
  CHECK(!pair.h->Peer(id, "B").initial_complete);
  pair.Service(kRetry);
  pair.Drain(true);
  CHECK(pair.h->Peer(id, "B").initial_complete);
  pair.Equal(id, 0);
  auto const event = pair.h->Append(id, std::string(8192, 'x'), 100);
  pair.Service(2 * kRetry);
  // Deliver the entire Event, but discard every returning ACK fragment.
  for (auto const& packet : pair.network.PendingPackets()) {
    CHECK(packet.source == "H");
    CHECK(pair.network.Deliver(packet.id));
  }
  CHECK(pair.b->Room(id).text.size() == 8197);
  for (auto const& packet : pair.network.PendingPackets())
    CHECK(pair.network.Drop(packet.id));
  CHECK(pair.h->Peer(id, "B").FindPending(event) != nullptr);
  pair.RestartH();
  pair.RestartB();
  fragmented();
  pair.Service(3 * kRetry);
  pair.Drain(true);
  pair.Equal(id, 1);
  CHECK(pair.h->Peer(id, "B").FindPending(event) == nullptr);
  auto const reverse = pair.b->Append(id, "|after-restart", 200);
  CHECK(reverse.is_valid());
  pair.Service(4 * kRetry);
  pair.Drain(true);
  pair.Equal(id, 2);
  CHECK(pair.checked_acks > 0);
}

void TestSimultaneousBackpressureDoesNotStarveDurableAcks() {
  Pair pair;
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  pair.h->Append(id, "|H", 100);
  pair.b->Append(id, "|B", 200);
  // One admitted message per service turn models long fragmented writes in
  // both directions. Receiving data while the local write owns that slot must
  // not discard its ACK forever in favour of the next data retry.
  for (std::uint64_t turn = 0; turn < 5; ++turn) {
    pair.h->transport->send_budget = 1;
    pair.b->transport->send_budget = 1;
    pair.Service(turn * kRetry);
    pair.Drain(true);
  }
  pair.Equal(id, 2);
  CHECK(pair.h->Peer(id, "B").pending_packets.empty());
  CHECK(pair.b->Peer(id, "H").pending_packets.empty());
}

}  // namespace
void TestFailedAdmissionDoesNotSendUnpersistedSnapshot() {
  Pair pair;
  MemoryLink third{pair.network, "C"};
  auto const id = pair.AddRoom();
  pair.Bootstrap(id);
  auto const earlier = pair.h->Append(id, "frozen", 10);
  auto const* earlier_frame = pair.h->Room(id).local_state->FindLocalFrame(earlier);
  CHECK(earlier_frame);
  auto const frozen_bytes = earlier_frame->bytes;

  // An older LOCAL checkpoint can contain an authored Event ID without its
  // pre-Apply frame. Persist that shape and reopen it without regenerating it.
  auto old = AppendSyncTextEvent::ptr::Create(ae::CreateWith{*pair.h->domain});
  old->text = "unframed";
  old->room_reference = pair.h->runtime->FindNode(id);
  auto const old_id = old.id();
  CHECK(pair.h->Room(id).TryInsertJournalEvent(
      EventRecord{.event = old, .order = {.timestamp_us = 20}}));
  old.Reset();
  pair.h->Room(id).local_state->NoteLocalEvent(old_id);
  CHECK(pair.h->Persist());
  pair.RestartH();
  CHECK(pair.h->Room(id).local_state->FindLocalFrame(old_id) == nullptr);

  auto link = SharedLinkDescriptor::ptr::Create(ae::CreateWith{*pair.h->domain});
  link->endpoint_uid = "C";
  InitializeRuntimeNode(*link);
  auto join = AddSharedLinkEvent::ptr::Create(ae::CreateWith{*pair.h->domain});
  join->link = std::move(link);
  auto const saves = pair.disk_h.saves;
  CHECK(!pair.h->runtime->AdmitPeer(id, std::move(join), "C", 30));
  CHECK(pair.disk_h.saves == saves);

  auto const sent = pair.sent.size();
  pair.h->runtime->Service(pair.network.NowUs());
  CHECK(std::none_of(pair.sent.begin() + sent, pair.sent.end(), [](auto const& frame) {
    return frame.destination == "C";
  }));
  CHECK(pair.h->runtime->failed());

  pair.RestartH();
  CHECK(pair.h->Room(id).links.size() == 2);
  auto const* restored = pair.h->Room(id).local_state->FindLocalFrame(earlier);
  CHECK(restored && restored->bytes == frozen_bytes);
  CHECK(pair.h->Room(id).local_state->FindLocalFrame(old_id) == nullptr);
}

}  // namespace apptraverse::test

int main() {
  apptraverse::EnsureSharedNodeRegistration();
  apptraverse::test::TestTrustedRelaySurvivesRestartAndPreservesOrigin();
  apptraverse::test::TestEventOriginsUseOnlyReceiverSupply();
  apptraverse::test::TestFragmentedDatagramLossAckLossAndBothSidesRestart();
  apptraverse::test::TestSimultaneousBackpressureDoesNotStarveDurableAcks();
  apptraverse::test::TestLocalDeliveryMetadataHasBoundedHistory();
  apptraverse::test::TestInitialStateWinsSingleMessageBackpressure();
  apptraverse::test::TestInitialLossFrozenCoverageAndLateEvent();
  apptraverse::test::TestInitialRestartBeforeSendAndAfterApply();
  apptraverse::test::TestLiveEventLossDuplicateAndReorderedBothDirections();
  apptraverse::test::TestLostAckAndReceiverRestart();
  apptraverse::test::TestFastAckRecoversFromLastSavedCheckpoint();
  apptraverse::test::TestCheckpointIntervalBatchesReceiptsAndProgress();
  apptraverse::test::TestZeroCheckpointIntervalSavesBeforeEachReceipt();
  apptraverse::test::TestDisabledCheckpointNeverConfirmsUnsavedEvents();
  apptraverse::test::TestCheckpointIntervalAllowsLegacySenderWithoutResume();
  apptraverse::test::TestSharedSubmitAndAuthorizedRemoval();
  apptraverse::test::TestResumeReplaysAcknowledgedRetainedEventAfterRollback();
  apptraverse::test::TestFastAckReopensSessionAfterSenderRestart();
  apptraverse::test::TestRefusedSendDoesNotStartAckTimeout();
  apptraverse::test::TestNewEventUsesFreedSlotBeforeRetry();
  apptraverse::test::TestSynchronousPrefixAckStopsCurrentRetries();
  apptraverse::test::
      TestMaterializedNotificationsSurviveReorderAndIgnoreDuplicateAck();
  apptraverse::test::TestPendingBeforeSendAndBothSidesRestart();
  apptraverse::test::TestWrongAckOfflinePacingAndNodeIsolation();
  apptraverse::test::TestDuplicateInitialDoesNotReplaceLiveReplica();
  apptraverse::test::TestUnsupportedVersionDoesNotMutateOrAcknowledge();
  apptraverse::test::TestFailedAdmissionDoesNotSendUnpersistedSnapshot();
  std::cout << "shared_sync_test OK\n";
}
