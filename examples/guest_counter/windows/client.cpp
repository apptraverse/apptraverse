#include "client.h"
#if GUEST_COUNTER_ACCOUNTS
#include "login.h"
#include "apptraverse/application_profile.h"
#include <windows.h>
#include <shellapi.h>
#endif
#include <charconv>
#include <chrono>
#include <thread>

namespace guest_counter {
using namespace std::chrono_literals;

Client::Client(ApplicationModelRuntime& runtime, Application& app,
               ae::RamDomainStorage& backing, std::unique_ptr<IConnectionTransport> transport,
               std::string service, std::function<bool()> persist,
               std::function<bool(std::string_view)> send_control)
    : runtime_(runtime), app_(app), backing_(backing), service_(std::move(service)),
      persist_(std::move(persist)), send_control_(std::move(send_control)),
      link_(std::move(transport)) {
  app_.request = [this](Command command, std::string address) {
    Request(command, std::move(address));
  };
  auto room = app_.ActiveRoom();
  if (room.is_valid()) {
    room->local_state.Load();
    auto const& node = *room;
    for (auto const& link : node.links) {
      auto const found = std::find_if(node.local_state->peers.begin(), node.local_state->peers.end(),
          [&](auto const& peer) { return peer->link.id() == link.id(); });
      if (found == node.local_state->peers.end()) uid_ = link->endpoint_uid;
    }
    if (uid_.empty()) std::abort();
    ConnectRoom(node.links.front()->endpoint_uid, node.obj_id, true);
    if (app_.sharing.leave_intent) {
      leave_address_ = node.links.front()->endpoint_uid + " " + std::to_string(node.obj_id.id());
      leave_intent_ = app_.sharing.leave_intent;
      QueueLeave();
    }
  } else {
    // Admission may have succeeded before this installation received the initial graph.
    app_.UpdateRoom(Status::connecting);
    Queue("resume");
  }
}

Client::~Client() {
#if GUEST_COUNTER_ACCOUNTS
  login_stop_.request_stop();
#endif
  app_.request = {};
}

bool Client::Send(std::string const& to, Bytes const& bytes) {
  return bound_ && link_->Ready() && link_->EndpointId() == uid_ && link_->Send(to, bytes);
}
LinkAvailability Client::Availability(std::string const& endpoint) const {
  return link_ && link_->Ready() ? link_->Availability(endpoint) : LinkAvailability::Offline;
}

void Client::Request(Command command, std::string address) {
  switch (command) {
    case Command::share:
      return Queue("share");
    case Command::join:
      if (!ValidUid(address) || address == uid_) return app_.UpdateRoom(Status::invalid_uid);
      return Queue("join " + address);
    case Command::google:
      return Queue("google");
    case Command::disconnect: {
      auto room = app_.ActiveRoom();
      leave_address_ = room->links.front()->endpoint_uid + " " + std::to_string(room.id().id());
      leave_intent_ = SystemUtcMicros();
      return Queue("prepare-leave " + leave_address_ + " " + std::to_string(leave_intent_));
    }
  }
}

void Client::Queue(std::string request) {
  request_ = std::move(request);
  retry_ = 0;
  // A new room requires registration and a single batch of Æther rules.
  const auto timeout = request_ == "share" || request_.starts_with("join ") ||
      request_.starts_with("login ") ? 3min : 30s;
  deadline_ = ReadConnectionTime().monotonic_us +
      std::chrono::duration_cast<std::chrono::microseconds>(timeout).count();
}

void Client::QueueLeave() {
  auto through = app_.ActiveRoom()->local_state->ReceivedPrefix(uid_).index;
  Queue("leave " + leave_address_ + " " + std::to_string(through) + " " +
      std::to_string(leave_intent_));
}

#if GUEST_COUNTER_ACCOUNTS
void Client::Login() {
  auto uid = uid_;
  app_.UpdateRoom(Status::signing_in);
  login_ = std::async(std::launch::async, [this, uid, stop = login_stop_.get_token()]() -> std::string {
    auto start = PostLogin(L"start", std::string("{\"app\":\"") + apptraverse::profile::kApplicationId +
        "\",\"device\":\"" + uid + "\"}");
    auto flow = ParseLogin(start.body);
    if (!flow || stop.stop_requested()) return {};
    auto code = flow->request.substr(26);
    std::transform(code.begin(), code.end(), code.begin(), [](unsigned char ch) {
      return static_cast<char>(std::toupper(ch));
    });
    if (!runtime_.TryPost([this, code](ae::Domain&) { app_.UpdateRoom(Status::confirmation, code); })) return {};
    std::string_view origin{apptraverse::profile::kAccountsUrl};
    auto url = std::wstring(origin.begin(), origin.end()) + L"/cabinet/?connect=" +
        std::wstring(flow->request.begin(), flow->request.end());
    if (reinterpret_cast<std::intptr_t>(ShellExecuteW(nullptr, L"open", url.c_str(),
        nullptr, nullptr, SW_SHOWNORMAL)) <= 32) return {};
    auto body = std::string("{\"app\":\"") + apptraverse::profile::kApplicationId + "\",\"request\":\"" + flow->request +
        "\",\"secret\":\"" + flow->secret + "\"}";
    auto expires = std::chrono::steady_clock::now() + 5min;
    while (!stop.stop_requested() && std::chrono::steady_clock::now() < expires) {
      auto reply = PostLogin(L"poll", body);
      if (auto ticket = ParseTicket(reply.body)) return *ticket;
      if (reply.status != 200 || !LoginPending(reply.body)) return {};
      std::this_thread::sleep_for(1500ms);
    }
    return {};
  });
}
#endif

void Client::Tick() {
  if (!link_) return;
  auto now = ReadConnectionTime();
  link_->Service(now);
  if (!link_->Ready() || link_->EndpointId().empty() ||
      (!uid_.empty() && link_->EndpointId() != uid_)) {
    bound_ = false;
  } else if (!bound_) {
    uid_ = link_->EndpointId();
    auto receive = [this](auto const& from, auto const& bytes) { Receive(from, bytes); };
    // Control messages use the application's raw service. Each room still
    // exchanges SharedNode frames on its own ordinary stream.
    bound_ = link_->ConfigureRawService(service_, receive, [this] { retry_ = 0; });
    if (bound_) {
      retry_ = 0;
      link_->SetReceiver(std::move(receive));
      // Allow a new share or join while the service checks for a saved room.
      if (request_ == "resume") app_.UpdateRoom(Status::local, uid_);
      else if (app_.ActiveRoom().is_valid() && !app_.sharing.leave_intent)
        app_.UpdateRoom(Status::shared, uid_);
    }
  }
  auto room = app_.ActiveRoom();
  if (sync_ && room.is_valid()) {
    ServiceRoom(*sync_, *room, now.monotonic_us, next_progress_);
  }
#if GUEST_COUNTER_ACCOUNTS
  if (login_.valid() && login_.wait_for(0ms) == std::future_status::ready) {
    auto ticket = login_.get();
    if (sync_) return;
    if (ticket.empty()) return app_.UpdateRoom(Status::login_failed);
    Queue("login " + ticket);
  }
#endif
  if (request_.empty()) {
    if (bound_ && room.is_valid() && now.monotonic_us >= next_wake_) {
      SendControl("wake");
      next_wake_ = now.monotonic_us + 30000000;
    }
    return;
  }
  // The worker may have committed the link already. Keep the receiver
  // installed until SharedSync delivers the initial graph, even after a
  // prolonged relay interruption.
  const bool awaiting_graph = request_.starts_with("ready ");
  if (now.monotonic_us >= deadline_ && !app_.sharing.leave_intent && !awaiting_graph) {
    if (request_ == "resume" && bound_) {
      request_.clear();
      return;
    }
    if (request_ == "resume" && !bound_) {
      // Registration can finish after the first service timeout. Resume
      // once the transport binds, even if no button has been pressed.
      deadline_ = now.monotonic_us + 30000000;
      app_.UpdateRoom(Status::unavailable);
      return;
    }
    request_.clear();
    app_.UpdateRoom(Status::unavailable);
  } else if (bound_ && now.monotonic_us >= retry_) {
#if GUEST_COUNTER_ACCOUNTS
    if (request_ == "google") {
      request_.clear();
      Login();
      return;
    }
#endif
    SendControl(request_);
    retry_ = now.monotonic_us + (awaiting_graph && now.monotonic_us >= deadline_
                                     ? 5000000 : 1500000);
  }
}

void Client::SendControl(std::string const& request) {
  auto wire = kProtocol + request;
  if (send_control_) send_control_(wire);
  else Send(service_, Bytes(wire.begin(), wire.end()));
}

void Client::BindLocal() {
  auto& ledger = *app_.ActiveRoom()->local_state;
  auto bind = [&](Node& node) {
    node.SetObjectScope({app_.local_root.id(), {}, false});
    node.base->SetObjectScope(node.object_scope());
  };
  bind(ledger);
  for (auto const& peer : ledger.peers) bind(*peer);
}

void Client::ConnectRoom(std::string const& host, ae::ObjId id, bool restore) {
  sync_ = std::make_unique<SharedSyncRuntime>(*app_.domain, app_.domain->domain_storage(),
      *this, uid_, [this] {
        BindLocal();
        app_.ProjectValue();
        return persist_();
      });
  ConfigureRoom(*sync_, host);
  if (!BindSupply(*sync_, app_, backing_)) std::abort();
  if (restore) {
    sync_->RegisterNode(app_.ActiveRoom());
    // The saved membership can lag the authority. Ask all known replicas
    // for their retained events, starting with the room's own stream.
    for (auto const& peer : app_.ActiveRoom()->local_state->peers)
      sync_->RequestResume(id, peer->link->endpoint_uid);
  } else {
    sync_->ExpectInitialState(id, host, Counter::kClassId, [this](SharedNode::ptr node) {
      request_.clear();
      app_.SwitchCounter(Counter::ptr{node});
    });
    link_->WatchPeer(host);
    Queue("ready " + host + " " + std::to_string(id.id()));
    app_.UpdateRoom(Status::joining);
  }
}

void Client::Receive(std::string const& from, Bytes const& data) {
  if (from != service_) {
    if (receiver_) receiver_(from, data);
    return;
  }
  if (data.size() > 128) return;
  std::string text(data.begin(), data.end());
  if (text.starts_with("GC2 room ") && !sync_ && !app_.ActiveRoom().is_valid() &&
             text.size() > 46 && text[45] == ' ') {
    auto host = text.substr(9, 36);
    if (!ValidUid(host)) return;
    ae::ObjId::Type id{};
    auto parsed = std::from_chars(text.data() + 46, text.data() + text.size(), id);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || !id) return;
    request_.clear();
    ConnectRoom(host, ae::ObjId{id}, false);
  } else if (request_.starts_with("prepare-leave ") &&
             text == "GC2 prepared " + leave_address_ + " " + std::to_string(leave_intent_)) {
    // Keep the original journal available for retries. Subsequent clicks
    // belong to the new local counter even if the final receipt is delayed.
    app_.SwitchCounter({}, leave_intent_);
    if (!persist_()) std::abort();
    QueueLeave();
  } else if (request_.starts_with("leave ") &&
             text == "GC2 left " + leave_address_ + " " + std::to_string(leave_intent_)) {
    request_.clear();
    sync_.reset();
    auto old = app_.ActiveRoom().id();
    app_.SwitchCounter(app_.counter);
    app_.domain->domain_storage().Remove(old);
    if (!persist_()) std::abort();
  } else if ((text == "GC2 idle" && request_ == "resume") ||
             (text == "GC2 denied" && !request_.empty() && !request_.starts_with("ready ") &&
              !app_.sharing.leave_intent)) {
    auto resume = request_ == "resume";
    request_.clear();
    if (!resume) app_.UpdateRoom(Status::denied);
  }
}
}
