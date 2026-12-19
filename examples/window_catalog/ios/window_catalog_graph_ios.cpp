#include "window_catalog_graph.h"

#include <cstdio>
#include <cstdlib>

#include "apptraverse/distill.h"
#include "window_catalog_list_presenter_mixin.h"
#include "window_catalog_model.h"
#include "window_catalog_menu.h"
#include "window_catalog_presenters_ios.h"
#include "window_catalog_settings_ios.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/object_macros.h"

namespace apptraverse::example::surfaces {

void IosCatalogListPresenter::SubmitListRowSelectionChangedFromUi(
    std::size_t row_index) {
  auto const row_id = RowIdAtUiIndex(row_index);
  if (!row_id) return;
  model_proxy->Invoke(catalog->obj_id, &WindowCatalog::SubmitSelectionByIdFromUi,
                      *row_id);
}

void IosCatalogListPresenter::SubmitListRowActivatedFromUi(
    std::size_t row_index) {
  auto const row_id = RowIdAtUiIndex(row_index);
  if (!row_id) return;
  model_proxy->Invoke(catalog->obj_id, &WindowCatalog::OpenHolderByIdFromUi,
                      *row_id);
}

APPTRAVERSE_REGISTER(IosCatalogWindowPresenter);
APPTRAVERSE_REGISTER(IosCatalogListPresenter);

}  // namespace apptraverse::example::surfaces

namespace apptraverse {

void IosCatalogUiState::BindSettingsEventPrefab() {
  auto const prefabs = LoadApplication<IosCatalogSettingsPrefabs>(
      *domain, kIosCatalogSettingsPrefabsId);
  settings_event_prefab_ = prefabs->set_presented;
}

void IosCatalogUiState::SetSettingsPresentedFromUi(bool presented) {
  if (settings_presented == presented) return;
  auto source = settings_event_prefab_;
  auto loaded = source.Load();
  if (!loaded) {
    WriteFatalStderr("fatal: cannot load WindowCatalog iOS Settings event prefab\n");
    std::abort();
  }
  auto const clone = CloneCanonicalRoot(*domain, *loaded, *domain,
      {.stable_origin = source.id(), .stable_prefab_ids = {source.id()}});
  if (!clone) {
    char diagnostic[128];
    std::snprintf(diagnostic, sizeof(diagnostic),
                  "fatal: cannot clone WindowCatalog iOS Settings event prefab (error=%d)\n",
                  static_cast<int>(clone.error));
    WriteFatalStderr(diagnostic);
    std::abort();
  }
  SetIosCatalogSettingsPresentedEvent::ptr event{clone.root};
  event->presented = presented;
  CommitLocal(std::move(event));
}

void IosCatalogUiState::Apply(SetIosCatalogSettingsPresentedEvent const& event) {
  settings_presented = event.presented;
  NoteMaterializedChange();
}

APPTRAVERSE_REGISTER(IosCatalogUiState);
APPTRAVERSE_REGISTER(SetIosCatalogSettingsPresentedEvent);
APPTRAVERSE_REGISTER(IosCatalogSettingsPrefabs);

void EnsureWindowCatalogGraphRegistration() {
  EnsureCoreObjectRegistration();
  EnsureWindowCatalogNativeMenuModelRegistration();
  EnsureCatalogMenuRegistration();
  ui::ios::EnsureIosUiPresenterRegistration();
  (void)&g_apptraverse_registrar_IosCatalogUiState;
  (void)&g_apptraverse_registrar_SetIosCatalogSettingsPresentedEvent;
  (void)&g_apptraverse_registrar_IosCatalogSettingsPrefabs;
  (void)&example::surfaces::g_apptraverse_registrar_IosCatalogWindowPresenter;
  (void)&example::surfaces::g_apptraverse_registrar_IosCatalogListPresenter;
}

}  // namespace apptraverse
