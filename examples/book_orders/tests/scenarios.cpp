#include "session.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include "apptraverse/connection_runtime.h"
#include "apptraverse/memory_link.h"
#include "apptraverse/shared_sync.h"

namespace {
using namespace std::chrono_literals;
using namespace apptraverse;
using namespace book_orders;

void Check(bool success, std::string_view reason) {
  if (success) return;
  std::cerr << "FAIL: " << reason << '\n';
  std::exit(1);
}

View Until(Session const& session, auto predicate, std::string_view reason) {
  auto const deadline = std::chrono::steady_clock::now() + 15s;
  do {
    auto view = session.GetView();
    if (predicate(view)) return view;
    if (view.status == "save-failed" || view.status == "load-failed" || view.status == "sync-failed") break;
    std::this_thread::sleep_for(20ms);
  } while (std::chrono::steady_clock::now() < deadline);
  auto view = session.GetView();
  std::cerr << "Endpoint: " << view.endpoint << ", status: " << view.status
            << ", members: " << view.members.size() << ", orders: " << view.orders.size() << '\n';
  Check(false, reason);
  return {};
}

struct Network {
  MemoryLinkNetwork wire;
  std::mutex mutex;
  std::atomic<bool> connected{true};
  bool dropEvent{}, dropAck{}, duplicateEvent{};
  int lostEvents{}, lostAcks{}, duplicateEvents{};
  std::map<std::pair<std::string, std::uint64_t>, SharedEventStamp> events;
  std::map<std::pair<std::string, std::string>, std::uint64_t> receipts;

  void InjectFaults() {
    std::lock_guard lock(mutex);
    dropEvent = dropAck = duplicateEvent = true;
  }

  bool ExercisedFaults() {
    std::lock_guard lock(mutex);
    return lostEvents == 1 && lostAcks == 1 && duplicateEvents == 1;
  }

  bool ReceivedThrough(std::string const& author, std::string const& recipient, std::uint64_t index) {
    std::lock_guard lock(mutex);
    auto receipt = receipts.find({author, recipient});
    return receipt != receipts.end() && receipt->second >= index;
  }

  SharedEventStamp AuthoredEvent(std::string const& author, std::uint64_t index) {
    std::lock_guard lock(mutex);
    auto event = events.find({author, index});
    Check(event != events.end(), "missing event stamp after native receipt");
    return event->second;
  }
};

class Transport final : public IConnectionTransport {
 public:
  Transport(Network& network, std::string uid) : network_(network), uid_(std::move(uid)) {
    std::lock_guard lock(network_.mutex);
    link_ = std::make_unique<MemoryLink>(network_.wire, uid_);
    link_->SetReceiver([this](auto const& from, auto const& bytes) { inbox_.emplace_back(from, bytes); });
  }

  ~Transport() override {
    std::lock_guard lock(network_.mutex);
    link_.reset();
  }

  void Service(ConnectionTime) override {
    if (!network_.connected) return;
    {
      std::lock_guard lock(network_.mutex);
      auto packets = network_.wire.PendingPackets();
      for (auto iter = packets.rbegin(); iter != packets.rend(); ++iter) {
        if (iter->destination != uid_) continue;
        SharedSyncMessage message;
        if (DeserializeSharedSyncMessage(iter->bytes, message)) {
          if (message.kind == SharedSyncKind::Event) {
            auto const& stamp = message.stamp;
            network_.events.try_emplace({stamp.author_uid, stamp.index}, stamp);
          }
          if (message.kind == SharedSyncKind::Event && network_.dropEvent) {
            network_.dropEvent = false;
            ++network_.lostEvents;
            network_.wire.Drop(iter->id);
            continue;
          }
          if (message.kind == SharedSyncKind::Ack && message.acknowledged_kind == SharedSyncKind::Event && network_.dropAck) {
            network_.dropAck = false;
            ++network_.lostAcks;
            network_.wire.Drop(iter->id);
            continue;
          }
          if (message.kind == SharedSyncKind::Event && network_.duplicateEvent) {
            network_.duplicateEvent = false;
            ++network_.duplicateEvents;
            network_.wire.Duplicate(iter->id);
          }
        }
        if (network_.wire.Deliver(iter->id) && message.kind == SharedSyncKind::Ack &&
            message.acknowledged_kind == SharedSyncKind::Event) {
          auto const& prefix = message.received_prefix;
          auto& recorded = network_.receipts[{prefix.author_uid, iter->source}];
          recorded = std::max(recorded, prefix.index);
        }
      }
    }
    for (auto const& [source, bytes] : inbox_) if (receiver_) receiver_(source, bytes);
    inbox_.clear();
  }

  void NetworkChanged(NetworkObservation) override {}
  bool Ready() const override { return true; }
  TransportPhase Phase() const override {
    return network_.connected ? TransportPhase::Connected : TransportPhase::Disconnected;
  }
  std::string const& EndpointId() const override { return uid_; }
  std::string Name() const override { return "AppTraverse MemoryLink"; }
  bool WatchPeer(std::string const&) override { return true; }
  void SetReceiver(Receiver receiver) override { receiver_ = std::move(receiver); }
  LinkAvailability Availability(std::string const&) const override {
    return network_.connected ? LinkAvailability::Online : LinkAvailability::Offline;
  }
  bool Send(std::string const& to, std::vector<std::uint8_t> const& bytes) override {
    if (!network_.connected) return false;
    std::lock_guard lock(network_.mutex);
    return link_->Send(to, bytes);
  }

 private:
  Network& network_;
  std::string uid_;
  std::unique_ptr<MemoryLink> link_;
  Receiver receiver_;
  std::vector<std::pair<std::string, std::vector<std::uint8_t>>> inbox_;
};

class Presence final : public IPresenceSource {
 public:
  void Service(ConnectionTime) override {}
  void NetworkChanged(NetworkObservation) override {}
  void Watch(PresenceTarget) override {}
  void Unwatch(PresenceTarget const&) override {}
  std::vector<PresenceReading> Observations() const override { return {}; }
};

Options Peer(Network& network, std::filesystem::path profile, std::string name, char suffix, int version = 2) {
  Options options;
  options.profile = std::move(profile);
  options.name = std::move(name);
  options.version = version;
  options.adapters = [&network, suffix](auto const&) -> ConnectionAdapters {
    std::string uid("00000000-0000-4000-8000-000000000000");
    uid.back() = suffix;
    return {std::make_unique<Transport>(network, std::move(uid)), std::make_unique<Presence>()};
  };
  return options;
}

Order NewOrder(std::string customer) {
  Order order;
  order.customer = std::move(customer);
  order.email = "order@example.test";
  order.books = {"A Field Guide to Blue Hours", "The Midnight Florist"};
  order.platform = "Web store";
  order.currency = "USD";
  order.amountMinor = 2590;
  order.notes = "First note";
  order.assignee = "Monica Reed";
  return order;
}

Order const* Find(View const& view, std::string const& id) {
  auto order = std::ranges::find(view.orders, id, &Order::id);
  return order == view.orders.end() ? nullptr : &*order;
}

Order Create(Session& session, Order input) {
  session.Submit({.action = Action::Create, .order = input});
  auto view = Until(session, [&](View const& current) {
    return std::ranges::find(current.orders, input.customer, &Order::customer) != current.orders.end();
  }, "create order");
  auto order = std::ranges::find(view.orders, input.customer, &Order::customer);
  Check(order->createdAt > 0 && !order->lastAuthor.empty() && !order->completed &&
        view.preferences.selected == order->id && !view.preferences.editing, "new order metadata and selection");
  return *order;
}

void Edit(Session& session, Order const& before, Order after) {
  session.Submit({.action = Action::Edit, .order = std::move(after), .before = before, .id = before.id});
}

void Complete(Session& session, std::string id, bool completed) {
  session.Submit({.action = Action::SetCompleted, .id = std::move(id), .completed = completed});
}

void Admit(Session& owner, Session& invitee, Role role, std::string name) {
  auto guest = Until(invitee, [](auto const& view) { return view.online && !view.endpoint.empty(); }, "invitee Aether identity");
  auto lastCode = owner.GetView().invite;
  owner.Submit({.action = Action::Invite, .endpoint = guest.endpoint, .name = std::move(name), .role = role});
  auto host = Until(owner, [&](auto const& view) {
    return !view.invite.empty() && view.invite != lastCode && view.status == "invite-ready";
  }, "owner creates UID-targeted invitation");
  invitee.Submit({.action = Action::Join, .invite = host.invite});
  auto shared = Until(invitee, [&](auto const& view) { return view.joined && view.workspace == host.workspace; }, "join workspace from native snapshot");
  Check(shared.role == role && !shared.canInvite, "workspace role is determined by invitation");
}

void Offline(std::filesystem::path const& root) {
  Options options;
  options.profile = root / "offline";
  options.name = "Нина";
  options.network = false;
  std::string id;
  {
    Session session(options);
    Until(session, [](auto const& view) { return view.ready && !view.online; }, "first offline launch");
    session.Submit({.action = Action::LoadDemo});
    auto demo = Until(session, [](auto const& view) { return view.orders.size() == 30; }, "load 30 fictional orders");
    Check(std::ranges::count(demo.orders, true, &Order::completed) == 12 && demo.notices.empty(), "demo has both statuses and no historical delivery");
    session.Submit({.action = Action::LoadDemo});
    auto entry = Create(session, NewOrder("Вера Соколова"));
    id = entry.id;
    auto draft = entry;
    draft.notes = "Изменение офлайн";
    Edit(session, entry, draft);
    auto saved = Until(session, [&](auto const& view) {
      auto order = Find(view, id);
      return order && order->notes == draft.notes;
    }, "offline edit");
    Check(saved.orders.size() == 31, "demo import is idempotent");
    auto settings = saved.preferences;
    settings.filter = Filter::Pending;
    settings.sort = Sort::Customer;
    settings.search = "Вера";
    settings.theme = Theme::Dark;
    settings.language = Language::Russian;
    settings.scroll = 381;
    settings.field = "notes";
    settings.selectionStart = 1;
    settings.selectionEnd = 4;
    settings.draft = draft;
    settings.draft.notes = "Черновик";
    settings.editing = true;
    session.SavePreferences(settings);
    Until(session, [](auto const& view) { return view.preferences.editing && view.preferences.scroll == 381; }, "durable local editor state");
    Session duplicate(options);
    Until(duplicate, [](auto const& view) { return view.status == "profile-in-use"; }, "exclusive profile ownership");
  }
  {
    Session session(options);
    auto view = Until(session, [](auto const& current) { return current.ready; }, "reopen offline workspace");
    auto order = Find(view, id);
    auto const& settings = view.preferences;
    Check(order && order->notes == "Изменение офлайн" && order->lastAuthor == options.name, "USER restored");
    Check(settings.selected == id && settings.draft.notes == "Черновик" && settings.editing &&
        settings.field == "notes" && settings.selectionStart == 1 && settings.selectionEnd == 4 &&
        settings.scroll == 381 && settings.theme == Theme::Dark && settings.language == Language::Russian &&
        settings.filter == Filter::Pending && settings.sort == Sort::Customer && settings.search == "Вера", "LOCAL restored");
    session.Submit({.action = Action::Delete, .id = id});
    auto deleted = Until(session, [&](auto const& current) { return !Find(current, id); }, "manager deletes an order");
    Check(deleted.preferences.selected.empty() && deleted.history.front().change == Change::Deleted &&
          deleted.history.front().time > 0 && deleted.history.front().author == options.name, "audit survives deletion");
  }
  std::cout << "PASS offline CRUD, demo, USER/LOCAL and profile lease\n";
}

void Distributed(std::filesystem::path const& root) {
  Network network;
  Session owner(Peer(network, root / "owner", "Avery Lane", 'a'));
  auto oldOptions = Peer(network, root / "employee-v1", "Monica Reed", 'b', 1);
  auto employee1 = std::make_unique<Session>(oldOptions);
  Session employee2(Peer(network, root / "employee-v2", "Oleg Kim", 'c'));
  Session manager(Peer(network, root / "manager-v2", "Yuna Park", 'd'));
  auto ownerId = Until(owner, [](auto const& view) { return view.online && view.canInvite; }, "workspace owner endpoint").endpoint;

  auto original = NewOrder("Parallel Books");
  original.reference = "PO-9248";
  auto order = Create(owner, original);
  Admit(owner, *employee1, Role::Employee, "Monica Reed");
  Admit(owner, employee2, Role::Employee, "Oleg Kim");
  Admit(owner, manager, Role::Manager, "Yuna Park");
  auto roster = [](auto const& view) { return view.members.size() == 4; };
  auto firstId = Until(*employee1, roster, "old peer sees all members").endpoint;
  auto secondId = Until(employee2, roster, "employee sees all members").endpoint;
  auto managerId = Until(manager, roster, "second manager sees all members").endpoint;

  employee1->Submit({.action = Action::Delete, .id = order.id});
  auto denied = Until(*employee1, [](auto const& view) { return view.status == "permission-denied"; }, "employee does not have manager commands");
  Check(denied.version == 1 && Find(denied, order.id), "old version still reads the order");

  network.connected = false;
  Until(owner, [](auto const& view) { return !view.online; }, "owner partitioned");
  Until(*employee1, [](auto const& view) { return !view.online; }, "first employee partitioned");
  Until(employee2, [](auto const& view) { return !view.online; }, "second employee partitioned");

  auto pending = Create(*employee1, NewOrder("Offline Books"));
  auto first = order;
  first.notes = "Collected by courier";
  first.reference.clear();
  Edit(*employee1, order, first);
  auto second = order;
  second.platform = "Marketplace";
  Edit(employee2, order, second);
  Complete(*employee1, order.id, true);
  Complete(employee2, order.id, true);
  auto locallyComplete = [&](auto const& view) {
    auto found = Find(view, order.id);
    return found && found->completed;
  };
  Until(*employee1, locallyComplete, "V1 completes offline");
  Until(employee2, locallyComplete, "V2 completes offline");
  Check(!Find(owner.GetView(), order.id)->completed, "partition prevents peer state from leaking");

  employee1.reset();
  employee1 = std::make_unique<Session>(oldOptions);
  auto recovered = Until(*employee1, locallyComplete, "old peer restores durable changes before network");
  Check(recovered.joined && Find(recovered, pending.id) && !recovered.online, "restart preserves pending work");
  network.InjectFaults();
  network.connected = true;

  // Both replicas can show a completed order before receiving both attempts.
  // A cumulative native ACK proves which attempts have actually been applied.
  // Each employee's completion follows its earlier authored operations here.
  constexpr std::uint64_t firstCompletion = 3, secondCompletion = 2;
  auto allManagerReceipts = [&] {
    return network.ReceivedThrough(firstId, ownerId, firstCompletion) &&
        network.ReceivedThrough(secondId, ownerId, secondCompletion) &&
        network.ReceivedThrough(firstId, managerId, firstCompletion) &&
        network.ReceivedThrough(secondId, managerId, secondCompletion);
  };
  auto const receiptDeadline = std::chrono::steady_clock::now() + 15s;
  while (!allManagerReceipts() && std::chrono::steady_clock::now() < receiptDeadline)
    std::this_thread::sleep_for(20ms);
  Check(allManagerReceipts(), "both managers acknowledged both completion attempts");
  auto firstStamp = network.AuthoredEvent(firstId, firstCompletion);
  auto secondStamp = network.AuthoredEvent(secondId, secondCompletion);
  auto ranked = [](SharedEventStamp const& stamp) { return std::pair{stamp.timestamp_us, stamp.event_id}; };
  auto const* completingEmployee = ranked(firstStamp) < ranked(secondStamp) ? "Monica Reed" : "Oleg Kim";

  auto merged = [&](View const& view) {
    auto found = Find(view, order.id);
    return found && found->completed && found->notes == first.notes && found->platform == second.platform &&
        found->reference == original.reference && Find(view, pending.id);
  };
  auto notification = [&](View const& view) {
    return merged(view) && view.notices.size() == 1 && view.notices[0].author == completingEmployee;
  };
  auto ownerView = Until(owner, notification, "owner converges with one notice");
  auto managerView = Until(manager, notification, "second manager converges with one notice");
  auto employee1View = Until(*employee1, merged, "V1-compatible merge");
  auto employee2View = Until(employee2, merged, "V2-compatible merge");
  Check(employee1View.notices.empty() && employee2View.notices.empty(), "inbox is restricted to managers");
  Check(ownerView.notices[0].id == managerView.notices[0].id &&
      ownerView.notices[0].author == managerView.notices[0].author &&
      ownerView.notices[0].orderId == order.id && Find(ownerView, order.id)->completedAt > 0,
      "replicas resolve the same canonical completion");
  Check(std::ranges::count_if(ownerView.history, [&](auto const& entry) {
    return entry.orderId == order.id && entry.change == Change::Completed;
  }) == 1, "single completion record after concurrent attempts");
  auto const faultDeadline = std::chrono::steady_clock::now() + 3s;
  while (!network.ExercisedFaults() && std::chrono::steady_clock::now() < faultDeadline)
    std::this_thread::sleep_for(20ms);
  Check(network.ExercisedFaults(), "lost Event, lost acknowledgment, and duplicated Event were exercised");

  owner.Submit({.action = Action::ReadNotice, .id = ownerView.notices[0].id});
  Until(owner, [](auto const& view) { return view.notices.size() == 1 && view.notices[0].read; }, "manager reads the notice");
  Check(!manager.GetView().notices[0].read, "notice read status is local");
  Complete(owner, order.id, false);
  Until(manager, [&](auto const& view) { return !Find(view, order.id)->completed; }, "reopen order");
  Complete(owner, order.id, true);
  auto repeated = Until(manager, locallyComplete, "complete reopened order");
  Check(repeated.notices.size() == 1, "reopen and complete does not resend the original notice");
  std::cout << "PASS four users, permissions, partition, restart, mixed versions, conflicts and deduplicated notices\n";
}
}  // namespace

int main() {
  auto const now = std::chrono::steady_clock::now().time_since_epoch().count();
  auto const profile = std::filesystem::temp_directory_path() / ("book-orders-test-" + std::to_string(now));
  Offline(profile);
  Distributed(profile);
  std::error_code error;
  std::filesystem::remove_all(profile, error);
  return 0;
}
