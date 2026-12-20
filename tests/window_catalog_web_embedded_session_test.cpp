#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <random>
#include <sstream>
#include <iostream>

#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "aether-objects/obj/domain.h"

#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/distill.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/overlay_domain_storage.h"

#include "embedded_distilled_window_catalog_web_supply.h"
#include "window_catalog_graph_web.h"
#include "window_catalog_ids.h"
#include "window_catalog_list_row_text.h"
#include "window_catalog_model.h"
#include "window_catalog_menu.h"
#include "apptraverse/client_local_state.h"
#include "window_catalog_prepare.h"
#include "window_catalog_supply_constant_ids.h"

namespace apptraverse::test {
namespace {

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::cerr << "CHECK failed: " #cond << " at " << __FILE__ << ":"       \
                << __LINE__ << '\n';                                         \
      std::exit(1);                                                          \
    }                                                                        \
  } while (false)

ae::ObjId const kCatalogId{
    window_catalog_demo::ToObjId(window_catalog_demo::ObjId::Catalog)};

WindowHolder* AsHolder(ui::UiListRow::ptr const& row) {
  return static_cast<WindowHolder*>(row.operator->());
}

std::string NewProfileId() {
  std::random_device random;
  std::ostringstream id;
  id << std::hex << std::setfill('0');
  for (int i = 0; i != 4; ++i) id << std::setw(8) << random();
  return id.str();
}

std::filesystem::path TestDir(char const* name) {
  auto const dir =
      std::filesystem::temp_directory_path() / "apptraverse_test" / (std::string{name} + "_" + NewProfileId());
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  return dir;
}

void ShutdownSaveCatalog(WindowCatalog& catalog,
                         ae::RamDomainStorage const& user_storage,
                         ae::RamDomainStorage const& local_storage,
                         std::filesystem::path const& profile) {
  SaveWindowCatalogPersistentSnapshot(catalog);
  CHECK(SaveUserStorageFile(user_storage, profile));
  CHECK(SaveUserStorageFile(local_storage, profile / "local"));
  CHECK(std::filesystem::file_size(profile / "user.bin") > 0);
  CHECK(std::distance(std::filesystem::directory_iterator(profile),
                      std::filesystem::directory_iterator{}) == 2);
}

void ExpectNoLocalizationSupplyBodiesInUser(
    WindowCatalog const& catalog, OverlayDomainStorage const& overlay,
    ae::RamDomainStorage const& user) {
  for (auto const& id : CollectWindowCatalogSupplyConstantIds(catalog)) {
    CHECK(overlay.IsSupplyConstant(id));
    CHECK(user.state.count(id) == 0);
  }
}

void ExpectEmbeddedBackingIntegrityAfterLoad(WindowCatalog const& catalog) {
  CHECK(catalog.persisted.texts.label_close.is_valid());
  CHECK(catalog.persisted.main_window.is_valid());
  CHECK(catalog.persisted.list.is_valid());
  CHECK(catalog.persisted.locale.is_valid());
  CHECK(catalog.base.id().is_valid());
}

void MutateCatalogSession(WindowCatalog& catalog) {
  catalog.AddWindow();
  catalog.AddWindow();
  catalog.persisted.list.Load();
  CHECK(catalog.persisted.list->rows.size() == 2);
  WindowHolder* holder0 = AsHolder(catalog.persisted.list->rows[0]);
  WindowHolder* holder1 = AsHolder(catalog.persisted.list->rows[1]);
  catalog.OpenHolderWindow(*holder0);
  catalog.OpenHolderWindow(*holder1);
  catalog.CloseHolderWindow(*holder0);
  catalog.SelectHolder(WindowHolder::ptr::MakeFromThis(holder1));
  catalog.persisted.locale.Load();
  catalog.persisted.locale->SubmitLanguageIndexFromUi(1);
  catalog.MaterializeCatalogStrings(1);
  catalog.persisted.locale->SubmitLanguageIndexFromUi(0);
  catalog.MaterializeCatalogStrings(0);
  CHECK(catalog.persisted.locale->language_index() == 0);
}

void TestWebMenuLanguageStaysInLocalPartition() {
  ae::RamDomainStorage backing, user, local;
  InstallEmbeddedDistilledBacking(backing,
      embedded_distilled::window_catalog_web::kEmbeddedGraph);
  ClientLocalDomainStorage routed{user, local, backing,
      CollectClientLocalRoots(backing)};
  OverlayDomainStorage overlay{routed, backing, EmbeddedSupplyConstantIdSet(
      embedded_distilled::window_catalog_web::kEmbeddedGraph)};
  ae::Domain domain{overlay};
  auto catalog = LoadApplication<WindowCatalog>(domain, kCatalogId);
  PrepareWindowCatalogForRun(*catalog);
  PrepareCatalogMenuForRun(*catalog);
  catalog->AddWindow();
  SaveWindowCatalogPersistentSnapshot(*catalog);
  auto const portable_before = user.state;
  auto const scope_before = user.object_scopes;
  auto const local_before = local.state;
  auto& state = static_cast<CatalogUiState&>(*catalog->persisted.device_state);
  bool executed = false;
  for (unsigned group = 0; group < state.menu->groups.size(); ++group)
    for (unsigned item = 0; item < state.menu->groups[group].items.size(); ++item) {
      auto const& command = state.menu->groups[group].items[item];
      if (command.action == CatalogMenuAction::kLanguage && command.value == 1) {
        state.ExecuteMenuCommand(group, item);
        executed = true;
      }
    }
  CHECK(executed);
  CHECK(catalog->persisted.locale->language_index() == 1);
  SaveWindowCatalogPersistentSnapshot(*catalog);
  CHECK(user.state.count(catalog->persisted.locale.id()) == 0);
  CHECK(local.state.count(catalog->persisted.locale.id()) != 0);
  for (auto id : EmbeddedSupplyConstantIdSet(
           embedded_distilled::window_catalog_web::kEmbeddedGraph)) {
    CHECK(user.state.count(id) == 0);
    CHECK(local.state.count(id) == 0);
  }
  if (user.state != portable_before) {
    for (auto const& [id, layers] : user.state) {
      auto old = portable_before.find(id);
      if (old != portable_before.end() && old->second == layers) continue;
      std::cerr << "USER_DIFF id=" << id.id() << " classes=";
      if (layers) for (auto const& [cls, versions] : *layers) {
        std::cerr << cls << ':';
        for (auto const& [version, data] : versions) std::cerr << unsigned(version) << '/' << data.size() << ',';
      }
      std::cerr << '\n';
    }
  }
  CHECK(user.state == portable_before);
  CHECK(user.object_scopes == scope_before);
  CHECK(local.state != local_before);
}

void TestWebEmbeddedBackingUserColdLoadWithoutNormalize() {
  ae::RamDomainStorage backing;
  InstallEmbeddedDistilledBacking(
      backing, embedded_distilled::window_catalog_web::kEmbeddedGraph);
  ae::RamDomainStorage::ObjClassData const backing_snapshot = backing.state;

  auto const user_dir = TestDir("window_catalog_web_embedded_session");
  ae::RamDomainStorage user_storage, local_storage;
  ClientLocalDomainStorage routed{user_storage, local_storage, backing, CollectClientLocalRoots(backing)};
  OverlayDomainStorage overlay{
      routed, backing,
      EmbeddedSupplyConstantIdSet(
          embedded_distilled::window_catalog_web::kEmbeddedGraph)};

  ae::ObjId holder0_id;
  ae::ObjId holder1_id;
  ae::ObjId open_window_id;
  ae::ObjId catalog_base_id;

  {
    ae::Domain domain{overlay};
    auto catalog = LoadApplication<WindowCatalog>(domain, kCatalogId);
    CHECK(std::filesystem::is_empty(user_dir));
    ExpectEmbeddedBackingIntegrityAfterLoad(*catalog);
    catalog_base_id = catalog->base.id();
    PrepareWindowCatalogForRun(*catalog);
    MutateCatalogSession(*catalog);
    catalog->persisted.list.Load();
    holder0_id = AsHolder(catalog->persisted.list->rows[0])->obj_id;
    holder1_id = AsHolder(catalog->persisted.list->rows[1])->obj_id;
    open_window_id = AsHolder(catalog->persisted.list->rows[1])->window.id();
    // The Web presenter owns the in-page Close control for every window,
    // independent of which window is currently active.
    auto& close = *AsHolder(catalog->persisted.list->rows[1])
                       ->window->close_button_presenter;
    CHECK(close.EnabledForPresentation());
    catalog->ActivateWindow(catalog->persisted.main_window);
    CHECK(close.EnabledForPresentation());
    catalog->ActivateWindow(AsHolder(catalog->persisted.list->rows[1])->window);
    CHECK(close.EnabledForPresentation());
    CHECK(std::filesystem::is_empty(user_dir));
    ShutdownSaveCatalog(*catalog, user_storage, local_storage, user_dir);
    ExpectNoLocalizationSupplyBodiesInUser(*catalog, overlay, user_storage);
    CHECK(backing.state == backing_snapshot);
    catalog.Reset();
  }

  {
    ae::RamDomainStorage portable_user, own_local;
    CHECK(LoadUserStorageFile(portable_user, user_dir));
    ClientLocalDomainStorage portable_routed{portable_user, own_local, backing,
                                            CollectClientLocalRoots(backing)};
    OverlayDomainStorage portable_overlay{portable_routed, backing,
        EmbeddedSupplyConstantIdSet(embedded_distilled::window_catalog_web::kEmbeddedGraph)};
    ae::Domain destination{portable_overlay};
    auto catalog = LoadApplication<WindowCatalog>(destination, kCatalogId);
    PrepareWindowCatalogForRun(*catalog);
    CHECK(catalog->persisted.list->rows.size() == 2);
    CHECK(!catalog->SelectedHolder().is_valid());
    CHECK(catalog->WindowOrder().size() == 1);
    CHECK(catalog->ResolveActiveWindow().id() == catalog->persisted.main_window.id());
    for (auto const& row : catalog->persisted.list->rows) {
      CHECK(!catalog->IsHolderWindowOpen(*AsHolder(row)));
      CHECK(!AsHolder(row)->window.is_loaded());
    }
  }

  {
    ae::RamDomainStorage cold_user, cold_local;
    CHECK(LoadUserStorageFile(cold_user, user_dir));
    CHECK(LoadUserStorageFile(cold_local, user_dir / "local"));
    ClientLocalDomainStorage cold_routed{cold_user, cold_local, backing, CollectClientLocalRoots(backing)};
    OverlayDomainStorage cold_overlay{cold_routed, backing,
        EmbeddedSupplyConstantIdSet(embedded_distilled::window_catalog_web::kEmbeddedGraph)};
    ae::Domain cold_domain{cold_overlay};
    auto catalog = LoadApplication<WindowCatalog>(cold_domain, kCatalogId);
    ExpectEmbeddedBackingIntegrityAfterLoad(*catalog);
    catalog->persisted.list.Load();
    CHECK(catalog->persisted.list->rows.size() == 2);
    CHECK(AsHolder(catalog->persisted.list->rows[0])->obj_id == holder0_id);
    CHECK(AsHolder(catalog->persisted.list->rows[1])->obj_id == holder1_id);
    CHECK(AsHolder(catalog->persisted.list->rows[1])->window.id() ==
          open_window_id);
    CHECK(!AsHolder(catalog->persisted.list->rows[0])->window.is_loaded());
    CHECK(!AsHolder(catalog->persisted.list->rows[1])->window.is_loaded());
    PrepareWindowCatalogForRun(*catalog);
    CHECK(AsHolder(catalog->persisted.list->rows[1])->window.is_loaded());
    CHECK(catalog->persisted.list->PresentationSelectionIndex() == 1);
    catalog->persisted.locale.Load();
    CHECK(catalog->persisted.locale->language_index() == 0);
    CHECK(catalog->base.id() == catalog_base_id);
    CHECK(ResolveWindowCatalogHolderListRowText(
              *AsHolder(catalog->persisted.list->rows[0]), *catalog, 0) ==
          "Window 1 (Closed)");
    PrepareWindowCatalogForRun(*catalog);
    catalog->AddWindow();
    catalog->persisted.list.Load();
    CHECK(catalog->persisted.list->rows.size() == 3);
    ShutdownSaveCatalog(*catalog, cold_user, cold_local, user_dir);
    CHECK(backing.state == backing_snapshot);
  }
}

}  // namespace
}  // namespace apptraverse::test

int main(int argc, char** argv) {
  apptraverse::EnsureWebWindowCatalogGraphRegistration();
  if (argc == 3 && std::string{argv[1]} == "--inspect-native") {
    ae::RamDomainStorage native;
    CHECK(apptraverse::LoadUserStorageFile(native, argv[2]));
    for (auto const& [id, layers] : native.state) {
      auto scope = native.ReadObjectScope(id);
      std::cout << "NATIVE id=" << id.id() << " root=" << (scope ? scope->root_id.id() : 0)
                << " constant=" << (scope && scope->is_constant) << " classes=";
      if (layers) for (auto const& [cls, versions] : *layers) {
        std::cout << cls << (cls == apptraverse::CatalogMenuDefinition::kClassId ? "(CatalogMenuDefinition)" : "") << ':';
        for (auto const& [version, data] : versions) std::cout << unsigned(version) << '/' << data.size() << ',';
      }
      std::cout << '\n';
    }
    return 0;
  }
  apptraverse::test::TestWebEmbeddedBackingUserColdLoadWithoutNormalize();
  apptraverse::test::TestWebMenuLanguageStaysInLocalPartition();
  std::cout << "window_catalog_web_embedded_session_test OK\n";
  return 0;
}
