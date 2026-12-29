#include "room.h"


namespace guest_counter {
bool ValidUid(std::string_view text) {
  if (text.size() != 36 || text == "00000000-0000-0000-0000-000000000000") return false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    auto c = text[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (c != '-') return false;
    } else if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f')) return false;
  }
  return true;
}


bool BindSupply(SharedSyncRuntime& sync, Application& app, ae::RamDomainStorage const& backing) {
  return sync.BindEventPrefab(app.prefabs.change, backing) &&
         sync.BindEventPrefab(app.prefabs.join, backing) &&
         sync.BindEventPrefab(app.prefabs.leave, backing);
}

void ConfigureRoom(SharedSyncRuntime& sync, std::string const& host) {
  sync.SetMembershipAuthority(host);
  if (!sync.EnableRecoverableDelivery({.interval = std::chrono::microseconds{0}}))
    std::abort();
  // An online member can carry an offline member's stamped operation to a
  // third member. Membership events never take this path.
  sync.SetRelayPolicy([](SharedNode const& node, SharedSyncMessage const& message,
                             std::optional<std::string_view> source) {
    auto root = message.graph.layers.find(message.graph.root_id);
    if (root == message.graph.layers.end() || !root->second ||
        !root->second->contains(Change::kClassId)) return false;
    return !source || std::any_of(node.links.begin(), node.links.end(),
        [&](auto const& link) { return link->endpoint_uid == *source; });
  });
}

void ServiceRoom(SharedSyncRuntime& sync, SharedNode& room, std::uint64_t time,
                 std::uint64_t& next_progress) {
  sync.Service(time);
  if (!sync.failed() && time >= next_progress) {
    // An unchanged marker is already persisted and retried by SharedSync.
    // Replacing it every second makes it a fresh packet on every idle link.
    auto const& state = *room.local_state;
    SharedProgressMarker const* previous = nullptr;
    for (auto const& link : room.links) {
      if (std::none_of(state.peers.begin(), state.peers.end(), [&](auto const& peer) {
            return peer->link.id() == link.id();
          })) {
        previous = state.FindProgress(link->endpoint_uid);
        break;
      }
    }
    bool changed = !previous || previous->members.size() != room.links.size() ||
        (!room.journal.empty() && room.journal.back().order.timestamp_us > previous->through_timestamp_us);
    if (!changed) {
      for (auto const& receipt : previous->received) {
        if (state.ReceivedPrefix(receipt.author_uid) != receipt) {
          changed = true;
          break;
        }
      }
    }
    if (changed && !sync.PublishProgress(room.obj_id)) return;
    if (!room.journal.empty()) sync.CompactConfirmed(room.obj_id);
    next_progress = time + 1000000;
  }
}
}
