#include "replica.h"
#include "aether-miscpp/serialization/binary_archive.h"
#include "apptraverse/managed_ipc.h"

#include <charconv>
#include <cstdio>
#include <map>
#include <optional>
#include <sstream>
#include <string_view>
#include <utility>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace guest_counter {
namespace ipc = apptraverse::managed;
namespace {

struct Member {
  std::string key;
  std::string profile;
  std::uint64_t intent{};
  std::uint64_t through{};
  bool active{};
  bool detached{};
  AE_REFLECT_MEMBERS(key, profile, intent, through, active, detached)
};

struct Directory {
  std::string service;
  std::uint64_t sequence{};
  std::map<std::string, Bytes> graphs;
  std::map<std::string, Member> members;
  std::map<std::string, std::int64_t> invites;
  std::map<std::string, std::string> departures;
  std::map<std::string, std::string> registrations;
  AE_REFLECT_MEMBERS(service, sequence, graphs, members, invites, departures, registrations)
};

bool Number(std::string_view value, std::uint64_t& number) {
  auto parsed = std::from_chars(value.data(), value.data() + value.size(), number);
  return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size();
}

class Worker {
 public:
  bool Start(Bytes& state) {
    auto endpoint = mux_.Endpoint({});
    if (!state.empty()) {
      ae::seri::BinaryArchive archive{ae::seri::BinaryVectorBuffer{state}};
      if (archive.Load(directory_).IsErr() || archive.buffer().read_position() != state.size() ||
          directory_.service != endpoint) return false;
    }
    directory_.service = endpoint;
    control_ = mux_.Adapters({}).transport;
    if (!control_) return false;
    control_->SetReceiver([this](auto const& peer, auto const& bytes) { Request(peer, bytes); });
    return true;
  }

  bool Exchange(ipc::Command& command, std::FILE& output) {
    auto initial = command.operation == ipc::Operation::Initialize;
    if (initial && !Start(command.data.bytes)) return false;
    now_ = ReadConnectionTime();
    std::erase_if(directory_.invites, [&](auto const& invite) {
      return invite.second <= now_.utc_us;
    });
    if (login_) FinishLogin();
    if (command.operation == ipc::Operation::AetherEvent) {
      auto const& event = command.event;
      if (event.actor == directory_.service && event.id == 0 && event.name == "child" &&
          ipc::ValidUid(event.result))
        directory_.registrations.try_emplace(event.result, event.actor);
    }
    if (command.operation == ipc::Operation::Deliver) {
      bool delivered = false;
      auto channel = mux_.Open(command.channel);
      if (!channel || !channel->Submit(std::move(command.data), [&](bool ok) { delivered = ok; }))
        return false;
      if (command.channel.empty()) {
        control_->Service(now_);
      } else {
        auto* room = Replica(command.channel);
        if (!room) return false;
        room->Transport().Service(now_);
      }
      if (!delivered) return false;
    }
    for (auto& [key, graph] : directory_.graphs) {
      if (!mux_.Open(key)) return false;
      auto* room = Replica(key);
      if (room) room->Tick(now_);
      auto confirmed = SetRoom(key);
      if (confirmed && room) Reconcile(key, *room);
      if (mux_.Status(key) == ipc::BindingStatus::Denied) {
        std::erase_if(directory_.members, [&](auto const& entry) {
          if (entry.second.key != key || entry.second.active) return false;
          Reply(entry.first, "denied");
          return true;
        });
        SetRoom(key);
      }
    }
    Bytes state;
    ae::seri::BinaryArchive archive{ae::seri::BinaryVectorBuffer{state}};
    return archive.Save(directory_).IsOk() && mux_.WriteCheckpoint(output, initial, state);
  }

  ipc::IpcMultiplexer& Mux() { return mux_; }

 private:
  Room* Replica(std::string const& key) {
    if (!directory_.graphs.contains(key) || mux_.Endpoint(key).empty()) return nullptr;
    auto& room = rooms_[key];
    if (!room) {
      auto transport = mux_.Adapters(key).transport;
      if (!transport) return nullptr;
      room = std::make_unique<Room>(std::move(transport), directory_.graphs.at(key));
      room->Tick(now_);
    }
    return room.get();
  }

  std::vector<std::string> Peers(std::string const& key) const {
    std::vector<std::string> result;
    for (auto const& [peer, member] : directory_.members)
      if (member.key == key && !member.detached) result.push_back(peer);
    return result;
  }

  void Reply(std::string const& peer, std::string const& message) {
    auto wire = kProtocol + message;
    control_->Send(peer, Bytes(wire.begin(), wire.end()));
  }

  bool SetRoom(std::string const& key) {
    auto peers = Peers(key);
    auto host = mux_.Endpoint(key);
    ipc::InboxRules rules;
    if (!host.empty()) {
      rules[host] = peers;
      for (auto const& peer : peers) {
        auto& senders = rules[peer];
        senders.push_back(host);
        for (auto const& other : peers)
          if (other != peer) senders.push_back(other);
      }
      // A former member gets an empty inbox rule set. The application
      // service itself has implicit parent access.
      for (auto const& [peer, member] : directory_.members)
        if (member.key == key && member.detached) rules[peer] = {};
    }
    return mux_.SetRoom(key, std::move(peers), std::move(rules));
  }

  void Reconcile(std::string const& key, Room& room) {
    for (auto it = directory_.members.begin(); it != directory_.members.end();) {
      auto const& peer = it->first;
      auto& member = it->second;
      if (member.key != key) {
        ++it;
        continue;
      }
      if (member.detached) {
        auto receipt = room.Address() + " " + std::to_string(member.intent);
        directory_.departures[peer] = receipt;
        Reply(peer, "left " + receipt);
        it = directory_.members.erase(it);
        continue;
      }
      if (!member.active && room.Admit(peer)) {
        member.active = true;
        Reply(peer, "room " + room.Address());
      }
      if (member.active && member.intent && room.Leave(peer, member.through)) {
        member.detached = true;
        directory_.invites.erase(peer);
        SetRoom(key);
      }
      ++it;
    }
  }

  std::string NewRoom() {
    // The host scopes channel keys to the placement. Never reuse a key.
    char key[37]{};
    std::snprintf(key, sizeof(key), "00000000-0000-4000-8000-%012llx",
                  static_cast<unsigned long long>(++directory_.sequence));
    directory_.graphs.emplace(key, Bytes{});
    return key;
  }

  void Join(std::string const& peer, std::string const& target, std::string const& profile) {
    auto& members = directory_.members;
    if (members.contains(peer)) return;
    auto existing = members.find(target);
    if (existing != members.end() && existing->second.intent) return Reply(peer, "denied");
    if (existing == members.end() && directory_.graphs.size() >= 64) return Reply(peer, "denied");
    auto key = existing == members.end() ? NewRoom() : existing->second.key;
    if (Peers(key).size() >= 64) return Reply(peer, "denied");
    if (!target.empty()) members.try_emplace(target, Member{key});
    members.emplace(peer, Member{key, profile});
    directory_.invites.erase(peer);
    directory_.invites.erase(target);
  }

  void FinishLogin() {
    auto const& [peer, token] = *login_;
    auto profile = mux_.Account(peer, token);
    if (!profile) return;
    if (profile->empty()) {
      Reply(peer, "denied");
    } else {
      auto match = std::find_if(directory_.members.begin(), directory_.members.end(),
          [&](auto const& member) { return member.second.profile == *profile && !member.second.intent; });
      Join(peer, match == directory_.members.end() ? std::string{} : match->first, *profile);
    }
    login_.reset();
  }

  void Request(std::string const& peer, Bytes const& data) {
    if (!ValidUid(peer) || data.size() > 128) return;
    std::string wire(data.begin(), data.end());
    if (!wire.starts_with(kProtocol)) return;
    std::istringstream input{wire.substr(4)};
    std::vector<std::string> fields;
    for (std::string item; input >> item;) fields.push_back(item);
    if (fields.empty()) return;
    auto const& op = fields[0];
    auto current = directory_.members.find(peer);
    if (op == "prepare-leave" || op == "leave") {
      bool prepare = op == "prepare-leave";
      std::uint64_t intent{}, through{};
      if (fields.size() != (prepare ? 4 : 5) || !Number(fields.back(), intent) || !intent ||
          (!prepare && !Number(fields[3], through))) return Reply(peer, "denied");
      auto address = fields[1] + " " + fields[2];
      auto receipt = address + " " + fields.back();
      if (auto last = directory_.departures.find(peer);
          last != directory_.departures.end() && last->second == receipt)
        return Reply(peer, "left " + receipt);
      if (current == directory_.members.end() || !current->second.active)
        return Reply(peer, "denied");
      auto& member = current->second;
      auto* room = Replica(member.key);
      if (!room || room->Address() != address) return Reply(peer, "denied");
      if (prepare) return Reply(peer, "prepared " + receipt);
      if (member.intent && member.intent != intent) return Reply(peer, "denied");
      member.intent = intent;
      member.through = std::max(member.through, through);
      return;
    }
    if (current != directory_.members.end()) {
      auto& member = current->second;
      if (member.active && !member.intent) {
        auto* room = Replica(member.key);
        if (room) Reply(peer, "room " + room->Address());
      }
      return;
    }
    if (op == "share" && fields.size() == 1) {
      directory_.invites[peer] = now_.utc_us + 300000000;
      return Reply(peer, "shared");
    }
    if (op == "join" && fields.size() == 2 && fields[1] != peer &&
        directory_.invites.contains(fields[1])) return Join(peer, fields[1], {});
    if (op == "login" && fields.size() == 2 && fields[1].size() == 64 && !login_) {
      login_.emplace(peer, fields[1]);
      return FinishLogin();
    }
    Reply(peer, "denied");
  }

  ipc::IpcMultiplexer mux_;
  Directory directory_;
  std::unique_ptr<IConnectionTransport> control_;
  std::map<std::string, std::unique_ptr<Room>> rooms_;
  ConnectionTime now_{};
  std::optional<std::pair<std::string, std::string>> login_;
};
}  // namespace
}  // namespace guest_counter

int main() {
  namespace ipc = apptraverse::managed;
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
  auto* output = _fdopen(_dup(_fileno(stdout)), "wb");
  if (!output || _dup2(_fileno(stderr), _fileno(stdout)) < 0) return 1;
#else
  auto* output = fdopen(dup(STDOUT_FILENO), "wb");
  if (!output || dup2(STDERR_FILENO, STDOUT_FILENO) < 0) return 1;
#endif
  guest_counter::RegisterModel();
  (void)&guest_counter::g_apptraverse_registrar_RoomRoot;
  guest_counter::Worker worker;
  ipc::Command command;
  std::uint64_t revision = 1;
  while (worker.Mux().Read(*stdin, command) == ipc::ReadResult::Command) {
    if (!worker.Exchange(command, *output) || !ipc::ReadCommit(*stdin, revision++)) return 1;
    if (command.operation == ipc::Operation::Stop) return 0;
  }
  return 1;
}
