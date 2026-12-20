#include <cstdlib>
#include <algorithm>
#include "apptraverse/client_local_state.h"
#include <filesystem>
#include <iomanip>
#include <random>
#include <sstream>
#include <fstream>
#include <iterator>
#include "apptraverse/single_file_user_storage.h"
#include <iostream>
#include <memory>
#include <set>
#include <vector>
#include <string>

#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "aether-objects/obj/domain.h"

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/ui/ui_localization_string.h"
#include "apptraverse/ui/ui_presenters.h"
#include "apptraverse/ui/ui_string.h"
#include "apptraverse/directory_domain_storage.h"
#include "apptraverse/distill.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/overlay_domain_storage.h"

#include "embedded_distilled_window_catalog_supply.h"
#include "window_catalog_graph.h"
#include "window_catalog_ids.h"
#include "window_catalog_model.h"
#include "window_catalog_prepare.h"
#include "apptraverse/ui/ui_presented_window.h"

namespace apptraverse::test {
namespace {
#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::cerr << "CHECK failed: " #cond << " at " << __FILE__ << ":"       \
                << __LINE__ << '\n';                                          \
      std::exit(2);                                                          \
    }                                                                        \
  } while (false)

EmbeddedDistilledGraph const& CatalogGraph() {
  return embedded_distilled::window_catalog::kEmbeddedGraph;
}

std::string NewProfileId() {
  std::random_device random;
  std::ostringstream id;
  id << std::hex << std::setfill('0');
  for (int i = 0; i != 4; ++i) id << std::setw(8) << random();
  return id.str();
}

std::filesystem::path TestUserDir(char const* tag) {
  auto const dir = std::filesystem::temp_directory_path() /
                   "apptraverse_wc_user_persistence_boundary" / (std::string{tag} + "_" + NewProfileId());
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  return dir;
}

std::size_t CountRegularFiles(std::filesystem::path const& root) {
  std::size_t count = 0;
  if (!std::filesystem::exists(root)) {
    return 0;
  }
  for (auto const& entry :
       std::filesystem::recursive_directory_iterator(root)) {
    if (entry.is_regular_file()) {
      ++count;
    }
  }
  return count;
}

void FlushShutdownCatalog(WindowCatalog& catalog,
                          ae::RamDomainStorage& disk, ae::RamDomainStorage& local,
                          std::filesystem::path const& disk_profile) {
  SaveWindowCatalogPersistentSnapshot(catalog);
  CHECK(apptraverse::SaveUserStorageFile(disk, disk_profile));
  CHECK(apptraverse::SaveUserStorageFile(local, disk_profile / "local"));
}

WindowHolder* AsHolder(ui::UiListRow::ptr const& row) {
  return static_cast<WindowHolder*>(row.operator->());
}

ae::ObjId CatalogId() {
  return window_catalog_demo::ToObjId(window_catalog_demo::ObjId::Catalog);
}

std::size_t StoreDelta(InstrumentedDomainStorageStats const& after,
                       InstrumentedDomainStorageStats const& before) {
  return after.store_calls - before.store_calls;
}

ui::UiPresentedWindow const& CatalogWindowPresented(CatalogWindow const& window) {
  return static_cast<ui::UiPresentedWindow const&>(window);
}

ui::UiDesktopWindowPresenter::ptr LoadCatalogWindowPresenter(
    CatalogWindow& window) {
  CHECK(CatalogWindowPresented(window).presenter.is_valid());
  ae::Ptr<ae::Obj> presenter_obj{
      CatalogWindowPresented(window).presenter.Load()};
  CHECK(presenter_obj);
  return ui::UiDesktopWindowPresenter::ptr::MakeFromThis(
      static_cast<ui::UiDesktopWindowPresenter*>(presenter_obj.get()));
}

void SetPresenterOnlyTitle(CatalogWindow& window, char const* value) {
  auto title = ui::UiLocalizationString::ptr::Create(
      ae::CreateWith{*window.domain});
  for (int language = 0; language < 2; ++language) {
    auto text = ui::UiString::ptr::Create(ae::CreateWith{*window.domain});
    text->utf8 = value;
    title->strings.push_back(text);
  }
  LoadCatalogWindowPresenter(window)->title = title;
}

std::string ReadPresenterTitle(ui::UiDesktopWindowPresenter& presenter) {
  presenter.title.Load();
  CHECK(presenter.title.is_loaded());
  CHECK(presenter.title->strings.size() == 2);
  presenter.title->strings[0].Load();
  CHECK(presenter.title->strings[0].is_loaded());
  return presenter.title->strings[0]->utf8;
}

struct EmbeddedCatalogSession {
  std::filesystem::path disk_profile;
  ae::RamDomainStorage disk;
  ae::RamDomainStorage backing;
  ae::RamDomainStorage local;
  std::unique_ptr<ClientLocalDomainStorage> routed;
  std::unique_ptr<OverlayDomainStorage> overlay;
  std::unique_ptr<InstrumentedDomainStorage> instrumented;
  std::unique_ptr<ae::Domain> domain;

  explicit EmbeddedCatalogSession(std::filesystem::path const& user_dir,
                                  bool instrument_user_writes)
      : disk_profile{user_dir} {
    CHECK(apptraverse::LoadUserStorageFile(disk, disk_profile));
    CHECK(apptraverse::LoadUserStorageFile(local, disk_profile / "local"));
    InstallEmbeddedDistilledBacking(backing, CatalogGraph());
    routed = std::make_unique<ClientLocalDomainStorage>(
        disk, local, backing, CollectClientLocalRoots(backing));
    overlay = std::make_unique<OverlayDomainStorage>(
        *routed, backing, EmbeddedSupplyConstantIdSet(CatalogGraph()));
    if (instrument_user_writes) {
      instrumented = std::make_unique<InstrumentedDomainStorage>(
          *overlay);
      domain = std::make_unique<ae::Domain>(*instrumented);
    } else {
      domain = std::make_unique<ae::Domain>(*overlay);
    }
  }
};

void RunSnapshotVisitsEachLayerOnce() {
  auto const profile = TestUserDir("snapshot_layers");
  EmbeddedCatalogSession session{profile, true};
  auto catalog = LoadApplication<WindowCatalog>(*session.domain, CatalogId());
  PrepareWindowCatalogForRun(*catalog);
  catalog->EnableLocalWindowLifecycle();
  for (int row = 0; row != 4; ++row) {
    catalog->AddWindow();
  }
  catalog->SubmitListScrollFromUi({catalog->persisted.list->rows[2].id(), 11});

  auto const before_reference = session.instrumented->SnapshotStats();
  ae::DomainGraph one_walk{session.domain.get()};
  CHECK(one_walk.SaveRoot(catalog.cached(), CatalogId()).IsOk());
  auto const before_snapshot = session.instrumented->SnapshotStats();
  auto const layers = StoreDelta(before_snapshot, before_reference);
  CHECK(layers != 0);

  SaveWindowCatalogPersistentSnapshot(*catalog);
  CHECK(StoreDelta(session.instrumented->SnapshotStats(), before_snapshot) == layers);
  std::filesystem::remove_all(profile);
}

void VerifyClosedChildFromRam(
    ae::RamDomainStorage& user, ae::RamDomainStorage& local,
    ae::ObjId const& holder_id,
    ae::ObjId const& window_id, ae::ObjId const& expected_presenter_id,
    int expected_x, int expected_y, int expected_w, int expected_h,
    char const* expected_title) {
  ae::RamDomainStorage backing;
  InstallEmbeddedDistilledBacking(backing, CatalogGraph());
  ClientLocalDomainStorage routed{user, local, backing, CollectClientLocalRoots(backing)};
  OverlayDomainStorage overlay{routed, backing, EmbeddedSupplyConstantIdSet(CatalogGraph())};
  ae::Domain cold_domain{overlay};

  ae::DomainGraph graph{&cold_domain};
  ae::Ptr<ae::Obj> holder_obj;
  CHECK(graph.LoadRoot(holder_id, holder_obj).IsOk());
  CHECK(holder_obj);
  auto holder = WindowHolder::ptr::MakeFromThis(
      static_cast<WindowHolder*>(holder_obj.get()));
  holder.Load();
  CHECK(holder->window.is_valid());
  CHECK(holder->window.id() == window_id);
  CHECK(!holder->window.is_loaded());

  holder->window.Load();
  CatalogWindow& child = *holder->window;
  auto catalog = LoadApplication<WindowCatalog>(cold_domain, CatalogId());
  auto const* placement = catalog->persisted.device_state->PlacementFor(window_id);
  CHECK(placement);
  CHECK(placement->frame_dip ==
        (ui::UiDisplayRect{expected_x, expected_y, expected_w, expected_h}));
  CHECK(CatalogWindowPresented(child).presenter.is_valid());
  CHECK(!CatalogWindowPresented(child).presenter.is_loaded());
  auto presenter = LoadCatalogWindowPresenter(child);
  CHECK(presenter.is_valid());
  CHECK(presenter.id() == expected_presenter_id);
  CHECK(presenter->window.id() == window_id);
  CHECK(&*presenter->window == &child);
  CHECK(ReadPresenterTitle(*presenter) == expected_title);
}

void ObserveNativeFrame(WindowCatalog& catalog, ae::ObjId window_id,
                        int x, int y, int width, int height) {
  catalog.SubmitWindowFrameFromUi(window_id.id(), x, y, width, height, true);
  catalog.persisted.device_state->ObserveWindow(
      {window_id, "fixture-monitor", 96, 96, {x, y, width, height}},
      ui::UiEnvironmentReason::kUserWindowChange);
}

void RunBoundaryScenario() {
  std::filesystem::path const user_dir = TestUserDir("primary");
  EmbeddedCatalogSession setup{user_dir, true};
  ApplicationModelRuntime runtime;
  (void)runtime;

  std::size_t files_after_boot = 0;
  std::size_t files_after_close = 0;
  ae::ObjId closed_holder_id{};
  ae::ObjId closed_window_id{};

  InstrumentedDomainStorageStats const stats_boot_before =
      setup.instrumented->SnapshotStats();

  {
    auto catalog = LoadApplication<WindowCatalog>(*setup.domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    files_after_boot = CountRegularFiles(user_dir);
    CHECK(files_after_boot == 0);
    CHECK(StoreDelta(setup.instrumented->SnapshotStats(), stats_boot_before) == 0);

    InstrumentedDomainStorageStats const stats_work_before =
        setup.instrumented->SnapshotStats();

    catalog->AddWindow();
    catalog->AddWindow();
    catalog->persisted.list.Load();
    CHECK(catalog->persisted.list->rows.size() >= 2);

    WindowHolder* holder0 = AsHolder(catalog->persisted.list->rows[0]);
    holder0->window.Load();
    CatalogWindow& child = *holder0->window;
    child.SetImmediateEventCompaction(true);
    catalog->persisted.device_state->SetImmediateEventCompaction(true);
    for (int i = 0; i != 40; ++i) {
      ObserveNativeFrame(*catalog, child.obj_id, 100 + i, 90 + i, 400 + i, 300 + i);
      CHECK(child.journal.empty());
      auto const& base = static_cast<CatalogWindow const&>(*child.base);
      CHECK(base.x() == child.x());
      CHECK(base.restore_client_width() == child.restore_client_width());
    }
    ObserveNativeFrame(*catalog, child.obj_id, 200, 140, 501, 401);
    CHECK(child.journal.empty());
    // This branch exists only in the live presenter graph before Close.
    SetPresenterOnlyTitle(child, "Unsaved presenter title");

    CHECK(CountRegularFiles(user_dir) == files_after_boot);
    CHECK(StoreDelta(setup.instrumented->SnapshotStats(), stats_work_before) == 0);

    closed_holder_id = holder0->obj_id;
    closed_window_id = holder0->window.id();
    ae::ObjId const closed_presenter_id{
        CatalogWindowPresented(child).presenter.id()};
    InstrumentedDomainStorageStats const stats_close_before =
        setup.instrumented->SnapshotStats();
    catalog->CloseHolderWindow(*holder0);
    files_after_close = CountRegularFiles(user_dir);
    CHECK(files_after_close == 0);
    CHECK(StoreDelta(setup.instrumented->SnapshotStats(), stats_close_before) > 0);
    CHECK(!holder0->window.is_loaded());
    CHECK(holder0->window.is_valid());

    VerifyClosedChildFromRam(setup.disk, setup.local, closed_holder_id, closed_window_id,
                                    closed_presenter_id, 200, 140, 501, 401,
                                    "Unsaved presenter title");

    InstrumentedDomainStorageStats const stats_reopen_work_before =
        setup.instrumented->SnapshotStats();
    catalog->persisted.locale.Load();
    catalog->MaterializeCatalogStrings(1);
    catalog->persisted.locale->SubmitLanguageIndexFromUi(1);
    catalog->OpenHolderWindow(*holder0);
    holder0->window.Load();
    CatalogWindow& child_reopen = *holder0->window;
    ObserveNativeFrame(*catalog, child_reopen.obj_id, 210, 150, 502, 402);
    CHECK(CountRegularFiles(user_dir) == files_after_close);
    CHECK(StoreDelta(setup.instrumented->SnapshotStats(), stats_reopen_work_before) ==
          0);

    FlushShutdownCatalog(*catalog, setup.disk, setup.local, user_dir);
  }

  std::size_t const files_after_shutdown = CountRegularFiles(user_dir);
  CHECK(files_after_shutdown == 2);

  {
    EmbeddedCatalogSession cold_reload{user_dir, false};
    ae::Domain& cold_domain = *cold_reload.domain;
    auto catalog = LoadApplication<WindowCatalog>(cold_domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    catalog->persisted.list.Load();
    WindowHolder* holder0 = AsHolder(catalog->persisted.list->rows[0]);
    CHECK(holder0->obj_id == closed_holder_id);
    CHECK(holder0->window.id() == closed_window_id);
    holder0->window.Load();
    auto const* placement = catalog->persisted.device_state->PlacementFor(closed_window_id);
    CHECK(placement);
    CHECK(placement->frame_dip == (ui::UiDisplayRect{210, 150, 502, 402}));
    auto presenter = LoadCatalogWindowPresenter(*holder0->window);
    CHECK(ReadPresenterTitle(*presenter) == "Unsaved presenter title");
    catalog->persisted.locale.Load();
    CHECK(catalog->persisted.locale->language_index() == 1);
  }

  std::cout << "WINDOW_CATALOG_USER_PERSISTENCE_BOUNDARY ok boot_files="
            << files_after_boot << " after_close=" << files_after_close
            << " after_shutdown=" << files_after_shutdown << '\n';
}

void RunExistingUserNoWriteUntilBoundary() {
  std::filesystem::path const seed_dir = TestUserDir("seed");
  std::filesystem::path const user_dir = TestUserDir("reload");
  {
    EmbeddedCatalogSession seed{seed_dir, false};
    ae::Domain& domain = *seed.domain;
    auto catalog = LoadApplication<WindowCatalog>(domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    catalog->AddWindow();
    FlushShutdownCatalog(*catalog, seed.disk, seed.local, seed_dir);
  }
  std::error_code ec;
  std::filesystem::copy(seed_dir, user_dir,
                        std::filesystem::copy_options::recursive, ec);
  CHECK(!ec);
  std::size_t const seeded_files = CountRegularFiles(user_dir);

  auto const file = user_dir / "user.bin";
  auto const timestamp = std::filesystem::last_write_time(file);
  auto read_bytes = [&] {
    std::ifstream in{file, std::ios::binary};
    return std::string{std::istreambuf_iterator<char>{in}, {}};
  };
  auto const bytes_before = read_bytes();
  EmbeddedCatalogSession setup{user_dir, true};
  ApplicationModelRuntime runtime;
  (void)runtime;
  InstrumentedDomainStorageStats const stats0 = setup.instrumented->SnapshotStats();

  auto catalog = LoadApplication<WindowCatalog>(*setup.domain, CatalogId());
  PrepareWindowCatalogForRun(*catalog);
  catalog->AddWindow();
  catalog->persisted.list.Load();
  WindowHolder* holder = AsHolder(catalog->persisted.list->rows.back());
  holder->window.Load();
  ObserveNativeFrame(*catalog, holder->window.id(), 44, 55, 320, 240);
  SetPresenterOnlyTitle(*holder->window, "Existing USER presenter title");
  ae::ObjId const window_id = holder->window.id();
  ae::ObjId const holder_id = holder->obj_id;
  ae::ObjId const presenter_id{
      CatalogWindowPresented(*holder->window).presenter.id()};
  CHECK(CountRegularFiles(user_dir) == seeded_files);
  CHECK(StoreDelta(setup.instrumented->SnapshotStats(), stats0) == 0);

  catalog->CloseHolderWindow(*holder);
  CHECK(CountRegularFiles(user_dir) == seeded_files);
  CHECK(StoreDelta(setup.instrumented->SnapshotStats(), stats0) > 0);
  CHECK(std::filesystem::last_write_time(file) == timestamp);
  CHECK(read_bytes() == bytes_before);
  VerifyClosedChildFromRam(setup.disk, setup.local, holder_id, window_id, presenter_id,
                                  44, 55, 320, 240,
                                  "Existing USER presenter title");
  FlushShutdownCatalog(*catalog, setup.disk, setup.local, user_dir);
  CHECK(CountRegularFiles(user_dir) == 2);
  EmbeddedCatalogSession cold{user_dir, false};
  VerifyClosedChildFromRam(cold.disk, cold.local, holder_id, window_id, presenter_id,
                          44, 55, 320, 240, "Existing USER presenter title");

}

void RunSessionIsolation() {
  std::filesystem::path const dir_a = TestUserDir("iso_a");
  std::filesystem::path const dir_b = TestUserDir("iso_b");

  EmbeddedCatalogSession setup_a{dir_a, true};
  EmbeddedCatalogSession setup_b{dir_b, true};

  auto catalog_a = LoadApplication<WindowCatalog>(*setup_a.domain, CatalogId());
  auto catalog_b = LoadApplication<WindowCatalog>(*setup_b.domain, CatalogId());
  PrepareWindowCatalogForRun(*catalog_a);
  PrepareWindowCatalogForRun(*catalog_b);

  catalog_a->AddWindow();
  catalog_b->AddWindow();
  CHECK(CountRegularFiles(dir_a) == 0);
  CHECK(CountRegularFiles(dir_b) == 0);

  catalog_a->persisted.list.Load();
  catalog_b->persisted.list.Load();
  WindowHolder* holder_a = AsHolder(catalog_a->persisted.list->rows[0]);
  WindowHolder* holder_b = AsHolder(catalog_b->persisted.list->rows[0]);
  holder_a->window.Load();
  ObserveNativeFrame(*catalog_a, holder_a->window.id(), 10, 11, 120, 100);
  holder_b->window.Load();
  ObserveNativeFrame(*catalog_b, holder_b->window.id(), 1, 2, 100, 80);
  CHECK(setup_a.instrumented->SnapshotStats().store_calls == 0);
  CHECK(setup_b.instrumented->SnapshotStats().store_calls == 0);

  catalog_b->CloseHolderWindow(*holder_b);
  CHECK(CountRegularFiles(dir_b) == 0);
  CHECK(CountRegularFiles(dir_a) == 0);
  CHECK(setup_a.instrumented->SnapshotStats().store_calls == 0);
  CHECK(setup_b.instrumented->SnapshotStats().store_calls > 0);

  ObserveNativeFrame(*catalog_a, holder_a->window.id(), 20, 21, 130, 110);
  CHECK(CountRegularFiles(dir_a) == 0);
  CHECK(setup_a.instrumented->SnapshotStats().store_calls == 0);
}

void RunClientLocalPartitionAndColdLoad() {
  ae::RamDomainStorage backing, portable, local;
  InstallEmbeddedDistilledBacking(backing, CatalogGraph());
  auto const roots = CollectClientLocalRoots(backing);
  ae::ObjId const local_id{window_catalog_demo::ToObjId(window_catalog_demo::ObjId::DeviceState)};
  CHECK(roots.contains(local_id));
  CHECK(roots.contains(ae::ObjId{window_catalog_demo::ToObjId(window_catalog_demo::ObjId::PresentationState)}));
  {
    ClientLocalDomainStorage routed{portable, local, backing, roots};
    OverlayDomainStorage overlay{routed, backing, EmbeddedSupplyConstantIdSet(CatalogGraph())};
    ae::Domain domain{overlay};
    auto catalog = LoadApplication<WindowCatalog>(domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    auto device = catalog->persisted.device_state;
    CHECK(device.id() == local_id);
    device->SetImmediateEventCompaction(true);
    ui::UiDeviceEnvironment environment;
    environment.message_font.family = "LOCAL-ONLY-ENVIRONMENT-SENTINEL";
    device->ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
    device->SetAppearance({ui::UiThemeMode::kDark, true});
    catalog->SetImmediateEventCompaction(true);
    catalog->AddWindow();
    SaveWindowCatalogPersistentSnapshot(*catalog);
  }
  CHECK(!local.state.empty());
  CHECK(!portable.state.empty());
  for (auto const& [id, layers] : portable.state) {
    CHECK(!layers || !layers->contains(ClientLocalState::kClassId));
    auto scope = portable.ReadObjectScope(id);
    CHECK(!scope || !roots.contains(scope->root_id));
  }
  std::vector<std::uint8_t> bytes;
  bool const encoded = SerializeUserStorage(portable, bytes);
  CHECK(encoded);
  std::string const sentinel = "LOCAL-ONLY-ENVIRONMENT-SENTINEL";
  CHECK(std::search(bytes.begin(), bytes.end(), sentinel.begin(), sentinel.end()) == bytes.end());
  // A portable-only destination starts with distilled local defaults.
  for (bool with_local : {false, true}) {
    ae::RamDomainStorage own_local;
    if (with_local) SeedClientLocalStorage(own_local, local);
    ClientLocalDomainStorage routed{portable, own_local, backing, roots};
    OverlayDomainStorage overlay{routed, backing, EmbeddedSupplyConstantIdSet(CatalogGraph())};
    ae::Domain domain{overlay};
    auto catalog = LoadApplication<WindowCatalog>(domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    CHECK(catalog->persisted.list->rows.size() == 1);
    auto device = catalog->persisted.device_state;
    CHECK(device->has_environment == with_local);
    CHECK(device->appearance.soften_dark == with_local);
    if (with_local) CHECK(device->environment.message_font.family == sentinel);
  }
}


std::string ReadNativeFile(std::filesystem::path const& file) {
  std::ifstream input{file, std::ios::binary};
  CHECK(input.good());
  return {std::istreambuf_iterator<char>{input}, {}};
}

void RunTwoDeviceFileTransferAndSameBuildRestart(bool compact) {
  auto const dir_a = TestUserDir(compact ? "transfer_compact_a" : "transfer_journal_a");
  auto const dir_b = TestUserDir(compact ? "transfer_compact_b" : "transfer_journal_b");
  auto const dir_missing = TestUserDir(compact ? "scroll_missing_compact" : "scroll_missing_journal");
  ae::ObjId first_id, second_id, first_holder_id, second_holder_id;
  std::vector<ae::ObjId> local_journal_ids;
  auto configure_history = [compact](Node& node) {
    node.SetImmediateEventCompaction(compact);
    node.SetJournalCompactionBlocked(!compact);
  };
  auto remember_journal = [&](Node const& node) {
    if (!compact) CHECK(!node.journal.empty());
    for (auto const& record : node.journal) {
      CHECK(record.event->object_scope().root_id == node.object_scope().root_id);
      local_journal_ids.push_back(record.event.id());
    }
  };
  // The initial portable snapshot gives both isolated devices the same entry
  // identities. Their device state is then changed independently through Events.
  {
    EmbeddedCatalogSession a{dir_a, false};
    auto catalog = LoadApplication<WindowCatalog>(*a.domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    CHECK(catalog->PresentationState().list_scroll_anchor == (ui::UiListScrollAnchor{{}, 0}));
    catalog->AddWindow();
    FlushShutdownCatalog(*catalog, a.disk, a.local, dir_missing);
    catalog->AddWindow();
    auto* first = AsHolder(catalog->persisted.list->rows[0]);
    auto* second = AsHolder(catalog->persisted.list->rows[1]);
    first_id = first->window.id(); second_id = second->window.id();
    first_holder_id = first->obj_id; second_holder_id = second->obj_id;
    FlushShutdownCatalog(*catalog, a.disk, a.local, dir_a);
  }
  std::filesystem::copy_file(dir_a / "user.bin", dir_b / "user.bin");
  auto const b_user_before_local_edits = ReadNativeFile(dir_b / "user.bin");
  for (bool device_a : {false, true}) {
    auto const& dir = device_a ? dir_a : dir_b;
    EmbeddedCatalogSession setup{dir, false};
    auto catalog = LoadApplication<WindowCatalog>(*setup.domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    auto& presentation = catalog->PresentationState();
    auto& device = *catalog->persisted.device_state;
    auto& locale = *catalog->persisted.locale;
    configure_history(presentation); configure_history(device); configure_history(locale);
    ui::UiDeviceEnvironment environment;
    environment.message_font.family = device_a ? "DEVICE-A-LOCAL-ONLY" : "DEVICE-B-LOCAL-ONLY";
    environment.monitors = {{device_a ? "monitor-a" : "monitor-b",
                            {0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true, 0, 60}};
    device.ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
    device.SetAppearance({device_a ? ui::UiThemeMode::kDark : ui::UiThemeMode::kLight, device_a});
    locale.SubmitLanguageIndexFromUi(device_a ? 1 : 0);
    catalog->SubmitMainClientViewportFromUi(device_a ? 997 : 713, device_a ? 619 : 887, 160);
    // Establish the same initial open set, then leave distinct visibility/MRU.
    for (auto const& row : catalog->persisted.list->rows) catalog->OpenHolderWindow(*AsHolder(row));
    catalog->UserCloseWindow(device_a ? second_id : first_id);
    auto* chosen = AsHolder(catalog->persisted.list->rows[device_a ? 0 : 1]);
    catalog->SelectHolder(WindowHolder::ptr::MakeFromThis(chosen));
    ui::UiListScrollAnchor const anchor{chosen->obj_id, device_a ? 7 : 13};
    catalog->SubmitListScrollFromUi(anchor);
    CHECK(presentation.list_scroll_anchor == anchor);
    auto const scroll_generation = presentation.Generation();
    catalog->SubmitListScrollFromUi(anchor);
    catalog->SubmitListScrollFromUi({chosen->obj_id, -1});
    catalog->SubmitListScrollFromUi({ae::ObjId{9999}, 1});
    catalog->SubmitListScrollFromUi({{}, 0});
    CHECK(presentation.Generation() == scroll_generation);
    // Replay is deterministic in both the journal and compacted configurations.
    presentation.list_scroll_anchor = {{}, 0};
    CHECK(presentation.TryReplayFromBase());
    CHECK(presentation.list_scroll_anchor == anchor);
    catalog->SubmitHolderChildWindowClientSizeFromUi(chosen->window.id().id(),
        device_a ? 631 : 421, device_a ? 419 : 717, 160);
    device.ObserveWindow({chosen->window.id(), device_a ? "monitor-a" : "monitor-b", 96, 96,
        device_a ? ui::UiDisplayRect{-217, 43, 631, 419} : ui::UiDisplayRect{31, -119, 421, 717}},
        ui::UiEnvironmentReason::kUserWindowChange);
    if (device_a) {
      auto layout = catalog->persisted.main_window->layout_state;
      auto root = layout->EffectiveRoot(); root.padding = 23;
      layout->SetOverride(root);
      catalog->AddWindow();
      // The additional portable entry does not decide this device's active one.
      catalog->ActivateWindow(chosen->window);
    }
    remember_journal(presentation); remember_journal(device);
    FlushShutdownCatalog(*catalog, setup.disk, setup.local, dir);
    auto const roots = CollectClientLocalRoots(setup.backing);
    for (auto const& [id, layers] : setup.disk.state) {
      CHECK(!layers || !layers->contains(ClientLocalState::kClassId));
      auto const scope = setup.disk.ReadObjectScope(id);
      CHECK(!scope || !roots.contains(scope->root_id));
    }
    for (auto const& [id, layers] : setup.local.state) CHECK(!setup.disk.state.contains(id));
    for (auto const id : local_journal_ids) CHECK(!setup.disk.state.contains(id));
    auto const user_bytes = ReadNativeFile(dir / "user.bin");
    if (!device_a) CHECK(user_bytes == b_user_before_local_edits);
    CHECK(user_bytes.find("DEVICE-A-LOCAL-ONLY") == std::string::npos);
    CHECK(user_bytes.find("DEVICE-B-LOCAL-ONLY") == std::string::npos);
    CHECK(user_bytes.find("monitor-a") == std::string::npos);
    CHECK(user_bytes.find("monitor-b") == std::string::npos);
  }
  auto const b_local_before = ReadNativeFile(dir_b / "local" / "user.bin");
  std::filesystem::copy_file(dir_a / "user.bin", dir_b / "user.bin",
                            std::filesystem::copy_options::overwrite_existing);
  CHECK(ReadNativeFile(dir_b / "local" / "user.bin") == b_local_before);
  // Two genuine fresh sessions: import followed by a same-build cold restart.
  for (int launch = 0; launch != 2; ++launch) {
    EmbeddedCatalogSession b{dir_b, false};
    auto catalog = LoadApplication<WindowCatalog>(*b.domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    CHECK(catalog->persisted.list->rows.size() == 3);
    CHECK(catalog->persisted.main_window->layout_state->has_override);
    CHECK(catalog->persisted.main_window->layout_state->EffectiveRoot().padding == 23);
    CHECK(catalog->SelectedHolder().id() == second_holder_id);
    CHECK(catalog->SelectedHolder().id() != first_holder_id);
    CHECK(catalog->ResolveActiveWindow().id() == second_id);
    CHECK(!catalog->IsHolderWindowOpen(*AsHolder(catalog->persisted.list->rows[0])));
    CHECK(catalog->IsHolderWindowOpen(*AsHolder(catalog->persisted.list->rows[1])));
    CHECK(!catalog->IsHolderWindowOpen(*AsHolder(catalog->persisted.list->rows[2])));
    CHECK(catalog->MainClientViewport().width == 713);
    CHECK(catalog->MainClientViewport().height == 887);
    auto const& device = *catalog->persisted.device_state;
    CHECK(device.environment.message_font.family == "DEVICE-B-LOCAL-ONLY");
    CHECK(device.appearance.theme == ui::UiThemeMode::kLight);
    CHECK(!device.appearance.soften_dark);
    CHECK(catalog->persisted.locale->language_index() == 0);
    auto const* placement = device.PlacementFor(second_id);
    CHECK(placement);
    CHECK(placement->preferred_monitor == "monitor-b");
    CHECK(placement->frame_dip == (ui::UiDisplayRect{31, -119, 421, 717}));
    CHECK(catalog->PresentationState().child_viewports.size() == 1);
    CHECK(catalog->PresentationState().child_viewports.front().window_id == second_id);
    CHECK(catalog->PresentationState().child_viewports.front().viewport.width == 421);
    CHECK(catalog->PresentationState().list_scroll_anchor ==
          (ui::UiListScrollAnchor{second_holder_id, 13}));
    if (!compact) {
      CHECK(!catalog->PresentationState().journal.empty());
      CHECK(!device.journal.empty());
    }
    FlushShutdownCatalog(*catalog, b.disk, b.local, dir_b);
  }
  // An imported USER may omit the device's anchor referent. Retain that LOCAL
  // preference through two cold sessions, then resolve it when USER returns.
  auto const before_missing = ReadNativeFile(dir_b / "local" / "user.bin");
  std::filesystem::copy_file(dir_missing / "user.bin", dir_b / "user.bin",
                            std::filesystem::copy_options::overwrite_existing);
  CHECK(ReadNativeFile(dir_b / "local" / "user.bin") == before_missing);
  for (int launch = 0; launch != 2; ++launch) {
    EmbeddedCatalogSession b{dir_b, false};
    auto catalog = LoadApplication<WindowCatalog>(*b.domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    CHECK(catalog->persisted.list->rows.size() == 1);
    auto& presentation = catalog->PresentationState();
    CHECK(presentation.list_scroll_anchor == (ui::UiListScrollAnchor{second_holder_id, 13}));
    auto const generation = presentation.Generation();
    catalog->SubmitListScrollFromUi({second_holder_id, 99});
    CHECK(presentation.Generation() == generation);
    FlushShutdownCatalog(*catalog, b.disk, b.local, dir_b);
  }
  std::filesystem::copy_file(dir_a / "user.bin", dir_b / "user.bin",
                            std::filesystem::copy_options::overwrite_existing);
  {
    EmbeddedCatalogSession b{dir_b, false};
    auto catalog = LoadApplication<WindowCatalog>(*b.domain, CatalogId());
    PrepareWindowCatalogForRun(*catalog);
    auto& presentation = catalog->PresentationState();
    configure_history(presentation);
    CHECK(presentation.list_scroll_anchor == (ui::UiListScrollAnchor{second_holder_id, 13}));
    catalog->SubmitSelectionByIdFromUi(second_holder_id);
    ui::UiListScrollAnchor const after_delete{catalog->persisted.list->rows[2].id(), 0};
    catalog->DeleteSelected();
    CHECK(presentation.list_scroll_anchor == after_delete);
    auto const generation = presentation.Generation();
    catalog->SubmitListScrollFromUi({second_holder_id, 13});
    CHECK(presentation.Generation() == generation);
    CHECK(presentation.TryReplayFromBase());
    CHECK(presentation.list_scroll_anchor == after_delete);
    FlushShutdownCatalog(*catalog, b.disk, b.local, dir_b);
  }
  std::cout << "WINDOW_CATALOG_TWO_DEVICE_NATIVE_TRANSFER ok compact=" << compact << '\n';
}

}  // namespace
}  // namespace apptraverse::test

int main() {
  apptraverse::EnsureWindowCatalogGraphRegistration();
  apptraverse::test::RunSnapshotVisitsEachLayerOnce();
  apptraverse::test::RunBoundaryScenario();
  apptraverse::test::RunExistingUserNoWriteUntilBoundary();
  apptraverse::test::RunSessionIsolation();
  apptraverse::test::RunClientLocalPartitionAndColdLoad();
  for (bool compact : {false, true})
    apptraverse::test::RunTwoDeviceFileTransferAndSameBuildRestart(compact);
  std::cout << "ALL_USER_PERSISTENCE_SCENARIOS_OK\n";
  return 0;
}
