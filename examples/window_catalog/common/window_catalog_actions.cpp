#include "window_catalog_actions.h"

#include "apptraverse/model_object_proxy.h"
#include "apptraverse/object_macros.h"

namespace apptraverse::example::surfaces {
namespace {

WindowCatalog& LoadedCatalog(WindowCatalog::ptr& catalog) {
  if (!catalog.is_loaded()) {
    catalog.Load();
  }
  return *catalog;
}

}  // namespace

void CatalogAddButton::HandlePushButtonClicked() {
  LoadedCatalog(catalog).AddWindow();
}

bool CatalogOpenButton::enabled() const { catalog.Load(); return catalog->SelectedHolder().is_valid(); }
bool CatalogDeleteButton::enabled() const { catalog.Load(); return catalog->SelectedHolder().is_valid(); }

void CatalogOpenButton::HandlePushButtonClicked() {
  LoadedCatalog(catalog).OpenSelected();
}

void CatalogDeleteButton::HandlePushButtonClicked() {
  LoadedCatalog(catalog).DeleteSelected();
}

APPTRAVERSE_REGISTER(CatalogAddButton);
APPTRAVERSE_REGISTER(CatalogOpenButton);
APPTRAVERSE_REGISTER(CatalogDeleteButton);

void ReportCatalogMainViewportFromMirror(WindowCatalog& mirror_catalog,
                                         ModelObjectProxy* model_proxy) {
  if (model_proxy == nullptr ||
      !mirror_catalog.persisted.main_window.is_valid()) {
    return;
  }
  if (!mirror_catalog.persisted.main_window.is_loaded()) {
    return;
  }
  CatalogWindow const& main = *mirror_catalog.persisted.main_window;
  std::int32_t const width = main.client_width();
  std::int32_t const height = main.client_height();
  if (width <= 0 || height <= 0) {
    return;
  }
  if (width == mirror_catalog.MainClientViewport().width &&
      height == mirror_catalog.MainClientViewport().height) {
    return;
  }
  model_proxy->Invoke(mirror_catalog.obj_id,
                      &WindowCatalog::SubmitMainClientViewportFromUi, width,
                      height, 160);
}

void EnsureCatalogWindowActionRegistration() {
  (void)&g_apptraverse_registrar_CatalogAddButton;
  (void)&g_apptraverse_registrar_CatalogOpenButton;
  (void)&g_apptraverse_registrar_CatalogDeleteButton;
}

}  // namespace apptraverse::example::surfaces
