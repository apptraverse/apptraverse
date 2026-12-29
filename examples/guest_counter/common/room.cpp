#include "room.h"

#ifndef GUEST_COUNTER_IPC_ONLY
#include "apptraverse/aether_connection.h"
#endif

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

#ifndef GUEST_COUNTER_IPC_ONLY
std::unique_ptr<IConnectionTransport> Relay(std::filesystem::path const& path,
                                            std::string const& parent) {
  auto connection = OpenAetherConnection(path, "Guest Counter", {}, false, true, {},
                                         parent, {}, AetherStreamRouting::CloudRelay);
  return MakeDirectAetherTransport(std::move(connection));
}
#endif

bool BindSupply(SharedSyncRuntime& sync, Application& app, ae::RamDomainStorage const& backing) {
  return sync.BindEventPrefab(app.prefabs.change, backing) &&
         sync.BindEventPrefab(app.prefabs.join, backing) &&
         sync.BindEventPrefab(app.prefabs.leave, backing);
}

void ConfigureRoom(SharedSyncRuntime& sync, std::string const& host) {
  sync.SetMembershipAuthority(host);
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
    if (sync.PublishProgress(room.obj_id)) sync.CompactConfirmed(room.obj_id);
    next_progress = time + 1000000;
  }
}
}
