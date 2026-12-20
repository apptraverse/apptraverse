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
#include "apptraverse/client_local_state.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/overlay_domain_storage.h"

#include "embedded_distilled_window_catalog_android_supply.h"
#include "window_catalog_graph_android.h"
#include "window_catalog_ids.h"
#include "window_catalog_list_row_text.h"
#include "window_catalog_model.h"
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

void SaveCatalogAtBackgroundBoundary(WindowCatalog& catalog,
                                     ae::RamDomainStorage& user,
                                     ae::RamDomainStorage& local,
                                     std::filesystem::path const& user_dir) {
  SaveWindowCatalogPersistentSnapshot(catalog);
  CHECK(SaveUserStorageFile(user, user_dir));
  CHECK(SaveUserStorageFile(local, user_dir / "local"));
  CHECK(std::filesystem::is_regular_file(user_dir / "user.bin"));
  std::size_t files = 0;
  for (auto const& entry : std::filesystem::recursive_directory_iterator(user_dir)) {
    if (entry.is_regular_file()) ++files;
  }
  CHECK(files == 2);
}

void ExpectNoLocalizationSupplyBodiesInUser(
    WindowCatalog const& catalog, OverlayDomainStorage const& overlay,
    ae::RamDomainStorage const& user) {
  for (ae::ObjId const& id : CollectWindowCatalogSupplyConstantIds(catalog)) {
    CHECK(overlay.IsSupplyConstant(id));
    CHECK(user.state.count(id) == 0);
  }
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

void TestAndroidEmbeddedBackingUserColdLoadWithoutNormalize() {
  ae::RamDomainStorage backing;
  InstallEmbeddedDistilledBacking(
      backing, embedded_distilled::window_catalog::kEmbeddedGraph);
  ae::RamDomainStorage::ObjClassData const backing_snapshot = backing.state;

  auto const user_dir =
      TestDir("window_catalog_android_embedded_session");
  ae::RamDomainStorage user_storage, local_storage;
  ClientLocalDomainStorage routed{user_storage, local_storage, backing, CollectClientLocalRoots(backing)};
  OverlayDomainStorage overlay{
      routed, backing,
      EmbeddedSupplyConstantIdSet(
          embedded_distilled::window_catalog::kEmbeddedGraph)};

  ae::ObjId holder0_id;
  ae::ObjId holder1_id;
  ae::ObjId open_window_id;
  ae::ObjId catalog_base_id;

  {
    ae::Domain domain{overlay};
    auto catalog = LoadApplication<WindowCatalog>(domain, kCatalogId);
    CHECK(std::filesystem::is_empty(user_dir));
    CHECK(catalog->persisted.texts.label_close.is_valid());
    catalog_base_id = catalog->base.id();
    CHECK(catalog_base_id.is_valid());
    PrepareWindowCatalogForRun(*catalog);
    MutateCatalogSession(*catalog);
    catalog->persisted.list.Load();
    holder0_id = AsHolder(catalog->persisted.list->rows[0])->obj_id;
    holder1_id = AsHolder(catalog->persisted.list->rows[1])->obj_id;
    open_window_id = AsHolder(catalog->persisted.list->rows[1])->window.id();
    CHECK(std::filesystem::is_empty(user_dir));
    SaveCatalogAtBackgroundBoundary(*catalog, user_storage, local_storage, user_dir);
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
        EmbeddedSupplyConstantIdSet(embedded_distilled::window_catalog::kEmbeddedGraph)};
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
    // The second model has no objects or in-memory USER bytes from the first.
    ae::RamDomainStorage cold_user, cold_local;
    CHECK(LoadUserStorageFile(cold_user, user_dir));
    CHECK(LoadUserStorageFile(cold_local, user_dir / "local"));
    ae::RamDomainStorage cold_backing;
    InstallEmbeddedDistilledBacking(
        cold_backing, embedded_distilled::window_catalog::kEmbeddedGraph);
    ClientLocalDomainStorage cold_routed{cold_user, cold_local, cold_backing, CollectClientLocalRoots(cold_backing)};
    OverlayDomainStorage cold_overlay{
        cold_routed, cold_backing,
        EmbeddedSupplyConstantIdSet(
            embedded_distilled::window_catalog::kEmbeddedGraph)};
    ae::Domain cold_domain{cold_overlay};
    auto catalog = LoadApplication<WindowCatalog>(cold_domain, kCatalogId);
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
    CHECK(catalog->persisted.locale->language_index() == 0);
    CHECK(catalog->base.id() == catalog_base_id);
    CHECK(ResolveWindowCatalogHolderListRowText(
              *AsHolder(catalog->persisted.list->rows[0]), *catalog, 0) ==
          "Window 1 (Closed)");
    PrepareWindowCatalogForRun(*catalog);
    catalog->AddWindow();
    catalog->persisted.list.Load();
    CHECK(catalog->persisted.list->rows.size() == 3);
    SaveCatalogAtBackgroundBoundary(*catalog, cold_user, cold_local, user_dir);
    CHECK(backing.state == backing_snapshot);
  }
}

void TestAndroidClosePresentationFollowsBackend() {
  ae::RamDomainStorage backing;
  InstallEmbeddedDistilledBacking(
      backing, embedded_distilled::window_catalog::kEmbeddedGraph);
  ae::RamDomainStorage user, local;
  ClientLocalDomainStorage routed{user, local, backing, CollectClientLocalRoots(backing)};
  OverlayDomainStorage overlay{
      routed, backing, EmbeddedSupplyConstantIdSet(
                         embedded_distilled::window_catalog::kEmbeddedGraph)};
  ae::Domain domain{overlay};
  auto catalog = LoadApplication<WindowCatalog>(domain, kCatalogId);
  PrepareWindowCatalogForRun(*catalog);
  catalog->AddWindow();
  auto* holder = AsHolder(catalog->persisted.list->rows[0]);
  auto const& close = *holder->window->close_button_presenter;
  CHECK(close.EnabledForPresentation());
  catalog->ActivateWindow(catalog->persisted.main_window);
  CHECK(close.EnabledForPresentation());
  catalog->ActivateWindow(holder->window);
  CHECK(close.EnabledForPresentation());
}

}  // namespace
}  // namespace apptraverse::test

int main() {
  apptraverse::EnsureWindowCatalogAndroidGraphRegistration();
  apptraverse::test::TestAndroidClosePresentationFollowsBackend();
  apptraverse::test::TestAndroidEmbeddedBackingUserColdLoadWithoutNormalize();
  std::cout << "window_catalog_android_embedded_session_test OK\n";
  return 0;
}
