#include "window_catalog_model.h"
#include "window_catalog_menu.h"

namespace apptraverse {

APPTRAVERSE_REGISTER(AddWindowCatalogEntryEvent);
APPTRAVERSE_REGISTER(RemoveWindowCatalogEntryEvent);
APPTRAVERSE_REGISTER(SetWindowCatalogSelectionEvent);
APPTRAVERSE_REGISTER(SetWindowCatalogOpenEvent);
APPTRAVERSE_REGISTER(SetWindowCatalogOrderEvent);
APPTRAVERSE_REGISTER(SetWindowCatalogMainClientViewportEvent);
APPTRAVERSE_REGISTER(SetCatalogChildViewportEvent);
APPTRAVERSE_REGISTER(SetCatalogWindowFullscreenEvent);
APPTRAVERSE_REGISTER(SetWindowCatalogListScrollEvent);

void TouchCatalogFullscreenEventRegistration() {
  (void)&g_apptraverse_registrar_SetCatalogWindowFullscreenEvent;
}

void TouchWindowCatalogEventsRegistration() {
  (void)&g_apptraverse_registrar_AddWindowCatalogEntryEvent;
  (void)&g_apptraverse_registrar_RemoveWindowCatalogEntryEvent;
  (void)&g_apptraverse_registrar_SetWindowCatalogSelectionEvent;
  (void)&g_apptraverse_registrar_SetWindowCatalogOpenEvent;
  (void)&g_apptraverse_registrar_SetWindowCatalogOrderEvent;
  (void)&g_apptraverse_registrar_SetWindowCatalogMainClientViewportEvent;
  (void)&g_apptraverse_registrar_SetCatalogChildViewportEvent;
  (void)&g_apptraverse_registrar_SetWindowCatalogListScrollEvent;
  TouchCatalogFullscreenEventRegistration();
}

}  // namespace apptraverse
