#include "window_catalog_model.h"
#include "window_catalog_event_prefabs.h"

namespace apptraverse {

APPTRAVERSE_REGISTER(WindowCatalog);
APPTRAVERSE_REGISTER(CatalogPresentationState);
APPTRAVERSE_REGISTER(WindowHolder);
APPTRAVERSE_REGISTER(CatalogWindow);
APPTRAVERSE_REGISTER(CatalogListContainer);
APPTRAVERSE_REGISTER(CatalogEventPrefabs);

void TouchWindowCatalogCoreRegistration() {
  (void)&g_apptraverse_registrar_WindowCatalog;
  (void)&g_apptraverse_registrar_CatalogPresentationState;
  (void)&g_apptraverse_registrar_WindowHolder;
  (void)&g_apptraverse_registrar_CatalogWindow;
  (void)&g_apptraverse_registrar_CatalogListContainer;
  (void)&g_apptraverse_registrar_CatalogEventPrefabs;
}

}  // namespace apptraverse
