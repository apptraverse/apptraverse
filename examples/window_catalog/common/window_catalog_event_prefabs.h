#ifndef APPTRAVERSE_WINDOW_CATALOG_EVENT_PREFABS_H_
#define APPTRAVERSE_WINDOW_CATALOG_EVENT_PREFABS_H_

#include <cstdio>
#include <cstdlib>

#include "window_catalog_menu.h"

#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_clone.h"

namespace apptraverse {

// Immutable BACKING entry point shared by independently authored platform supplies.
class CatalogEventPrefabs : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::CatalogEventPrefabs",
                          CatalogEventPrefabs, ae::Obj, 0)
 protected:
  CatalogEventPrefabs() = default;
 public:
  explicit CatalogEventPrefabs(ae::ObjProp prop) : Obj{prop} {}

  AddWindowCatalogEntryEvent::ptr add;
  RemoveWindowCatalogEntryEvent::ptr remove;
  SetWindowCatalogSelectionEvent::ptr selection;
  SetWindowCatalogOpenEvent::ptr open;
  SetWindowCatalogOrderEvent::ptr order;
  SetWindowCatalogMainClientViewportEvent::ptr main_viewport;
  SetCatalogChildViewportEvent::ptr child_viewport;
  SetCatalogWindowFullscreenEvent::ptr fullscreen;
  SetWindowCatalogListScrollEvent::ptr list_scroll;

  AE_OBJECT_REFLECT(AE_MMBR(add), AE_MMBR(remove), AE_MMBR(selection),
                   AE_MMBR(open), AE_MMBR(order), AE_MMBR(main_viewport),
                   AE_MMBR(child_viewport), AE_MMBR(fullscreen), AE_MMBR(list_scroll))
  template<class D> void Load(ae::Version<0>, D& d) {
    d(base_, add, remove, selection, open, order, main_viewport,
      child_viewport, fullscreen, list_scroll);
  }
  template<class D> void Save(ae::Version<0>, D& d) const {
    d(base_, add, remove, selection, open, order, main_viewport,
      child_viewport, fullscreen, list_scroll);
  }
};

// The copied lazy handle owns temporary materialization only for this operation.
// Clone keeps BACKING immutable and does not write the file-backed USER store.
template<class T>
ae::ObjPtr<T> CloneCatalogPrefab(ae::Domain& target,
                                ae::ObjPtr<T> const& source) {
  auto prefab = source;
  auto loaded = prefab.Load();
  if (!loaded) {
    WriteFatalStderr("fatal: catalog typed prefab load failed\n");
    std::abort();
  }
  auto result = CloneCanonicalRoot(*loaded->domain, *loaded, target,
      {.stable_origin = source.id()});
  if (!result) {
    char diagnostic[128];
    std::snprintf(diagnostic, sizeof(diagnostic),
        "fatal: catalog typed prefab Clone failed (id=%u, error=%d)\n",
        source.id().id(), static_cast<int>(result.error));
    WriteFatalStderr(diagnostic);
    std::abort();
  }
  return ae::ObjPtr<T>{result.root};
}

template<class T>
ae::ObjPtr<T> CloneCatalogEvent(WindowCatalog& catalog,
    ae::ObjPtr<T> CatalogEventPrefabs::* member) {
  auto prefabs = catalog.event_prefabs;
  auto loaded = prefabs.Load();
  if (!loaded) {
    WriteFatalStderr("fatal: catalog event-prefab bundle load failed\n");
    std::abort();
  }
  return CloneCatalogPrefab(*catalog.domain, (*loaded).*member);
}

}  // namespace apptraverse

#endif  // APPTRAVERSE_WINDOW_CATALOG_EVENT_PREFABS_H_
