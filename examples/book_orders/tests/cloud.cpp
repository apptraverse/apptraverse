#include "session.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <thread>

namespace {
using namespace book_orders;
using namespace std::chrono_literals;

constexpr auto kDeadline = 100s;

[[noreturn]] void Failed(std::string_view stage, std::string_view reason) {
  std::cerr << "FAIL " << stage << " (" << reason << ")\n";
  std::exit(1);
}

View Until(Session const& session, std::string_view stage, auto predicate,
           std::chrono::seconds timeout = kDeadline) {
  const auto end = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < end) {
    auto view = session.GetView();
    if (predicate(view)) {
      std::cout << "PASS " << stage << std::endl;
      return view;
    }
    if (view.status.ends_with("-failed") || view.status == "identity-mismatch" ||
        view.status == "invalid-invite") Failed(stage, view.status);
    std::this_thread::sleep_for(100ms);
  }
  Failed(stage, session.GetView().status);
}

std::string Receive(std::filesystem::path const& coordination, std::string_view key) {
  const auto end = std::chrono::steady_clock::now() + kDeadline;
  while (std::chrono::steady_clock::now() < end) {
    std::ifstream file(coordination / key);
    std::string value;
    if (std::getline(file, value)) {
      if (value.ends_with('\r')) value.pop_back();
      if (!value.empty()) return value;
    }
    std::this_thread::sleep_for(100ms);
  }
  Failed(key, "other probe did not publish a marker");
}

void Send(std::filesystem::path const& coordination, std::string_view key, std::string const& value) {
  auto temporary = coordination / (std::string(key) + ".tmp");
  std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
  file << value << '\n';
  file.close();
  if (!file) Failed(key, "marker write failed");
  std::filesystem::rename(temporary, coordination / key);
}

void Manager(Session& session, std::filesystem::path const& coordination) {
  const auto guest = Receive(coordination, "employee-id");
  session.Submit({.action = Action::Create, .order = {.customer = "Cross-platform Reader",
      .email = "reader@example.test", .books = {"Paper Horizons"}, .platform = "Bookshop",
      .currency = "USD", .amountMinor = 2000}});
  Until(session, "manager created order", [](auto const& v) { return v.orders.size() == 1; });
  session.Submit({.action = Action::Invite, .endpoint = guest, .name = "Remote employee", .role = Role::Employee});
  auto invite = Until(session, "issued addressed invitation", [](auto const& v) { return !v.invite.empty(); });
  Send(coordination, "invite", invite.invite);
  Until(session, "received edit, completion and one manager notice", [](auto const& v) {
    return v.orders.size() == 1 && v.orders.front().completed &&
           v.orders.front().notes == "Updated from another native client" && v.notices.size() == 1;
  });
  // Exercise an established, idle connection instead of bootstrap traffic.
  std::this_thread::sleep_for(10s);
  session.Submit({.action = Action::Create, .order = {.customer = "Post-join Reader",
      .email = "second-reader@example.test", .books = {"Paper Horizons"}, .platform = "Bookshop",
      .currency = "USD", .amountMinor = 2400}});
  Until(session, "manager created a second order after the employee joined", [](auto const& v) {
    return v.orders.size() == 2;
  });
  Send(coordination, "manager-done", "ok");
  Receive(coordination, "employee-saw-both-orders");
  auto const current = session.GetView();
  for (auto const& order : current.orders) {
    session.Submit({.action = Action::Delete, .id = order.id});
  }
  Until(session, "manager deleted both test orders", [](auto const& v) { return v.orders.empty(); });
  Receive(coordination, "employee-done");
}

void Employee(Session& session, std::filesystem::path const& coordination, std::string const& id) {
  Send(coordination, "employee-id", id);
  session.Submit({.action = Action::Join, .invite = Receive(coordination, "invite")});
  auto before = Until(session, "employee joined and received initial order", [](auto const& v) {
    return v.joined && v.role == Role::Employee && v.orders.size() == 1;
  }).orders.front();
  auto order = before;
  order.notes = "Updated from another native client";
  session.Submit({.action = Action::Edit, .order = order, .before = before});
  session.Submit({.action = Action::SetCompleted, .id = order.id, .completed = true});
  Until(session, "employee changed and completed order", [&](auto const& v) {
    return v.notices.empty() && std::any_of(v.orders.begin(), v.orders.end(), [&](auto const& item) {
      return item.id == order.id && item.completed;
    });
  });
  Receive(coordination, "manager-done");
  Until(session, "employee received the new order without reconnecting", [](auto const& v) {
    return v.orders.size() == 2 && std::any_of(v.orders.begin(), v.orders.end(), [](auto const& order) {
      return order.customer == "Post-join Reader";
    });
  }, 5s);
  Send(coordination, "employee-saw-both-orders", "ok");
  Until(session, "employee received both deletions without reconnecting", [](auto const& v) {
    return v.orders.empty();
  }, 10s);
  Send(coordination, "employee-done", "ok");
}

constexpr std::string_view kManagerOrder = "Manager offline order";
constexpr std::string_view kEmployeeOrder = "Employee offline order";

bool HasOrder(View const& view, std::string_view name) {
  return std::ranges::find(view.orders, name, &Order::customer) != view.orders.end();
}

void Alternate(Session& session, std::filesystem::path const& coordination,
               bool manager, bool offline) {
  auto const own = manager ? kManagerOrder : kEmployeeOrder;
  auto const remote = manager ? kEmployeeOrder : kManagerOrder;
  auto local = Until(session, "restored workspace and identity", [=](auto const& v) {
    return v.ready && !v.endpoint.empty() && v.joined != manager &&
           v.role == (manager ? Role::Manager : Role::Employee);
  });
  if (offline) {
    if (local.online || !local.orders.empty()) Failed("offline precondition", local.status);
    session.Submit({.action = Action::Create, .order = {.customer = std::string(own),
        .email = "offline@example.test", .books = {"Paper Horizons"}, .platform = "Bookshop",
        .currency = "USD", .amountMinor = 2000}});
    Until(session, "offline write is visible only in the local workspace", [=](auto const& v) {
      return !v.online && v.orders.size() == 1 && HasOrder(v, own);
    });
    return;
  }
  if (!HasOrder(local, own)) Failed("restart preserved offline order", local.status);
  Until(session, "reconnected without resubmitting the offline order",
        [](auto const& v) { return v.online; });
  if (manager) {
    if (HasOrder(session.GetView(), remote)) Failed("employee is still stopped", "remote order arrived early");
    Send(coordination, "manager-reconnected", "ok");
  }
  auto merged = Until(session, "both offline orders converged without duplicates", [=](auto const& v) {
    return v.online && v.orders.size() == 2 && HasOrder(v, own) && HasOrder(v, remote);
  });
  auto const employee = std::ranges::find(merged.orders, kEmployeeOrder, &Order::customer);
  auto const managerOrder = std::ranges::find(merged.orders, kManagerOrder, &Order::customer);
  const auto expected = employee->id + "," + managerOrder->id + ",";
  std::string history;
  for (auto const& entry : merged.history) {
    if (std::ranges::find(merged.orders, entry.orderId, &Order::id) != merged.orders.end()) {
      history += entry.orderId + ",";
    }
  }
  auto const marker = manager ? "manager-history" : "employee-history";
  auto const peerMarker = manager ? "employee-history" : "manager-history";
  Send(coordination, marker, history);
  if (history != expected || history != Receive(coordination, peerMarker)) {
    Failed("same SharedNode event order", "history differs");
  }
  std::cout << "PASS same SharedNode event order: " << history << '\n';
}
}  // namespace

int main(int argc, char** argv) {
  if (argc != 4) {
    std::cerr << "Usage: book_orders_cloud_probe ROLE COORDINATION_DIR PROFILE_DIR\n"
                 "ROLE: manager|employee|manager-offline|employee-offline|manager-reconnect|employee-reconnect\n";
    return 2;
  }
  const std::string_view role = argv[1];
  bool const manager = role == "manager" || role == "manager-offline" || role == "manager-reconnect";
  if (!manager && role != "employee" && role != "employee-offline" && role != "employee-reconnect") return 2;
  bool const offline = role.ends_with("-offline");
  const std::filesystem::path coordination = argv[2];
  std::filesystem::create_directories(coordination);
  Session session({.profile = argv[3], .name = manager ? "Cross-platform manager" : "Remote employee",
                   .network = !offline});
  if (offline || role.ends_with("-reconnect")) {
    Alternate(session, coordination, manager, offline);
    return 0;
  }
  auto ready = Until(session, "live Æthernet identity", [](auto const& v) { return v.ready && !v.endpoint.empty() && v.online; });
  if (role == "manager") Manager(session, coordination);
  else Employee(session, coordination, ready.endpoint);
}
