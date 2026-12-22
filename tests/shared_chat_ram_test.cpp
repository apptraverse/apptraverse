#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <map>
#include <mutex>
#include <thread>
#include "apptraverse/chat_session.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/shared_node.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/single_file_user_storage.h"
#include "chat_memory_transport.h"
using namespace apptraverse;
using namespace std::chrono_literals;
using apptraverse::chat::test::Hub;
using apptraverse::chat::test::Presence;
using apptraverse::chat::test::Transport;
#define CHECK(x)                                            \
  do {                                                      \
    if (!(x)) {                                             \
      std::cerr << "FAIL " #x " line " << __LINE__ << '\n'; \
      std::abort();                                         \
    }                                                       \
  } while (false)
namespace {
template <class F>
void Until(F ready) {
  auto limit = std::chrono::steady_clock::now() + 5s;
  while (!ready()) {
    CHECK(std::chrono::steady_clock::now() < limit);
    std::this_thread::sleep_for(2ms);
  }
}

void RemoveFixtureEventOrigin(ae::RamDomainStorage::ObjClassData& layers,
                              ae::ObjId event_id) {
  ae::RamDomainStorage storage;
  storage.state = layers;
  ae::Domain domain{storage};
  ae::DomainGraph input{&domain, ae::GraphSerializationScope::NetworkShared};
  auto event = input.LoadRoot(event_id);
  CHECK(event && event->origin_id().is_valid());
  event->SetOriginId({});
  SharedGraphSnapshot written;
  CHECK(CaptureSharedGraph(*event, written));
  layers.at(event_id)->at(ae::Obj::kClassId) =
      written.layers.at(event_id)->at(ae::Obj::kClassId);
}

void RemoveFixtureFrameOrigin(SharedPendingPacket& packet) {
  SharedSyncMessage message;
  CHECK(DeserializeSharedSyncMessage(packet.bytes, message));
  CHECK(message.kind == SharedSyncKind::Event && message.event_id == packet.event_id);
  RemoveFixtureEventOrigin(message.graph.layers, message.event_id);
  CHECK(SerializeSharedSyncMessage(message, packet.bytes));
}

std::vector<char> ReadCheckpointBytes(std::filesystem::path const& checkpoint) {
  std::ifstream input{checkpoint / "user.bin", std::ios::binary};
  CHECK(input);
  return {std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
}

std::filesystem::path ChatCheckpoint(std::filesystem::path const& replica) {
  return replica / "local" / "chat-checkpoint";
}

ae::ObjId LiveDeliveryId(ae::RamDomainStorage saved) {
  ae::Domain domain{saved};
  ae::DomainGraph graph{&domain};
  ae::ObjId delivery;
  for (auto const& [id, layers] : saved.state) {
    if (!layers || !layers->contains(SharedNodeLocalState::kClassId)) continue;
    auto held = graph.LoadRoot(id);
    CHECK(held && held->GetClassId() == SharedNodeLocalState::kClassId);
    if (!held.as<SharedNodeLocalState>()->base.is_valid()) continue;
    CHECK(!delivery.is_valid());
    delivery = id;
  }
  return delivery;
}

void TestChatProfileOwnership(std::filesystem::path const& path) {
  Hub hub;
  auto factory = [&hub](std::string uid) {
    return [&hub, uid = std::move(uid)](auto const&) {
      return ConnectionAdapters{std::make_unique<Transport>(&hub, uid),
                                std::make_unique<Presence>(&hub)};
    };
  };
  std::string const host_uid = "a1111111-1111-4111-8111-111111111111";
  std::string const peer_uid = "b2222222-2222-4222-8222-222222222222";
  auto const host_store = path / "host-replica";
  auto const peer_store = path / "peer-replica";
  chat::ChatSession host{path / "host", "Host", {}, {}, {}, factory(host_uid)};
  chat::ChatSession peer{path / "peer", "Peer", {}, {}, {}, factory(peer_uid)};
  host.SetReplicaStore(host_store);
  peer.SetReplicaStore(peer_store);
  host.Start();
  peer.Start();
  Until([&] { return host.View().ready && peer.View().ready; });
  host.CreateRoom();
  Until([&] { return host.View().in_room; });
  peer.JoinRoom(host_uid);
  Until([&] { return peer.View().in_room; });
  peer.Stop();
  host.Send("portable room message");
  Until([&] { return host.View().messages.size() == 1; });
  auto const message_id = host.View().message_records.front().id;
  host.Stop();

  ae::RamDomainStorage source;
  ae::RamDomainStorage destination;
  CHECK(LoadUserStorageFile(source, ChatCheckpoint(host_store)));
  CHECK(LoadUserStorageFile(destination, ChatCheckpoint(peer_store)));
  auto const host_delivery = LiveDeliveryId(source);
  auto const peer_delivery = LiveDeliveryId(destination);
  CHECK(host_delivery.is_valid() && peer_delivery.is_valid() && host_delivery != peer_delivery);
  auto const host_scope = source.ReadObjectScope(host_delivery);
  auto const peer_scope = destination.ReadObjectScope(peer_delivery);
  CHECK(host_scope && peer_scope && host_scope->root_id == peer_scope->root_id);
  auto const local_root = host_scope->root_id;

  ae::ObjId event_id;
  {
    ae::Domain domain{source};
    ae::DomainGraph graph{&domain};
    auto held = graph.LoadRoot(host_delivery);
    CHECK(held && held->GetClassId() == SharedNodeLocalState::kClassId);
    auto const& frames = held.as<SharedNodeLocalState>()->local_frames;
    CHECK(!frames.empty());
    event_id = frames.back().event_id;
  }
  auto reject_checkpoint = [&](char const* name, ae::RamDomainStorage const& invalid) {
    auto const invalid_store = path / name / "replica";
    auto const invalid_checkpoint = ChatCheckpoint(invalid_store);
    CHECK(SaveUserStorageFile(invalid, invalid_checkpoint));
    auto const invalid_bytes = ReadCheckpointBytes(invalid_checkpoint);
    chat::ChatSession rejected{path / name / "sdk", "Host", {}, {}, {}, factory(host_uid)};
    rejected.SetReplicaStore(invalid_store);
    rejected.Start();
    Until([&] { return rejected.View().status_code == chat::ChatStatus::InitializationFailed; });
    rejected.Stop();
    CHECK(ReadCheckpointBytes(invalid_checkpoint) == invalid_bytes);
  };
  auto invalid = source;
  RemoveFixtureEventOrigin(invalid.state, event_id);
  reject_checkpoint("missing-origin", invalid);
  invalid = source;
  invalid.object_scopes.at(event_id).root_id = local_root;
  reject_checkpoint("wrong-owner", invalid);

  std::erase_if(destination.state, [&](auto const& entry) {
    return destination.ReadObjectScope(entry.first)->root_id != local_root;
  });
  std::erase_if(destination.object_scopes, [&](auto const& entry) {
    return entry.second.root_id != local_root;
  });
  ae::RamDomainStorage portable;
  for (auto const& [id, layers] : source.state) {
    auto const scope = source.ReadObjectScope(id);
    CHECK(scope && layers);
    if (scope->root_id == local_root) continue;
    CHECK(!layers->contains(SharedNodeLocalState::kClassId));
    CHECK(!layers->contains(SharedPeerState::kClassId));
    portable.state.emplace(id, layers);
    portable.object_scopes.emplace(id, *scope);
  }
  CHECK(portable.state.contains(event_id));
  CHECK(SaveUserStorageFile(portable, path / "portable"));
  CHECK(LoadUserStorageFile(portable, path / "portable"));
  destination.state.merge(portable.state);
  destination.object_scopes.merge(portable.object_scopes);
  CHECK(portable.state.empty() && portable.object_scopes.empty());
  CHECK(SaveUserStorageFile(destination, ChatCheckpoint(peer_store)));
  peer.Start();
  Until([&] { return peer.View().ready && peer.View().messages.size() == 1; });
  CHECK(peer.View().in_room && peer.View().local_uid == peer_uid);
  CHECK(peer.View().messages.front() == "Host: portable room message");
  CHECK(peer.View().message_records.front().id == message_id);
  peer.Stop();
  CHECK(LoadUserStorageFile(destination, ChatCheckpoint(peer_store)));
  CHECK(LiveDeliveryId(destination) == peer_delivery);
  CHECK(!destination.state.contains(host_delivery));
  CHECK(!std::filesystem::exists(host_store / "user.bin"));

  auto const legacy = path / "legacy";
  source.object_scopes.clear();
  CHECK(SaveUserStorageFile(source, legacy));
  auto const legacy_bytes = ReadCheckpointBytes(legacy);
  chat::ChatSession unsupported{path / "legacy-sdk", "Host", {}, {}, {},
      [](auto const&) -> ConnectionAdapters {
        CHECK(false && "An unsupported profile must not start the adapter");
        return {};
      }};
  unsupported.SetReplicaStore(legacy);
  unsupported.Start();
  Until([&] { return unsupported.View().status_code == chat::ChatStatus::OpenProfileFailed; });
  unsupported.Stop();
  CHECK(ReadCheckpointBytes(legacy) == legacy_bytes);
  CHECK(!std::filesystem::exists(ChatCheckpoint(legacy)));
  std::cout << "PASS ChatSession portable USER, destination LOCAL and native checkpoint rejection\n";
}

void TestHostedRoomReplicas(std::filesystem::path const& path) {
  Hub hub;
  std::string const primary_uid = "a1111111-1111-4111-8111-111111111111";
  std::string const replica_uid = "b2222222-2222-4222-8222-222222222222";
  std::string const alice_uid = "c3333333-3333-4333-8333-333333333333";
  std::string const bob_uid = "d4444444-4444-4444-8444-444444444444";
  std::string const message = "message before either replica stops";
  std::string const reply = "reply to the second silent node";

  using chat::test::Adapters;
  auto create = [&](std::string const& name, std::string const& uid) {
    auto session = std::make_unique<chat::ChatSession>(
        path / name, name, chat::ChatSession::Changed{}, chat::ChatSession::PrepareProfile{},
        chat::ChatSession::FlushProfile{}, Adapters(hub, uid));
    session->SetReplicaStore(path / name / "replica");
    CHECK(session->SetCheckpointInterval(0us));
    return session;
  };
  auto primary = create("Primary", primary_uid);
  primary->SetManagedRoomReplica(replica_uid);
  auto replica = create("Replica", replica_uid);
  auto alice = create("Alice", alice_uid);
  auto bob = create("Bob", bob_uid);
  auto start = [&](chat::ChatSession& session) {
    session.Start();
    Until([&] { return session.View().ready; });
  };
  start(*primary);
  primary->CreateRoom();
  Until([&] { return primary->View().in_room; });
  start(*alice);
  alice->JoinRoom(primary_uid);
  Until([&] { return alice->View().in_room; });
  auto const initial = alice->View();
  CHECK(std::any_of(initial.participants.begin(), initial.participants.end(),
                    [&](auto const& person) { return person.uid == replica_uid; }));
  for (auto* session : {replica.get(), bob.get()}) {
    start(*session);
    session->JoinRoom(primary_uid);
    Until([&] { return session->View().in_room; });
  }
  for (auto* session : {primary.get(), replica.get(), alice.get(), bob.get()})
    Until([&] { return session->View().participants.size() == 4; });

  auto count = [](chat::ChatSession& session, std::string const& uid,
                  std::string const& body) {
    auto const view = session.View();
    return std::count_if(view.message_records.begin(), view.message_records.end(),
        [&](auto const& row) { return row.author_uid == uid && row.text == body; });
  };
  bob->Stop();
  alice->Send(message);
  Until([&] {
    return count(*primary, alice_uid, message) == 1 &&
           count(*replica, alice_uid, message) == 1;
  });
  alice->Stop();
  start(*bob);
  Until([&] { return count(*bob, alice_uid, message) == 1; });
  primary->Stop();

  bob->Send(reply);
  Until([&] { return count(*replica, bob_uid, reply) == 1; });
  bob->Stop();
  replica->Stop();

  start(*alice);
  CHECK(count(*alice, alice_uid, message) == 1 && count(*alice, bob_uid, reply) == 0);
  start(*replica);
  Until([&] { return count(*alice, bob_uid, reply) == 1; });
  CHECK(count(*replica, bob_uid, reply) == 1);
  start(*primary);
  Until([&] { return count(*primary, bob_uid, reply) == 1; });
  CHECK(count(*alice, bob_uid, reply) == 1);
  std::cout << "PASS two active silent nodes replicate, restore and relay once\n";
}

void TestSharedTextProfileOwnership(std::filesystem::path const& path) {
  Hub hub;
  auto make_transport = [&hub](std::string uid) {
    return [&hub, uid = std::move(uid)](auto const&) {
      return ConnectionAdapters{std::make_unique<Transport>(&hub, uid),
                                std::make_unique<Presence>(&hub)};
    };
  };
  std::string const owner_uid = "a1111111-1111-4111-8111-111111111111";
  std::string const reader_uid = "b2222222-2222-4222-8222-222222222222";
  auto const owner_path = path / "owner";
  auto const reader_path = path / "reader";
  chat::ChatSession owner{owner_path / "sdk", "Owner", {}, {}, {}, make_transport(owner_uid)};
  chat::ChatSession reader{reader_path / "sdk", "Reader", {}, {}, {}, make_transport(reader_uid)};
  for (auto* session : {&owner, &reader}) session->EnableSharedText();
  owner.SetReplicaStore(owner_path / "replica");
  reader.SetReplicaStore(reader_path / "replica");
  owner.Start();
  reader.Start();
  Until([&] { return owner.View().ready && reader.View().ready; });
  owner.CreateRoom();
  Until([&] { return owner.View().in_room; });
  reader.JoinRoom(owner_uid);
  Until([&] { return reader.View().in_room; });
  reader.Stop();

  std::promise<bool> appended;
  auto done = appended.get_future();
  owner.AppendText("portable text", [&](bool ok) { appended.set_value(ok); });
  CHECK(done.wait_for(5s) == std::future_status::ready && done.get());
  owner.Stop();

  auto checkpoint = [](auto const& profile) {
    return profile / "replica" / "local" / "checkpoint";
  };
  ae::RamDomainStorage source;
  ae::RamDomainStorage destination;
  CHECK(LoadUserStorageFile(source, checkpoint(owner_path)));
  CHECK(LoadUserStorageFile(destination, checkpoint(reader_path)));
  auto const from_delivery = LiveDeliveryId(source);
  auto const to_delivery = LiveDeliveryId(destination);
  CHECK(from_delivery.is_valid() && to_delivery.is_valid() && from_delivery != to_delivery);
  auto const local_root = destination.ReadObjectScope(to_delivery)->root_id;
  CHECK(source.ReadObjectScope(from_delivery)->root_id == local_root);

  auto rejects_originless_checkpoint = [&](char const* name, ae::RamDomainStorage const& saved) {
    auto const isolated = path / name;
    auto const store = checkpoint(isolated);
    CHECK(SaveUserStorageFile(saved, store));
    auto const before = ReadCheckpointBytes(store);
    CHECK(!before.empty());
    chat::ChatSession rejected{isolated / "sdk", "Owner", {}, {}, {}, make_transport(owner_uid)};
    rejected.EnableSharedText();
    rejected.SetReplicaStore(isolated / "replica");
    rejected.Start();
    Until([&] { return rejected.View().status_code == chat::ChatStatus::InitializationFailed; });
    rejected.Stop();
    CHECK(ReadCheckpointBytes(store) == before);
  };

  // Exercise actual S0 native checkpoints, changing only one occurrence's
  // origin at a time to match the old direct-construction representation.
  auto missing_frozen_origin = source;
  ae::ObjId appended_event;
  {
    ae::Domain domain{missing_frozen_origin};
    ae::DomainGraph graph{&domain};
    auto held = graph.LoadRoot(from_delivery);
    CHECK(held && held->GetClassId() == SharedNodeLocalState::kClassId);
    auto& local = *held.as<SharedNodeLocalState>();
    CHECK(!local.local_frames.empty());
    auto& frame = local.local_frames.back();
    appended_event = frame.event_id;
    RemoveFixtureFrameOrigin(frame);
    ae::RamDomainStorage written;
    SavePersistedObjectGraphToRam(local, written);
    missing_frozen_origin.state.at(from_delivery) = written.state.at(from_delivery);
  }
  rejects_originless_checkpoint("old-frozen-frame", missing_frozen_origin);

  auto missing_room_origin = source;
  RemoveFixtureEventOrigin(missing_room_origin.state, appended_event);
  rejects_originless_checkpoint("old-room-journal", missing_room_origin);

  auto missing_pending_origin = source;
  {
    ae::Domain domain{missing_pending_origin};
    ae::DomainGraph graph{&domain};
    auto held = graph.LoadRoot(from_delivery);
    CHECK(held && held->GetClassId() == SharedNodeLocalState::kClassId);
    auto& local = *held.as<SharedNodeLocalState>();
    CHECK(local.peers.size() == 1);
    auto& peer = *local.peers.front();
    auto pending = std::find_if(peer.pending_packets.begin(), peer.pending_packets.end(),
        [&](auto const& packet) { return packet.event_id == appended_event && !packet.initial; });
    CHECK(pending != peer.pending_packets.end());
    RemoveFixtureFrameOrigin(*pending);
    ae::RamDomainStorage written;
    SavePersistedObjectGraphToRam(peer, written);
    missing_pending_origin.state.at(peer.obj_id) = written.state.at(peer.obj_id);
  }
  rejects_originless_checkpoint("old-pending-packet", missing_pending_origin);

  std::erase_if(destination.state, [&](auto const& entry) {
    return destination.ReadObjectScope(entry.first)->root_id != local_root;
  });
  std::erase_if(destination.object_scopes, [&](auto const& entry) {
    return entry.second.root_id != local_root;
  });
  ae::RamDomainStorage exported;
  for (auto const& [id, layers] : source.state) {
    auto const scope = source.ReadObjectScope(id);
    CHECK(scope);
    if (scope->root_id == local_root) continue;
    exported.state.emplace(id, layers);
    exported.object_scopes.emplace(id, *scope);
  }
  CHECK(!exported.state.empty() && !LiveDeliveryId(exported).is_valid());
  CHECK(SaveUserStorageFile(exported, path / "portable"));
  CHECK(LoadUserStorageFile(exported, path / "portable"));
  std::size_t const copied = exported.state.size();
  destination.state.merge(exported.state);
  destination.object_scopes.merge(exported.object_scopes);
  CHECK(copied != 0 && exported.state.empty());
  CHECK(SaveUserStorageFile(destination, checkpoint(reader_path)));

  reader.Start();
  Until([&] { return reader.View().ready && reader.View().in_room; });
  CHECK(reader.View().local_uid == reader_uid);
  CHECK(reader.View().document_text == "portable text\n");
  reader.Stop();
  CHECK(LoadUserStorageFile(destination, checkpoint(reader_path)));
  CHECK(LiveDeliveryId(destination) == to_delivery);
  CHECK(!destination.state.contains(from_delivery));

  auto const old = path / "old-replica";
  std::filesystem::create_directories(old);
  std::ofstream{old / "user.bin"} << "older experimental profile";
  chat::ChatSession unsupported{path / "old-sdk", "Earlier", {}, {}, {},
      [](auto const&) -> ConnectionAdapters {
        CHECK(false && "An unsupported profile must not start the adapter");
        return {};
      }};
  unsupported.EnableSharedText();
  unsupported.SetReplicaStore(old);
  unsupported.Start();
  Until([&] { return unsupported.View().status_code == chat::ChatStatus::OpenProfileFailed; });
  unsupported.Stop();
  std::ifstream old_file{old / "user.bin"};
  std::string preserved;
  std::getline(old_file, preserved);
  CHECK(preserved == "older experimental profile");
  CHECK(!std::filesystem::exists(old / "local"));
  std::cout << "PASS SharedText S0 USER transplant, destination LOCAL and old profile rejection\n";
}
}  // namespace
int main() {
  auto path =
      std::filesystem::temp_directory_path() /
      ("apptraverse-chat-ram-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(path);
  // An old experimental business file is neither read nor rewritten.
  {
    std::ofstream file{path / "user.bin"};
    file << "old-business-sentinel";
  }
  std::atomic<unsigned> sdk_flushes{};
  chat::ChatSession session{path,
                            "RAM tester",
                            {},
                            {},
                            [&] {
                              ++sdk_flushes;
                              return true;
                            },
                            [](auto const&) {
                              return ConnectionAdapters{
                                  std::make_unique<Transport>(),
                                  std::make_unique<Presence>()};
                            }};
  session.Start();
  Until([&] { return session.View().ready; });
  CHECK(!session.View().in_room);
  session.CreateRoom();
  Until([&] { return session.View().in_room; });
  std::promise<bool> sent;
  auto accepted = sent.get_future();
  session.Send("private RAM message", [&](bool ok) { sent.set_value(ok); });
  CHECK(accepted.wait_for(5s) == std::future_status::ready && accepted.get());
  Until([&] { return session.View().messages.size() == 1; });
  std::promise<bool> checkpoint;
  auto completed = checkpoint.get_future();
  session.Checkpoint([&](bool ok) { checkpoint.set_value(ok); });
  CHECK(completed.wait_for(5s) == std::future_status::ready && completed.get());
  CHECK(sdk_flushes == 1);
  session.Stop();
  session.Start();
  Until([&] { return session.View().ready && !session.View().in_room; });
  CHECK(session.View().messages.empty() &&
        session.View().message_records.empty() &&
        session.View().pending_packets == 0);
  session.Stop();
  CHECK(sdk_flushes == 2);
  std::ifstream file{path / "user.bin"};
  std::string sentinel;
  std::getline(file, sentinel);
  CHECK(sentinel == "old-business-sentinel");
  file.close();
  for (auto const& entry : std::filesystem::directory_iterator(path))
    CHECK(entry.path().filename() == "user.bin");
  std::filesystem::remove_all(path);
  {
    Hub hub;
    std::string host_id = "a1111111-1111-4111-8111-111111111111",
                peer_id = "b2222222-2222-4222-8222-222222222222";
    auto factory = [&](std::string id) {
      return [&, id](auto const&) {
        return ConnectionAdapters{std::make_unique<Transport>(&hub, id),
                                  std::make_unique<Presence>()};
      };
    };
    chat::ChatSession host{path / "host", "Host", {}, {}, {}, factory(host_id)};
    chat::ChatSession peer{path / "peer", "Peer", {}, {}, {}, factory(peer_id)};
    host.Start();
    peer.Start();
    Until([&] { return host.View().ready && peer.View().ready; });
    host.CreateRoom();
    Until([&] { return host.View().in_room; });
    peer.JoinRoom(host_id);
    Until([&] {
      return peer.View().in_room && host.View().participants.size() == 2;
    });
    std::promise<bool> local_publication;
    auto local_visible = local_publication.get_future();
    peer.Send("before restart", [&](bool accepted) {
      auto const local = peer.View();
      local_publication.set_value(accepted && local.messages.size() == 1 &&
          local.messages.back() == "Peer: before restart" &&
          local.message_records.size() == 1 && !local.message_records.back().delivered);
    });
    CHECK(local_visible.wait_for(5s) == std::future_status::ready && local_visible.get());
    Until([&] {
      return host.View().messages.size() == 1 &&
             peer.View().messages.size() == 1;
    });
    auto first = peer.View().message_records.front().id;
    peer.Stop();
    // An outstanding write can occupy the SDK slot until Service finishes
    // dispatching inbound traffic for the returning participant.
    hub.busy_during_receive = true;
    peer.Start();
    Until([&] { return peer.View().ready && !peer.View().in_room; });
    CHECK(peer.View().messages.empty());
    peer.JoinRoom(host_id);
    Until([&] {
      return peer.View().in_room && peer.View().messages.size() == 1;
    });
    CHECK(peer.View().participants.size() == 2 &&
          host.View().participants.size() == 2);
    peer.Send("after restart");
    Until([&] {
      return host.View().messages.size() == 2 &&
             peer.View().messages.size() == 2;
    });
    CHECK(peer.View().message_records.back().id != first);
    host.Send("after rejoin host reply");
    Until([&] { return peer.View().messages.size() == 3; });
    CHECK(peer.View().messages.back() == "Host: after rejoin host reply");
    peer.Stop();

    // The opt-in replica store retains the plain chat application's journal.
    // Reopen it to replay the expected-room and attachment events from disk.
    auto const replay_profile = path / "peer-replay";
    peer.SetReplicaStore(replay_profile);
    peer.Start();
    Until([&] { return peer.View().ready && !peer.View().in_room; });
    peer.JoinRoom(host_id);
    Until([&] { return peer.View().in_room && peer.View().messages.size() == 3; });
    peer.Stop();
    CHECK(std::filesystem::exists(ChatCheckpoint(replay_profile) / "user.bin"));
    peer.Start();
    Until([&] {
      return peer.View().ready && peer.View().in_room && peer.View().messages.size() == 3;
    });
    CHECK(peer.View().message_records.front().id == first);
    peer.Stop();
    host.Stop();
    CHECK(!std::filesystem::exists(path / "host/user.bin") &&
          !std::filesystem::exists(path / "peer/user.bin"));
  }
  {
    Hub hub;
    std::string const host_uid = "a1111111-1111-4111-8111-111111111111";
    std::string const first_uid = "b2222222-2222-4222-8222-222222222222";
    std::string const second_uid = "c3333333-3333-4333-8333-333333333333";
    auto factory = [&](std::string uid) {
      return [&, uid](auto const&) {
        return ConnectionAdapters{std::make_unique<Transport>(&hub, uid),
                                  std::make_unique<Presence>(&hub)};
      };
    };
    chat::ChatSession host{path / "host", "Editor", {}, {}, {}, factory(host_uid)};
    chat::ChatSession first{path / "first", "First", {}, {}, {}, factory(first_uid)};
    chat::ChatSession second{path / "second", "Second", {}, {}, {}, factory(second_uid)};
    for (auto* session : {&host, &first, &second}) {
      session->EnableSharedText();
      session->SetReplicaStore(path / (session == &host ? "host.bin" :
                                      session == &first ? "first.bin" : "second.bin"));
      session->Start();
      Until([&] { return session->View().ready; });
    }
    auto commit = [](auto submit) {
      std::promise<bool> result;
      auto future = result.get_future();
      submit([&](bool ok) { result.set_value(ok); });
      CHECK(future.wait_for(5s) == std::future_status::ready && future.get());
    };
    host.CreateRoom();
    Until([&] { return host.View().in_room; });
    first.JoinRoom(host_uid);
    Until([&] {
      return first.View().in_room &&
             std::ranges::any_of(host.View().participants, [&](auto const& peer) {
               return peer.uid == first_uid && peer.initial_state_confirmed;
             });
    });
    commit([&](auto done) { host.AppendText("  first  ", std::move(done)); });
    Until([&] { return first.View().document_text == "  first  \n"; });
    auto const receipt = first.View().message_records.back();
    CHECK(receipt.sent_at_utc_us > 0 && receipt.received_at_utc_us &&
          *receipt.received_at_utc_us >= static_cast<std::int64_t>(receipt.sent_at_utc_us));

    second.JoinRoom(host_uid);
    Until([&] {
      return second.View().document_text == "  first  \n" &&
             first.View().participants.size() == 3;
    });
    CHECK(!second.View().message_records.back().received_at_utc_us);
    commit([&](auto done) { host.AppendText("", std::move(done)); });
    Until([&] {
      return first.View().document_text == "  first  \n\n" &&
             second.View().document_text == "  first  \n\n";
    });
    auto first_presence = [&] {
      for (auto const& peer : host.View().participants) {
        if (peer.uid == first_uid && peer.name == "First") return peer.presence;
      }
      return chat::Presence::Unknown;
    };
    Until([&] { return first_presence() == chat::Presence::Online; });
    first.Stop();
    Until([&] { return first_presence() == chat::Presence::Offline; });
    CHECK(host.View().participants.size() == 3);
    commit([&](auto done) { host.AppendText("queued during outage", std::move(done)); });
    Until([&] {
      return host.View().pending_packets > 0 &&
             second.View().document_text == "  first  \n\nqueued during outage\n";
    });
    commit([&](auto done) { host.RemoveParticipant(first_uid, std::move(done)); });
    Until([&] {
      return host.View().participants.size() == 2 && second.View().participants.size() == 2;
    });
    first.Start();
    Until([&] { return first.View().ready && first.View().in_room; });
    commit([&](auto done) { host.AppendText("second only", std::move(done)); });
    Until([&] {
      return host.View().pending_packets == 0 &&
             second.View().document_text == "  first  \n\nqueued during outage\nsecond only\n";
    });
    CHECK(first.View().document_text == "  first  \n\n");

    commit([&](auto done) { second.LeaveRoom(std::move(done)); });
    Until([&] { return !second.View().in_room && host.View().participants.size() == 1; });
    first.Stop();
    second.Stop();
    second.Start();
    Until([&] { return second.View().ready && !second.View().in_room; });
    second.JoinRoom(host_uid);
    Until([&] {
      return second.View().document_text == "  first  \n\nqueued during outage\nsecond only\n" &&
             host.View().participants.size() == 2;
    });
    commit([&](auto done) { second.LeaveRoom(std::move(done)); });
    Until([&] { return !second.View().in_room && host.View().participants.size() == 1; });
    second.Stop();
    host.Stop();
    host.Start();
    Until([&] { return host.View().ready && host.View().in_room; });
    CHECK(host.View().document_text == "  first  \n\nqueued during outage\nsecond only\n");
    CHECK(host.View().participants.size() == 1);
    host.Stop();
    std::cout << "PASS shared text append, timestamp, snapshot, removal, leave and restart\n";
  }
  TestChatProfileOwnership(path / "shared-chat-s0");
  TestHostedRoomReplicas(path / "hosted-chat");
  TestSharedTextProfileOwnership(path / "shared-text-s0");
  std::filesystem::remove_all(path);
  std::cout << "PASS chat RAM commit/checkpoint, same-identity "
               "restart/rejoin/send and ignored business disk file\n";
}
