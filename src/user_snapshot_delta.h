#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "aether-miscpp/reflect/reflect.h"
#include "aether-objects/domain_storage/ram_domain_storage.h"

namespace apptraverse::user_snapshot_internal {

using ScopeFields = std::array<std::uint32_t, 3>;

struct Delta {
  // A null object here is a native removal marker. Physical absence is
  // represented by removed_objects, so it can still fall through to BACKING.
  ae::RamDomainStorage::ObjClassData changed;
  std::vector<ae::ObjId> removed_objects;
  std::map<ae::ObjId, std::vector<std::uint32_t>> removed_classes;
  std::map<ae::ObjId, std::map<std::uint32_t, std::vector<std::uint8_t>>>
      removed_versions;
  std::map<ae::ObjId, ScopeFields> changed_scopes;
  std::vector<ae::ObjId> removed_scopes;

  AE_REFLECT_MEMBERS(changed, removed_objects, removed_classes,
                     removed_versions, changed_scopes, removed_scopes)
};

inline Delta BuildDelta(ae::RamDomainStorage const& before,
                        ae::RamDomainStorage const& after) {
  Delta delta;
  for (auto const& entry : before.state) {
    if (!after.state.contains(entry.first)) delta.removed_objects.push_back(entry.first);
  }
  for (auto const& [id, object] : after.state) {
    auto const previous = before.state.find(id);
    if (previous == before.state.end() || !previous->second || !object) {
      if (previous == before.state.end() || previous->second != object) {
        delta.changed.emplace(id, object);
      }
      continue;
    }

    auto const& old_classes = *previous->second;
    for (auto const& [class_id, versions] : old_classes) {
      if (!object->contains(class_id)) {
        delta.removed_classes[id].push_back(class_id);
      }
    }
    ae::RamDomainStorage::ClassData changed_classes;
    for (auto const& [class_id, versions] : *object) {
      auto const old_class = old_classes.find(class_id);
      if (old_class == old_classes.end()) {
        changed_classes.emplace(class_id, versions);
        continue;
      }
      auto const& old_versions = old_class->second;
      for (auto const& old_layer : old_versions) {
        if (!versions.contains(old_layer.first)) {
          delta.removed_versions[id][class_id].push_back(old_layer.first);
        }
      }
      for (auto const& [version, bytes] : versions) {
        auto const old_layer = old_versions.find(version);
        if (old_layer == old_versions.end() || old_layer->second != bytes) {
          changed_classes[class_id].emplace(version, bytes);
        }
      }
    }
    if (!changed_classes.empty()) {
      delta.changed.emplace(id, std::move(changed_classes));
    }
  }

  for (auto const& entry : before.object_scopes) {
    if (!after.object_scopes.contains(entry.first)) delta.removed_scopes.push_back(entry.first);
  }
  for (auto const& [id, scope] : after.object_scopes) {
    auto const previous = before.object_scopes.find(id);
    if (previous == before.object_scopes.end() || previous->second != scope) {
      delta.changed_scopes.emplace(id, ScopeFields{
          scope.root_id.id(), scope.parent_root_id.id(),
          scope.is_constant ? 1U : 0U});
    }
  }
  return delta;
}

// Apply to a private candidate so a bad removal record cannot partly replace
// an already loaded USER state.
inline bool ApplyDelta(Delta const& delta, ae::RamDomainStorage& storage) {
  for (auto const& id : delta.removed_objects) {
    if (storage.state.erase(id) == 0) return false;
  }
  for (auto const& [id, classes] : delta.removed_classes) {
    auto object = storage.state.find(id);
    if (object == storage.state.end() || !object->second) return false;
    for (auto class_id : classes) {
      if (object->second->erase(class_id) == 0) return false;
    }
  }
  for (auto const& [id, classes] : delta.removed_versions) {
    auto object = storage.state.find(id);
    if (object == storage.state.end() || !object->second) return false;
    for (auto const& [class_id, versions] : classes) {
      auto target = object->second->find(class_id);
      if (target == object->second->end()) return false;
      for (auto version : versions) {
        if (target->second.erase(version) == 0) return false;
      }
    }
  }
  for (auto const& [id, classes] : delta.changed) {
    auto& object = storage.state[id];
    if (!classes) {
      object.reset();
      continue;
    }
    if (!object) object.emplace();
    for (auto const& [class_id, versions] : *classes) {
      auto& target = (*object)[class_id];
      for (auto const& [version, bytes] : versions) {
        target.insert_or_assign(version, bytes);
      }
    }
  }

  for (auto const& id : delta.removed_scopes) {
    if (storage.object_scopes.erase(id) == 0) return false;
  }
  for (auto const& [id, scope] : delta.changed_scopes) {
    if (scope[2] > 1) return false;
    storage.object_scopes.insert_or_assign(id, ae::ObjectScope{
        ae::ObjId{scope[0]}, ae::ObjId{scope[1]}, scope[2] != 0});
  }
  return true;
}

}  // namespace apptraverse::user_snapshot_internal
