#pragma once
#include "replica.h"
#include "aether-miscpp/serialization/binary_archive.h"

#include <charconv>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string_view>
#include <utility>

namespace guest_counter {
namespace service {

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
  // Keep the existing checkpoint layout. This slot stays empty.
  std::map<std::string, std::int64_t> reserved;
  std::map<std::string, std::string> departures;
  std::map<std::string, std::string> registrations;
  AE_REFLECT_MEMBERS(service, sequence, graphs, members, reserved, departures, registrations)
};

inline bool Number(std::string_view value, std::uint64_t& number) {
  auto parsed = std::from_chars(value.data(), value.data() + value.size(), number);
  return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size();
}

template<class Host>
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
    directory_.reserved.clear();
    if constexpr (Host::kOnDemandRooms) {
      for (auto const& [key, graph] : directory_.graphs) dormant_.insert(key);
      for (auto const& [uid, member] : directory_.members)
        if (member.intent || member.detached) dormant_.erase(member.key);
    }
    if (!mux_.StartControl()) return false;
    mux_.SetReceiver([this](auto const& peer, auto const& bytes) { Request(peer, bytes); });
    return true;
  }

  bool Tick() {
    now_ = ReadConnectionTime();
    if (login_) FinishLogin();
    mux_.Service(now_);
    for (auto it = joining_.begin(); it != joining_.end();) {
      auto const& [peer, pending] = *it;
      auto const& [target, deadline] = pending;
      auto valid = mux_.VerifyParticipants(peer, target.empty() ? peer : target,
                                          directory_.registrations);
      if (!valid && now_.monotonic_us < deadline) {
        ++it;
        continue;
      }
      if (valid.value_or(false)) Join(peer, target, {});
      else Reply(peer, "denied");
      it = joining_.erase(it);
    }
    for (auto& [key, graph] : directory_.graphs) {
      if (dormant_.contains(key)) continue;
      if (!mux_.Open(key)) return false;
      auto* room = Replica(key);
      if (room) room->Tick(now_);
      auto confirmed = SetRoom(key);
      if (confirmed && room) Reconcile(key, *room);
      if (mux_.Denied(key)) {
        std::erase_if(directory_.members, [&](auto const& entry) {
          if (entry.second.key != key || entry.second.active) return false;
          Reply(entry.first, "denied");
          return true;
        });
        SetRoom(key);
      }
    }
    return true;
  }

  bool Save(Bytes& state) {
    ae::seri::BinaryArchive archive{ae::seri::BinaryVectorBuffer{state}};
    return archive.Save(directory_).IsOk();
  }

  void Registered(std::string const& uid) {
    if (ValidUid(uid)) directory_.registrations.try_emplace(uid, directory_.service);
  }

  Host& Mux() { return mux_; }
  Room* Replica(std::string const& key) {
    if (!directory_.graphs.contains(key) || mux_.Endpoint(key).empty()) return nullptr;
    auto& room = rooms_[key];
    if (!room) {
      auto transport = mux_.Transport(key);
      if (!transport) return nullptr;
      room = std::make_unique<Room>(std::move(transport), directory_.graphs.at(key));
      room->Tick(now_);
    }
    return room.get();
  }

 private:
  std::vector<std::string> Peers(std::string const& key) const {
    std::vector<std::string> result;
    for (auto const& [peer, member] : directory_.members)
      if (member.key == key && !member.detached) result.push_back(peer);
    return result;
  }

  void Reply(std::string const& peer, std::string const& message) {
    auto wire = kProtocol + message;
    mux_.Send(peer, Bytes(wire.begin(), wire.end()));
  }

  bool SetRoom(std::string const& key) {
    auto peers = Peers(key);
    auto host = mux_.Endpoint(key);
    std::map<std::string, std::vector<std::string>> rules;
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
    // An active member was persisted only after the WORK receipt. On restart
    // reuse the confirmed roster instead of resubmitting every old room.
    auto const restored = !peers.empty() && std::all_of(peers.begin(), peers.end(),
        [&](auto const& uid) { return directory_.members.at(uid).active; }) &&
        std::none_of(directory_.members.begin(), directory_.members.end(),
        [&](auto const& entry) { return entry.second.key == key && entry.second.detached; });
    return mux_.SetRoom(key, std::move(peers), std::move(rules), restored);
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
        next_offer_.erase(peer);
        ready_.erase(peer);
        auto receipt = room.Address() + " " + std::to_string(member.intent);
        directory_.departures[peer] = receipt;
        Reply(peer, "left " + receipt);
        it = directory_.members.erase(it);
        continue;
      }
      if (!member.active || next_offer_.contains(peer)) {
        if (ready_.contains(peer)) {
          if (member.active || room.Admit(peer)) {
            member.active = true;
            ready_.erase(peer);
            next_offer_.erase(peer);
          }
        } else if (now_.monotonic_us >= next_offer_[peer]) {
          Reply(peer, "room " + room.Address());
          next_offer_[peer] = now_.monotonic_us + 1000000;
          // A confirmed inbox already authorizes the peer. Start sending
          // its durable initial graph while the room offer is in flight.
          // Until ready, repeat the offer so a lost first frame is harmless.
          if constexpr (Host::kOnDemandRooms)
            if (!member.active && room.Admit(peer)) member.active = true;
        }
      }
      if (member.active && member.intent && room.Leave(peer, member.through)) {
        member.detached = true;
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
    if (existing != members.end() && (existing->second.intent || existing->second.detached))
      return Reply(peer, "denied");
    if (existing == members.end() && directory_.graphs.size() >= 64) return Reply(peer, "denied");
    auto key = existing == members.end() ? NewRoom() : existing->second.key;
    dormant_.erase(key);
    if (Peers(key).size() >= 64) return Reply(peer, "denied");
    if (!target.empty()) members.try_emplace(target, Member{key});
    members.emplace(peer, Member{key, profile});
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
    if (current != directory_.members.end()) {
      dormant_.erase(current->second.key);
      if (op == "wake" && fields.size() == 1) {
        if (current->second.active) {
          next_offer_.erase(peer);
          if (auto* room = Replica(current->second.key)) room->PeerOnline(peer);
        }
        return;
      }
    }
    if (op == "ready") {
      if (fields.size() != 3 || current == directory_.members.end()) return;
      auto const& member = current->second;
      if (member.detached || member.intent || (member.active && !next_offer_.contains(peer))) return;
      auto* room = Replica(member.key);
      if (room && room->Address() == fields[1] + " " + fields[2]) ready_.insert(peer);
      return;
    }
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
        // A retry can wake a saved room before Open has restored its UID.
        // Let Reconcile send the address once the room is ready and keep
        // retrying it until the client acknowledges it.
        if constexpr (Host::kOnDemandRooms) {
          next_offer_.try_emplace(peer, 0);
        } else if (auto* room = Replica(member.key)) {
          Reply(peer, "room " + room->Address());
        }
      }
      return;
    }
    if (op == "share" && fields.size() == 1) {
      joining_.try_emplace(peer, std::string{}, now_.monotonic_us + 8000000);
      return;
    }
    if (op == "join" && fields.size() == 2) {
      auto const& target = fields[1];
      if (!ValidUid(target) || target == peer || target == directory_.service)
        return Reply(peer, "denied");
      for (auto const& [key, room] : rooms_)
        if (room->Transport().EndpointId() == target) return Reply(peer, "denied");
      joining_.try_emplace(peer, target, now_.monotonic_us + 8000000);
      return;
    }
    if (op == "login" && fields.size() == 2 && fields[1].size() == 64 && !login_) {
      login_.emplace(peer, fields[1]);
      return FinishLogin();
    }
    Reply(peer, op == "resume" ? "idle" : "denied");
  }

  Host mux_;
  Directory directory_;
  std::map<std::string, std::unique_ptr<Room>> rooms_;
  std::set<std::string> ready_;
  std::set<std::string> dormant_;
  std::map<std::string, std::pair<std::string, std::uint64_t>> joining_;
  std::map<std::string, std::uint64_t> next_offer_;
  ConnectionTime now_{};
  std::optional<std::pair<std::string, std::string>> login_;
};
}  // namespace service
}  // namespace guest_counter
