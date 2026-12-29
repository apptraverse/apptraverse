#ifndef APPTRAVERSE_OBJECT_CLONE_H_
#define APPTRAVERSE_OBJECT_CLONE_H_

#include <optional>
#include <set>

#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "aether-objects/obj/domain.h"
#include "aether-objects/obj/idomain_storage.h"
#include "aether-objects/obj/obj.h"
#include "aether-objects/obj/obj_id.h"
#include "aether-objects/obj/obj_ptr.h"

namespace apptraverse {

enum class CloneError {
  kNone = 0,
  kMissingStableOrigin,
  kObjIdConflict,
  kUnsupportedGraph,
  kLoadFailed,
  kPersistFailed,
};

struct CloneOptions {
  ae::ObjId stable_origin{};
  // Caller-confirmed prefab ObjIds: when a copied object has no origin on the
  // source, its clone receives this source ObjId as origin (not the clone root).
  std::set<ae::ObjId> stable_prefab_ids;
  std::optional<ae::ObjId> new_root_id{};
  // Disk persistence tests; false for runtime Add (child-domain live finalize).
  bool persist_layers_to_target_storage{false};
};

struct CloneCanonicalResult {
  ae::ObjPtr<ae::Obj> root{};
  CloneError error{CloneError::kNone};

  ae::ObjId new_root_id() const { return root.is_valid() ? root.id() : ae::ObjId{}; }

  explicit operator bool() const { return error == CloneError::kNone; }
};

// source_root must be the canonical local object registered in source.
// Copies canonical in-memory state of source_root and copy-closure (including
// unloaded ObjPtr referents discovered via DomainGraph clone reference visitor)
// into target under new ObjIds. The explicit root is always copied. Ancestor
// and immutable shared references are retained; source-local mutable references
// are copied, including unloaded referents and cycles. Persisted object scopes
// retain the same partition on cold reload. Disk writes require persist=true.
// Caller must BeginSaveSession on DirectoryDomainStorage USER before call when
// persisting to disk USER.
CloneCanonicalResult CloneCanonicalRoot(ae::Domain& source, ae::Obj& source_root,
                                      ae::Domain& target,
                                      CloneOptions const& options);

// Instantiate an authored event in the same domain. The instance retains the
// stable supply origin, including when the prefab was initially unloaded.
template <class T>
ae::ObjPtr<T> CloneEventPrefab(ae::ObjPtr<T> const& prefab) {
  auto source = prefab.Load();
  if (!source || !source->object_scope().is_constant) return {};
  auto& domain = *source->domain;
  auto copy = CloneCanonicalRoot(domain, *source, domain,
      {.stable_origin = prefab.id(), .stable_prefab_ids = {prefab.id()}});
  if (!copy) return {};
  return ae::ObjPtr<T>{copy.root};
}

// Remaps mutable copy-closure ObjIds from captured scratch, re-serializes, and
// injects layered objects into persistent storage under base_id.
template <typename ConcreteNode>
bool InjectRemappedHistoricalBaseSnapshot(
    ConcreteNode& owner, ae::ObjId base_id,
    ae::RamDomainStorage const& captured_scratch,
    ae::IDomainStorage& persistent_storage);

}  // namespace apptraverse

#include "apptraverse/object_clone_hydrate.inl"

#endif  // APPTRAVERSE_OBJECT_CLONE_H_
