#include "worker.h"
#include "apptraverse/aether_connection.h"
#include "apptraverse/application_profile.h"
#include "apptraverse/desktop_profile.h"
#include "aether/client.h"
#include "aether/cloud_connections/cloud_subscription.h"
#include "aether/work_cloud_api/client_api/client_api_safe.h"
#include "aether/work_cloud_api/work_server_api/authorized_api.h"

#include <chrono>
#include <csignal>
#include <deque>
#include <fstream>
#include <random>
#include <set>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace guest_counter::service {
namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using RuleMap = std::map<std::string, std::vector<std::string>>;
std::string Text(ae::Uid const& id) { return ae::Format("{}", id); }
ae::Uid Parse(std::string const& id) { return ae::Uid::FromString(ae::UidString{id}); }

ae::Uid RequestId() {
  std::random_device random;
  std::array<std::uint8_t, 16> bytes;
  for (auto& b : bytes) b = static_cast<std::uint8_t>(random());
  bytes[6] = (bytes[6] & 15) | 64;
  bytes[8] = (bytes[8] & 63) | 128;
  return ae::Uid{bytes};
}

struct Recipient {
  std::set<std::string> expected;
  std::set<std::string> actual;
  ae::Uid request{};
  Clock::time_point expiry{};
  unsigned retries{};
  bool checked{};
  bool denied{};
};

struct Binding {
  std::unique_ptr<IConnectionTransport> transport;
  std::set<std::string> peers;
  std::map<std::string, Recipient> rules;
  RuleMap desired;
  std::string uid;
};

class LocalService {
 public:
  bool Connect(std::filesystem::path directory) {
    root = std::move(directory);
    auto path = root / "service";
    if (!std::filesystem::is_directory(path)) return false;
    connection = OpenExistingAetherConnection(path, profile::kApplicationServiceUid,
                                               AetherStreamRouting::CloudRelay);
    if (!connection) return false;
    control = MakeDirectAetherTransport(connection);
    control->NetworkChanged({Reachability::Available, Reachability::Available});
    auto deadline = Clock::now() + 30s;
    while (!control->Ready() && Clock::now() < deadline) {
      control->Service(ReadConnectionTime());
      if (control->Phase() == TransportPhase::Failed) return false;
      std::this_thread::sleep_for(5ms);
    }
    return control->Ready() && control->EndpointId() == profile::kApplicationServiceUid;
  }

  bool StartControl() {
    client = NativeAetherClient(*connection);
    if (!client) return false;
    auto& cloud = client->cloud_connection();
    messages = ae::CloudEventListener{ae::ApiEventSubscriber{[this](ae::ClientApiSafe& api, auto*) {
      return api.send_message_event().Subscribe([this](ae::AeMessage const& message) {
        if (message.data.size() >= 4 && message.data.size() <= 128 && incoming.size() < 256 &&
            std::equal(message.data.begin(), message.data.begin() + 4, kProtocol))
          incoming.push_back(message);
      });
    }}, cloud, ae::RequestPolicy::All{}};
    parents = ae::CloudEventListener{ae::ApiEventSubscriber{[this](ae::ClientApiSafe& api, auto*) {
      return api.by_uid().reply_event().Subscribe([this](ae::Uid id, ae::ServerApiByUidClient::Reply const& reply) {
        if (auto* parent = std::get_if<ae::ServerApiByUidClient::Parent>(&reply)) {
          auto peer = Text(id);
          if (!pending.erase(peer)) return;
          if (Text(parent->uid) == Endpoint({})) verified[peer] = Clock::now() + 60s;
          else rejected.insert(peer);
        }
      });
    }}, cloud, ae::RequestPolicy::All{}};
    events = ae::CloudEventListener{ae::ApiEventSubscriber{[this](ae::ClientApiSafe& api, auto*) {
      return api.work_reply_event().Subscribe([this](ae::WorkReply const& reply) {
        if (auto* result = std::get_if<ae::work_reply::Inbox>(&reply)) ApplyReply(*result);
        if (auto* children = std::get_if<ae::work_reply::NewChildren>(&reply))
          for (auto const& uid : children->uids) registered(Text(uid));
      });
    }}, cloud, ae::RequestPolicy::All{}};
    return true;
  }

  void SetReceiver(IByteLink::Receiver handler) { receiver = std::move(handler); }
  void Service(ConnectionTime time) {
    control->Service(time);
    auto now = Clock::now();
    if (control->Phase() != TransportPhase::Connected) return;
    if (now >= refresh) {
      client->cloud_connection().CallApi(ae::ApiCall{[](auto& api, auto*) {
        api->SetReceiveWindow(0, 60000);
      }}, ae::RequestPolicy::All{});
      refresh = now + 10s;
    }
    for (auto it = incoming.begin(); it != incoming.end();) {
      auto peer = Text(it->uid);
      if (Child(peer)) receiver(peer, it->data);
      else if (!rejected.contains(peer)) {
        ++it;
        continue;
      }
      it = incoming.erase(it);
    }
  }

  void Send(std::string const& peer, Bytes const& bytes) {
    if (control->ConfigureRawService(peer, {}, {})) control->Send(peer, bytes);
  }

  bool Open(std::string const& key) {
    auto& room = rooms[key];
    if (!room.uid.empty()) return true;
    if (!room.transport) {
      auto path = root / key;
      auto link = OpenAetherConnection(path, "Guest Counter room", {}, false, true, {}, Endpoint({}),
          [&room](auto const& peer) { return room.peers.contains(peer); }, AetherStreamRouting::CloudRelay);
      room.transport = MakeDirectAetherTransport(link);
      room.transport->NetworkChanged({Reachability::Available, Reachability::Available});
    }
    room.transport->Service(ReadConnectionTime());
    if (room.transport->Phase() == TransportPhase::Failed) return false;
    if (room.transport->Ready()) room.uid = room.transport->EndpointId();
    return true;
  }

  std::string Endpoint(std::string const& key) const {
    return key.empty() ? control->EndpointId() : rooms.at(key).uid;
  }
  auto Transport(std::string const& key) { return std::move(rooms.at(key).transport); }
  bool Denied(std::string const& key) const {
    auto const& rules = rooms.at(key).rules;
    return std::any_of(rules.begin(), rules.end(), [&](auto const& item) {
      return item.second.denied || rejected.contains(item.first);
    });
  }

  bool SetRoom(std::string const& key, std::vector<std::string> peers, RuleMap rules) {
    auto& room = rooms.at(key);
    if (room.uid.empty()) return false;
    if (room.desired != rules) {
      room.desired = std::move(rules);
      room.rules.clear();
      for (auto const& [target, sources] : room.desired)
        room.rules[target].expected = {sources.begin(), sources.end()};
    }
    bool complete = !room.rules.empty();
    for (auto& [target, rule] : room.rules)
      if (!Child(target) || !Update(target, rule)) complete = false;
    if (complete) room.peers = {peers.begin(), peers.end()};
    return complete;
  }

  std::optional<std::string> Account(std::string const&, std::string const&) {
    return std::string{};
  }
  std::function<void(std::string const&)> registered;

 private:
  bool Child(std::string const& peer) {
    auto now = Clock::now();
    if (peer == Endpoint({}) || !ValidUid(peer) || rejected.contains(peer)) return false;
    if (verified[peer] > now) return true;
    if (pending[peer] <= now) {
      pending[peer] = now + 8s;
      client->cloud_connection().CallApi(ae::ApiCall{[&](auto& api, auto*) {
        api->Client(Parse(peer), ae::SubApi<ae::ServerApiByUid>{[](auto& child) { child->GetParent(); }});
      }});
    }
    return false;
  }

  bool Update(std::string const& target, Recipient& rule) {
    if (rule.denied) return false;
    if (rule.checked && rule.actual == rule.expected) return true;
    auto now = Clock::now();
    if (rule.expiry > now) return false;
    if (!rule.request.empty()) rule.checked = false;
    std::string action = "list";
    ae::Uid source{};
    if (rule.checked) {
      for (auto const& uid : rule.actual)
        if (!rule.expected.contains(uid)) {
          action = "clear";
          source = Parse(uid);
          break;
        }
      if (action == "list") {
        for (auto const& uid : rule.expected)
          if (!rule.actual.contains(uid)) {
            action = "allow";
            source = Parse(uid);
            break;
          }
      }
    }
    rule.request = RequestId();
    // The service queues inbox changes across receivers. Keep the original
    // request alive while it is queued, so a late reply is still usable.
    rule.expiry = now + 35s;
    client->cloud_connection().CallApi(ae::ApiCall{[&](auto& api, auto*) {
      api->Inbox(rule.request, Parse(target), action, source.empty() ? "" : "uid", source, -1);
    }});
    return false;
  }

  void ApplyReply(ae::work_reply::Inbox const& result) {
    for (auto& [key, room] : rooms) {
      auto it = room.rules.find(Text(result.receiver));
      if (it == room.rules.end() || it->second.request.empty() ||
          it->second.request != result.request) continue;
      auto& rule = it->second;
      rule.request = {};
      rule.expiry = {};
      if (result.error == "UNAVAILABLE" && rule.retries < 3) {
        // The write may have reached Æther. Read back the actual rules first.
        rule.checked = false;
        rule.expiry = Clock::now() + (1s * (1u << rule.retries++));
        return;
      }
      rule.denied = !result.error.empty() || Text(result.parent) != Endpoint({});
      rule.actual.clear();
      for (auto const& grant : result.rules) {
        if (grant.scope != "uid") rule.denied = true;
        if (grant.allowed) rule.actual.insert(Text(grant.source));
      }
      rule.checked = true;
      return;
    }
  }

  std::filesystem::path root;
  std::shared_ptr<AetherConnection> connection;
  std::unique_ptr<IConnectionTransport> control;
  ae::Client* client{};
  IByteLink::Receiver receiver;
  std::deque<ae::AeMessage> incoming;
  std::map<std::string, Clock::time_point> verified, pending;
  std::set<std::string> rejected;
  std::map<std::string, Binding> rooms;
  Clock::time_point refresh{};
  ae::CloudEventListener messages, parents, events;
};

std::sig_atomic_t volatile stopped{};
void Stop(int) { stopped = 1; }

bool Lock(std::filesystem::path const& root) {
#ifdef _WIN32
  return CreateFileW((root / "worker.lock").c_str(), GENERIC_WRITE, 0, nullptr,
                     OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr) != INVALID_HANDLE_VALUE;
#else
  auto fd = open((root / "worker.lock").c_str(), O_CREAT | O_RDWR, 0600);
  return fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) == 0;
#endif
}

int Run(std::filesystem::path const& root) {
  if (!Lock(root)) return 1;
  RegisterModel();
  (void)&g_apptraverse_registrar_RoomRoot;
  Worker<LocalService> worker;
  auto& service = worker.Mux();
  if (!service.Connect(root)) return 1;
  auto file = root / "counter.bin";
  Bytes state;
  if (std::filesystem::exists(file)) {
    std::ifstream input(file, std::ios::binary);
    if (!input || !std::filesystem::file_size(file)) return 1;
    state.assign(std::istreambuf_iterator<char>(input), {});
    if (input.bad()) return 1;
  }
  service.registered = [&](auto const& uid) { worker.Registered(uid); };
  if (!worker.Start(state)) return 1;
  std::signal(SIGINT, Stop);
  std::signal(SIGTERM, Stop);
  while (!stopped) {
    if (!worker.Tick()) return 1;
    Bytes next;
    if (!worker.Save(next)) return 1;
    if (next != state) {
      auto temp = root / "counter.tmp";
      std::ofstream output(temp, std::ios::binary | std::ios::trunc);
      output.write(reinterpret_cast<char const*>(next.data()), next.size());
      output.close();
      if (!output) return 1;
      std::error_code error;
      std::filesystem::rename(temp, file, error);
      if (error) return 1;
      state = std::move(next);
    }
    std::this_thread::sleep_for(5ms);
  }
  return 0;
}
}  // namespace
}  // namespace guest_counter::service

int main() {
  auto directory = apptraverse::DesktopProfileDirectory("GuestCounterWorker", apptraverse::DesktopProfileKind::Local);
  if (!directory) return 1;
  return guest_counter::service::Run(*directory / apptraverse::profile::kApplicationServiceUid);
}
