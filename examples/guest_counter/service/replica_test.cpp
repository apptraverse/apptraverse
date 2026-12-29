#include "replica.h"
#include "apptraverse/managed_ipc.h"

#include <cstdio>

using namespace guest_counter;
namespace ipc = apptraverse::managed;

namespace {
constexpr char host[] = "00000000-0000-4000-8000-000000000001";
constexpr char peer[] = "00000000-0000-4000-8000-000000000002";

void Require(bool ok, char const* name) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", name);
    std::exit(1);
  }
}

struct Client {
  std::shared_ptr<ipc::IpcChannel> channel = std::make_shared<ipc::IpcChannel>();
  std::unique_ptr<IConnectionTransport> link;
  ae::RamDomainStorage state, backing;
  EmbeddedDistilledGraph const& supply = embedded_distilled::guest_counter::kEmbeddedGraph;
  OverlayDomainStorage storage{state, backing, EmbeddedSupplyConstantIdSet(supply)};
  ae::Domain domain{storage};
  SharedSyncRuntime sync;
  Counter::ptr counter;

  explicit Client(ae::ObjId id, std::string endpoint = peer)
      : link(ipc::MakeIpcAdapters(endpoint, channel).transport),
        sync(domain, storage, *link, endpoint, [] { return true; }) {
    InstallEmbeddedDistilledBacking(backing, supply);
    ConfigureRoom(sync, host);
    Require(sync.BindEventPrefab(Prefab<Change>(kChangePrefab), backing) &&
            sync.BindEventPrefab(Prefab<AddSharedLinkEvent>(kJoinPrefab), backing) &&
            sync.BindEventPrefab(Prefab<RemoveSharedLinkEvent>(kLeavePrefab), backing), "prefabs");
    sync.ExpectInitialState(id, host, Counter::kClassId,
                            [this](SharedNode::ptr node) { counter = Counter::ptr{node}; });
  }

  template<class T> ae::ObjPtr<T> Prefab(ae::ObjId::Type id) {
    return ae::ObjPtr<T>::Declare(ae::CreateWith{domain}.with_id(id));
  }

  void Increment() {
    auto event = CloneEventPrefab(Prefab<Change>(kChangePrefab));
    event->operation = Operation::increment;
    Require(counter->Submit(event), "local commit");
  }
};

struct Host {
  std::shared_ptr<ipc::IpcChannel> channel = std::make_shared<ipc::IpcChannel>();
  Room room;
  explicit Host(Bytes& state) : room(ipc::MakeIpcAdapters(host, channel).transport, state) {
    room.Tick({1, 1});
  }
  ae::ObjId Id() {
    auto address = room.Address();
    return ae::ObjId{static_cast<ae::ObjId::Type>(std::stoull(address.substr(37)))};
  }
};

void Forward(std::string const& source, std::shared_ptr<ipc::IpcChannel> const& from,
             std::shared_ptr<ipc::IpcChannel> const& to, IConnectionTransport& link,
             bool duplicate = false) {
  for (auto const& packet : from->TakeOutput()) {
    for (int count = duplicate ? 2 : 1; count; --count) {
      bool delivered = false;
      Require(to->Submit(ipc::Packet{source, packet.bytes}, [&](bool ok) { delivered = ok; }),
              "submit");
      link.Service({1, 1});
      Require(delivered, "deliver");
    }
  }
}

void Sync(Host& server, Client& client, std::uint64_t start) {
  for (auto now = start; now < start + 10000000; now += 1000000) {
    server.room.Tick({now, static_cast<std::int64_t>(now)});
    Forward(host, server.channel, client.channel, *client.link);
    client.sync.Service(now);
    Forward(peer, client.channel, server.channel, server.room.Transport(), true);
  }
}

void GrowingRoom() {
  Bytes state;
  Host server{state};
  std::map<std::string, std::unique_ptr<Client>> clients;
  std::uint64_t now = 1000000;
  bool hold_join = false;
  auto const first = "00000000-0000-4000-8000-000000000010";
  auto step = [&] {
    server.room.Tick({now, static_cast<std::int64_t>(now)});
    for (auto& packet : server.channel->TakeOutput()) {
      if (hold_join && packet.uid == first) {
        SharedSyncMessage message;
        Require(DeserializeSharedSyncMessage(packet.bytes, message), "decode host frame");
        if (message.kind == SharedSyncKind::Event && message.admission.is_valid()) continue;
      }
      auto& client = *clients.at(packet.uid);
      Require(client.channel->Submit(ipc::Packet{host, std::move(packet.bytes)}, [](bool) {}), "host frame");
      client.link->Service({now, static_cast<std::int64_t>(now)});
    }
    for (auto& [uid, client] : clients) {
      client->sync.Service(now);
      for (auto& packet : client->channel->TakeOutput()) {
        auto receiver = packet.uid == host ? server.channel : clients.at(packet.uid)->channel;
        Require(receiver->Submit(ipc::Packet{uid, std::move(packet.bytes)}, [](bool) {}), "client frame");
        auto& link = packet.uid == host ? server.room.Transport() : *clients.at(packet.uid)->link;
        link.Service({now, static_cast<std::int64_t>(now)});
      }
    }
    now += 1000000;
  };
  int value = 0;
  for (auto uid : {"00000000-0000-4000-8000-000000000010",
                   "00000000-0000-4000-8000-000000000011",
                   "00000000-0000-4000-8000-000000000012",
                   "00000000-0000-4000-8000-000000000013"}) {
    auto& added = clients[uid] = std::make_unique<Client>(server.Id(), uid);
    hold_join = clients.size() == 4;
    Require(server.room.Admit(uid), "add to existing room");
    for (int tick = 0; tick < 10; ++tick) step();
    if (hold_join) {
      // A receives D's event before it has a link for D. The receiver must
      // reject it, then accept it exactly once after the authority catches up.
      added->Increment();
      for (int tick = 0; tick < 4; ++tick) step();
      auto& lagging = *clients.at(first);
      Require(lagging.counter->links.size() == 4 && lagging.counter->value == value,
              "missing admission prevents early delivery");
      Require(lagging.sync.RequestResume(server.Id(), host), "resume after lost admission");
      hold_join = false;
      for (int tick = 0; tick < 10; ++tick) step();
      ++value;
    }
    for (auto& [id, client] : clients) {
      Require(client->counter.is_loaded() && client->counter->value == value, "initial value");
      Require(client->counter->links.size() == clients.size() + 1, "all links");
      for (auto const& link : client->counter->links)
        Require(link->endpoint_uid == host || clients.contains(link->endpoint_uid), "member UID");
    }
    if (clients.size() < 4) {
      added->Increment();
      ++value;
    }
    for (int tick = 0; tick < 10; ++tick) step();
    for (auto& [id, client] : clients)
      Require(client->counter->value == value, "increment from latest member");
  }
  std::puts("PASS four clients joined sequentially, all links and increments");
}

void OfflinePairs() {
  Bytes state;
  Host server{state};
  Client a{server.Id(), "00000000-0000-4000-8000-000000000010"};
  Client b{server.Id(), "00000000-0000-4000-8000-000000000011"};
  Client c{server.Id(), "00000000-0000-4000-8000-000000000012"};
  std::map<std::string, Client*> clients;
  for (auto* client : {&a, &b, &c}) {
    auto uid = client->link->EndpointId();
    clients[uid] = client;
    Require(server.room.Admit(uid), "admit member");
    for (auto& packet : server.channel->TakeOutput()) {
      auto& destination = *clients.at(packet.uid);
      Require(destination.channel->Submit(ipc::Packet{host, std::move(packet.bytes)}, [](bool) {}),
              "deliver initial");
      destination.link->Service({1, 1});
    }
  }
  auto route = [&](Client& source, Client& target) {
    for (auto& packet : source.channel->TakeOutput()) {
      if (packet.uid != target.link->EndpointId()) continue;
      Require(target.channel->Submit(ipc::Packet{source.link->EndpointId(), std::move(packet.bytes)},
                                    [](bool) {}), "peer delivery");
      target.link->Service({1, 1});
    }
  };
  auto step = [&](std::uint64_t time, Client& first, Client& second) {
    first.sync.Service(time);
    second.sync.Service(time);
    route(first, second);
    route(second, first);
  };
  for (auto now = 1000000; now < 20000000; now += 1000000) {
    server.room.Tick({static_cast<std::uint64_t>(now), now});
    for (auto& packet : server.channel->TakeOutput()) {
      auto& destination = *clients.at(packet.uid);
      Require(destination.channel->Submit(ipc::Packet{host, std::move(packet.bytes)}, [](bool) {}),
              "server packet");
      destination.link->Service({1, 1});
    }
    for (auto* client : {&a, &b, &c}) {
      client->sync.Service(now);
      Forward(client->link->EndpointId(), client->channel, server.channel, server.room.Transport());
    }
  }
  for (auto* client : {&a, &b, &c})
    Require(client->counter.is_loaded() && client->counter->links.size() == 4, "room membership");
  a.Increment();
  for (auto now = 20000000; now < 30000000; now += 1000000) step(now, a, b);
  Require(a.counter->value == 1 && b.counter->value == 1 && c.counter->value == 0, "first pair");
  b.Increment();
  for (auto now = 30000000; now < 40000000; now += 1000000) step(now, b, c);
  Require(a.counter->value == 1 && b.counter->value == 2 && c.counter->value == 2, "second pair");
  for (auto now = 40000000; now < 50000000; now += 1000000) step(now, a, c);
  Require(a.counter->value == 2 && b.counter->value == 2 && c.counter->value == 2, "convergence");
  std::puts("PASS three devices, pairwise synchronization without Hosting");
}
}  // namespace

int main() {
  RegisterModel();
  (void)&g_apptraverse_registrar_RoomRoot;
  Bytes checkpoint;
  auto server = std::make_unique<Host>(checkpoint);
  auto id = server->Id();
  Client client{id};
  Require(server->room.Admit(peer), "admit");
  Sync(*server, client, 1000000);
  Require(client.counter.is_loaded() && client.counter->value == 0, "initial graph");
  client.Increment();
  client.Increment();
  Require(client.counter->value == 2, "offline changes");
  Require(!server->room.Leave(peer, 2), "wait for author stream");
  Sync(*server, client, 11000000);
  server.reset();
  server = std::make_unique<Host>(checkpoint);
  Require(server->Id() == id && server->room.Leave(peer, 2), "restored prefix");
  Require(server->room.Admit(peer), "rejoin");
  Client restored{id};
  Sync(*server, restored, 21000000);
  Require(restored.counter.is_loaded() && restored.counter->value == 2, "exactly once after restart");
  std::puts("PASS offline changes, duplicates, restart and rejoin");
  OfflinePairs();
  GrowingRoom();
}
