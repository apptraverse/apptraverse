#include "counter.h"

#include <cstdio>
#include <cstdlib>

#include "apptraverse/client_local_state.h"
#include "apptraverse/distill.h"
#include "apptraverse/memory_link.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/ui/ui_presenters.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/object_clone.h"
#if GUEST_COUNTER_HOSTING
#include "room.h"
#include "../windows/client.h"
#endif

using namespace guest_counter;

struct Supply {
  ae::RamDomainStorage backing;
  std::set<ae::ObjId> constants;
  Supply() {
    ae::Domain domain{backing};
    auto application = BuildGraph(domain);
    FinalizeDistilledGraph(*application);
    SaveDistilledRoot(*application);
    for (auto const& [id, scope] : backing.object_scopes)
      if (scope.is_constant) constants.insert(id);
  }
};

void Check(bool ok, char const* name) {
  if (!ok) {
    std::fprintf(stderr, "Failed: %s\n", name);
    std::exit(1);
  }
}

void Exercise(Supply& supply, ae::RamDomainStorage& user, ae::RamDomainStorage& local,
              int initial, int scale, bool change) {
  auto& backing = supply.backing;
  ClientLocalDomainStorage routed{user, local, backing, CollectClientLocalRoots(backing)};
  OverlayDomainStorage overlay{routed, backing, supply.constants};
  ae::Domain domain{overlay};
  auto app = LoadApplication<Application>(domain, ae::ObjId{kApplication});
  app->Prepare();
  auto device = app->window->device_state;
  Check(app->counter->value == initial, "loaded value");
  Check(app->display->control->text == std::to_string(initial), "initial projection");
  if (!change) {
    Check(device->environment.text_scale_milli == scale, "LOCAL text scale");
    return;
  }
  ui::UiDeviceEnvironment environment;
  environment.text_scale_milli = scale;
  environment.dark = true;
  environment.supported_settings = ui::kSystemTextScale | ui::kSystemDarkMode;
  device->ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
  auto click = [&](unsigned button, int expected) {
    app->buttons.at(button)->button->NotifyClicked();
    Check(app->counter->value == expected, "local event");
    Check(app->display->control->text == std::to_string(expected), "projection");
  };
  click(0, -1);
  click(1, 0);
  click(1, 1);
  click(2, 0);
  click(1, 1);
  Check(app->counter->journal.size() == 5, "journal size");
  Check(!app->CommandAvailable(Command::join), "local profile has no sharing");
  ae::DomainGraph save{&domain};
  Check(save.SaveRoot(app.cached(), app.id()).IsOk(), "USER");
  Check(save.SaveRoot(device.cached(), device.id()).IsOk(), "LOCAL");
  Check(local.state.contains(device.id()) && !user.state.contains(device.id()), "partition");
}

#if GUEST_COUNTER_HOSTING
constexpr char kDeviceUid[] = "00000000-0000-4000-8000-000000000001";
constexpr char kRoomUid[] = "00000000-0000-4000-8000-000000000002";
constexpr char kServiceUid[] = "00000000-0000-4000-8000-000000000003";

class TestTransport final : public IConnectionTransport {
 public:
  bool online{true};
  unsigned bindings{};
  std::string sent;
  Receiver service_receiver, peer_receiver;
  std::string device{kDeviceUid};
  void Service(ConnectionTime) override {}
  void NetworkChanged(NetworkObservation) override {}
  bool Ready() const override { return online; }
  TransportPhase Phase() const override { return {}; }
  std::string const& EndpointId() const override { return device; }
  std::string Name() const override { return "test"; }
  bool WatchPeer(std::string const&) override { return true; }
  bool ConfigureRawService(std::string const& service, Receiver receiver,
                           std::function<void()>) override {
    Check(service == kServiceUid, "raw service address");
    ++bindings;
    service_receiver = std::move(receiver);
    return true;
  }
  void SetReceiver(Receiver receiver) override { peer_receiver = std::move(receiver); }
  bool Send(std::string const& destination, Bytes const& bytes) override {
    if (destination == kServiceUid) {
      Check(bool(service_receiver), "raw service configured before send");
      sent.assign(bytes.begin(), bytes.end());
    }
    return true;
  }
  LinkAvailability Availability(std::string const&) const override {
    return online ? LinkAvailability::Online : LinkAvailability::Offline;
  }
  void Reply(std::string const& text) {
    service_receiver(kServiceUid, Bytes(text.begin(), text.end()));
  }
};

void ConnectByUid(Supply& supply) {
  ae::RamDomainStorage user, local;
  auto& backing = supply.backing;
  ClientLocalDomainStorage routed{user, local, backing, CollectClientLocalRoots(backing)};
  OverlayDomainStorage overlay{routed, backing, supply.constants};
  ae::Domain domain{overlay};
  auto model = LoadApplication<Application>(domain, ae::ObjId{kApplication});
  model->Prepare();
  model->ConfigureSharing(true, false);
  ApplicationModelRuntime runtime;
  auto transport = std::make_unique<TestTransport>();
  auto& mock = *transport;
  Client client{runtime, *model, backing, std::move(transport), kServiceUid, [] { return true; }};
  client.Tick();
  Check(model->sharing.identity->control->text.empty(), "UID hidden before sharing");
  mock.Reply("GC2 idle");
  Check(model->sharing.address->control->text.empty(), "separate peer input");
  mock.online = false;
  client.Tick();
  model->ChangeValue(Operation::increment);
  mock.online = true;
  client.Tick();
  Check(mock.sent == "GC2 resume" && model->counter->value == 1, "local input during reconnect");
  model->sharing.buttons.back()->button->NotifyClicked();
  client.Tick();
  Check(mock.sent == "GC2 share" && !model->CommandAvailable(Command::share),
        "one share request while creating a room");
  mock.Reply("GC2 denied");
  model->sharing.address->control->text = kRoomUid;
  model->Request(Command::join);
  client.Tick();
  Check(mock.sent == std::string("GC2 join ") + kRoomUid, "direct connect by peer UID");
  mock.Reply(std::string("GC2 room ") + kRoomUid + " 42");
  Check(!model->CommandAvailable(Command::join), "recovered admission starts initial sync");
  mock.Reply(std::string("GC2 room ") + kRoomUid + " 42");
  client.Tick();
  Check(mock.sent == std::string("GC2 ready ") + kRoomUid + " 42",
        "announce readiness after binding the initial state receiver");
}

void LeaveAndRestart(Supply& supply) {
  ae::RamDomainStorage user, local;
  auto& backing = supply.backing;
  ClientLocalDomainStorage routed{user, local, backing, CollectClientLocalRoots(backing)};
  OverlayDomainStorage overlay{routed, backing, supply.constants};
  std::string receipt, final_request;
  for (int stage = 0; stage < 2; ++stage) {
    ae::Domain domain{overlay};
    auto model = LoadApplication<Application>(domain, ae::ObjId{kApplication});
    model->Prepare();
    model->ConfigureSharing(true, false);
    auto save = [&] {
      ae::DomainGraph graph{&domain};
      return graph.SaveRoot(model.cached(), model.id()).IsOk();
    };
    if (stage == 0) {
      auto node = Counter::ptr::Create(ae::CreateWith{domain});
      for (auto uid : {kRoomUid, kDeviceUid}) {
        auto link = SharedLinkDescriptor::ptr::Create(ae::CreateWith{domain});
        link->endpoint_uid = uid;
        InitializeRuntimeNode(*link);
        node->links.push_back(link);
      }
      SharedSyncRuntime::InitializeLocalState(*node);
      InitializeRuntimeNode(*node);
      model->SwitchCounter(node);
    }
    ApplicationModelRuntime runtime;
    auto transport = std::make_unique<TestTransport>();
    auto& mock = *transport;
    Client client{runtime, *model, backing, std::move(transport), kServiceUid, save};
    client.Tick();
    if (stage == 0) {
      Check(model->CommandAvailable(Command::disconnect), "shared controls");
      model->Request(Command::disconnect);
      client.Tick();
      Check(mock.sent.starts_with("GC2 prepare-leave "), "prepare request");
      receipt = mock.sent.substr(std::string_view{"GC2 prepare-leave "}.size());
      mock.online = false;
      client.Tick();
      model->ChangeValue(Operation::increment);
      Check(model->counter->value == 1 && model->counter->journal.size() == 1,
            "offline click while preparing");
      Check(model->status() == Status::preparing, "no offline cutover");
      mock.online = true;
      client.Tick();
      Check(mock.bindings == 2, "control rebind after reconnect");
      mock.Reply("GC2 prepared " + receipt + "1");
      Check(model->counter->value == 1, "stale prepare ignored");
      mock.Reply("GC2 prepared " + receipt);
      Check(model->counter->value == 0 && model->ActiveRoom()->value == 1, "prepared cutover");
      auto& ledger = *model->ActiveRoom()->local_state;
      Check(local.state.contains(ledger.obj_id) && !user.state.contains(ledger.obj_id),
            "delivery ledger is LOCAL");
      for (auto const& peer : ledger.peers)
        Check(local.state.contains(peer.id()) && !user.state.contains(peer.id()), "peer is LOCAL");
      model->ChangeValue(Operation::decrement);
      client.Tick();
      final_request = mock.sent;
      Check(final_request.starts_with("GC2 leave ") && final_request.find(" 1 ") != std::string::npos,
            "frozen shared prefix");
      Check(save(), "save pending exit");
    } else {
      Check(model->status() == Status::leaving && model->counter->value == -1,
            "recover local operations during exit");
      Check(mock.sent == final_request, "retry identical leave");
      mock.Reply("GC2 left " + receipt + "1");
      Check(model->ActiveRoom().is_valid(), "stale left ignored");
      mock.Reply("GC2 left " + receipt);
      Check(!model->ActiveRoom().is_valid() && !model->sharing.leave_intent,
            "confirmed departure");
      Check(model->counter->value == -1 && model->CommandAvailable(Command::join),
            "post-cutover click preserved");
      Check(!model->CommandAvailable(Command::google), "accounts disabled");
      model->ChangeValue(Operation::reset);
      Check(model->counter->value == 0, "reset after exit");
    }
  }
}

void Replication(Supply& supply) {
  MemoryLinkNetwork network;
  MemoryLink first{network, "first"}, second{network, "second"};
  ae::RamDomainStorage a, b;
  auto& backing = supply.backing;
  OverlayDomainStorage left_storage{a, backing, supply.constants};
  OverlayDomainStorage right_storage{b, backing, supply.constants};
  ae::Domain left{left_storage}, right{right_storage};
  auto model = LoadApplication<Application>(right, ae::ObjId{kApplication});
  model->Prepare();
  model->buttons.at(1)->button->NotifyClicked();
  SharedSyncRuntime one{left, left_storage, first, "first", [] { return true; }};
  SharedSyncRuntime two{right, right_storage, second, "second", [] { return true; }};
  ConfigureRoom(one, "first");
  ConfigureRoom(two, "first");
  Check(BindSupply(two, *model, backing), "client origins");
  auto join_source = AddSharedLinkEvent::ptr::Declare(ae::CreateWith{left}.with_id(kJoinPrefab));
  auto change_source = Change::ptr::Declare(ae::CreateWith{left}.with_id(kChangePrefab));
  auto leave_source = RemoveSharedLinkEvent::ptr::Declare(ae::CreateWith{left}.with_id(kLeavePrefab));
  Check(one.BindEventPrefab(join_source, backing) && one.BindEventPrefab(change_source, backing)
        && one.BindEventPrefab(leave_source, backing), "host origins");
  auto room = Counter::ptr::Create(ae::CreateWith{left});
  auto link = [&](std::string uid) {
    auto descriptor = SharedLinkDescriptor::ptr::Create(ae::CreateWith{left});
    descriptor->endpoint_uid = std::move(uid);
    InitializeRuntimeNode(*descriptor);
    return descriptor;
  };
  room->links = {link("first")};
  SharedSyncRuntime::InitializeLocalState(*room);
  InitializeRuntimeNode(*room);
  one.RegisterNode(room);
  SharedNode::ptr replica;
  two.ExpectInitialState(room.id(), "first", Counter::kClassId,
                         [&](SharedNode::ptr node) {
    replica = std::move(node);
    model->SwitchCounter(Counter::ptr{replica});
  });
  auto join = CloneEventPrefab(join_source);
  join->link = link("second");
  Check(one.AdmitPeer(room.id(), join, "second"), "admission");
  auto deliver = [&] {
    for (int tick = 1; tick <= 10; ++tick) {
      auto now = network.NowUs() + 1000000;
      network.AdvanceTo(now);
      one.Service(now);
      two.Service(now);
      for (auto const& packet : network.PendingPackets()) network.Deliver(packet.id);
    }
  };
  deliver();
  Check(replica.is_loaded(), "initial replica");
  Check(model->counter->value == 0, "discard previous local count");
  model->buttons.at(1)->button->NotifyClicked();
  Check(static_cast<Counter&>(*replica).value == 1 && room->value == 0, "immediate local apply");
  deliver();
  Check(room->value == 1, "delivery");
  auto denied = CloneEventPrefab(model->prefabs.leave);
  denied->endpoint_uid = "first";
  Check(!two.RemovePeer(room.id(), denied), "only the service can remove members");
  auto remove = CloneEventPrefab(leave_source);
  remove->endpoint_uid = "second";
  Check(one.RemovePeer(room.id(), remove), "remove");
  Check(room->links.size() == 1 && room->local_state->peers.empty(), "membership");
  two.UnregisterNode(replica.id());
  model->SwitchCounter({});
  Check(model->counter->value == 0, "new local counter after leaving");
  model->buttons.at(0)->button->NotifyClicked();
  Check(model->counter->value == -1, "local input after leaving");
}
#endif

int main() {
  RegisterModel();
  ui::EnsureUiControlRegistration();
  Supply supply;
  ae::RamDomainStorage user, local, other_user, other_local;
  Exercise(supply, user, local, 0, 1250, true);
  Exercise(supply, user, local, 1, 1250, false);
  Exercise(supply, other_user, other_local, 0, 1500, true);
  Exercise(supply, user, other_local, 1, 1500, false);
#if GUEST_COUNTER_HOSTING
  Replication(supply);
  ConnectByUid(supply);
  LeaveAndRestart(supply);
  std::puts("PASS: admission, delivery, removal");
#endif
  std::puts("PASS: local events, cold reload, USER/LOCAL");
}
