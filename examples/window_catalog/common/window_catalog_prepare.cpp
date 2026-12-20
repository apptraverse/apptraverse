#include "window_catalog_prepare.h"

#include "window_catalog_model.h"
#include "window_catalog_ids.h"
#include "apptraverse/noninteractive_crt.h"

#include "apptraverse/ui/ui_presented_window_lifecycle.h"

namespace apptraverse {

bool ValidateWindowCatalogPersistedPartitions(ae::RamDomainStorage const& user,
                                               ae::RamDomainStorage const& local) {
  auto has_layer = [](ae::RamDomainStorage const& partition, ae::ObjId id, std::uint32_t type) {
    if (partition.state.empty() && partition.object_scopes.empty()) return true;
    auto const found = partition.state.find(id);
    if (found == partition.state.end() || !found->second) return false;
    auto const layer = found->second->find(type);
    // These application-owned roots have exactly the current native S0 layer.
    // Never let the supply fill v0 beside persisted future prototype versions.
    return layer != found->second->end() && layer->second.size() == 1 &&
           layer->second.contains(0);
  };
  if (!has_layer(user, ae::ObjId{window_catalog_demo::ToObjId(window_catalog_demo::ObjId::Catalog)},
                 WindowCatalog::kClassId)) {
    WriteFatalStderr("fatal: unsupported WindowCatalog USER prototype partition; preserve it and use a fresh isolated S0 profile\n");
    return false;
  }
  if (!has_layer(local, ae::ObjId{window_catalog_demo::ToObjId(window_catalog_demo::ObjId::PresentationState)},
                 CatalogPresentationState::kClassId)) {
    WriteFatalStderr("fatal: unsupported WindowCatalog LOCAL prototype partition; preserve it and use a fresh isolated S0 profile\n");
    return false;
  }
  return true;
}


void PrepareWindowCatalogForRun(WindowCatalog& catalog) {
  catalog.PresentationState();
  catalog.persisted.device_state.Load();
  ui::LoadPresentedWindow(catalog.persisted.main_window);
  catalog.persisted.list.Load();
  catalog.persisted.locale.Load();
  auto& chrome_presenters = catalog.persisted.presenters;
  chrome_presenters.list_presenter.Load();
  chrome_presenters.add_button_presenter.Load();
  chrome_presenters.open_button_presenter.Load();
  chrome_presenters.delete_button_presenter.Load();
  if (chrome_presenters.language_button_presenter.id().is_valid())
    chrome_presenters.language_button_presenter.Load();
  auto& chrome_buttons = catalog.persisted.buttons;
  chrome_buttons.add_button.Load();
  chrome_buttons.open_button.Load();
  chrome_buttons.delete_button.Load();
  if (chrome_buttons.language_button.id().is_valid()) chrome_buttons.language_button.Load();
  auto& localized_texts = catalog.persisted.texts;
  localized_texts.label_add.Load();
  localized_texts.label_open.Load();
  localized_texts.label_delete.Load();
  if (localized_texts.label_language.id().is_valid()) localized_texts.label_language.Load();
  localized_texts.window_title_prefix.Load();
  localized_texts.list_row_title_format.Load();
  localized_texts.list_row_title_closed_suffix.Load();
  localized_texts.label_close.Load();
  int const language = catalog.persisted.locale->language_index();
  catalog.MaterializeCatalogStrings(language);
  catalog.RefreshChromeButtonEnabledState();
  RestoreLoadedCatalogWindows(catalog);
  catalog.EnableLocalWindowLifecycle();
}

}  // namespace apptraverse
