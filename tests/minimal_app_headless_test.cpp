#include <algorithm>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <optional>
#include <set>
#include <string_view>
#include <thread>
#include <vector>

#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "aether-objects/obj/domain.h"

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/application_model_session.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/directory_domain_storage.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/distill.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/node.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_localization_string.h"
#include "apptraverse/ui/ui_locale_settings.h"
#include "apptraverse/ui/ui_string.h"
#include "apptraverse/ui/ui_push_button.h"
#include "apptraverse/ui/ui_push_button_presenter.h"
#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"
#include "apptraverse/ui/ui_presenters.h"

#include "minimal_app_controls.h"
#include "minimal_app_persistence.h"
#include "minimal_app_prepare.h"
#include "minimal_app_graph_headless.h"
#include "minimal_app_persistence.h"
#include "minimal_app_window_events.h"
#include "minimal_application.h"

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

using example::minimal::BootstrapMinimalApplicationProfileIfAbsent;
using example::minimal::BuildHeadlessMinimalApplicationGraph;
using example::minimal::MakeMinimalLabel;
using example::minimal::MinimalApplication;
using example::minimal::MinimalApplicationRootId;
using example::minimal::MinimalApplyButton;
using example::minimal::MinimalApplyButtonId;
using example::minimal::MinimalAuxiliaryCloserButton;
using example::minimal::MinimalAuxiliaryCloserId;
using example::minimal::MinimalAuxiliaryOpenerButton;
using example::minimal::MinimalAuxiliaryOpenerId;
using example::minimal::MinimalAuxiliaryWindowId;
using example::minimal::MinimalLocaleId;
using example::minimal::MinimalMainWindowId;
using example::minimal::MinimalPresenterId;
using example::minimal::PersistMinimalApplication;
using example::minimal::PersistMinimalApplicationEmbeddedUserOverlay;
using example::minimal::PrepareMinimalApplicationForRun;

constexpr std::int32_t kInitialX = 120;
constexpr std::int32_t kInitialY = 80;
constexpr std::int32_t kInitialW = 640;
constexpr std::int32_t kInitialH = 480;
constexpr std::int32_t kReportedX = 33;
constexpr std::int32_t kReportedY = 44;
constexpr std::int32_t kReportedW = 700;
constexpr std::int32_t kReportedH = 500;
constexpr std::int32_t kSecondSessionX = 50;
constexpr std::int32_t kSecondSessionY = 60;
constexpr std::int32_t kSecondSessionW = 720;
constexpr std::int32_t kSecondSessionH = 520;

std::size_t CountJournalEventsWithClass(Node const& node,
                                        std::uint32_t class_id) {
  std::size_t count = 0;
  for (auto const& entry : node.journal) {
    if (entry.event && entry.event->GetClassId() == class_id) {
      ++count;
    }
  }
  return count;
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

ui::UiDesktopWindow& UiMainWindow(MinimalApplication& application) {
  application.main_window.Load();
  CHECK(application.main_window.is_valid());
  return *application.main_window;
}

ui::UiDesktopWindowPresenter& UiMainPresenter(MinimalApplication& application) {
  ui::UiDesktopWindow& window = UiMainWindow(application);
  window.presenter.Load();
  CHECK(window.presenter.is_valid());
  return static_cast<ui::UiDesktopWindowPresenter&>(*window.presenter);
}

ui::UiPushButtonPresenter& UiApplyButtonPresenter(MinimalApplication& application) {
  ui::UiDesktopWindow& window = UiMainWindow(application);
  auto presenter = ui::UiPushButtonPresenter::ptr::Declare(
      ae::CreateWith{*application.domain}.with_id(
          example::minimal::MinimalApplyButtonPresenterId()));
  presenter.Load();
  CHECK(presenter.is_valid());
  CHECK(presenter->button.id() == example::minimal::MinimalApplyButtonId());
  return *presenter;
}

ui::UiListContainerPresenter& UiRowListPresenter(MinimalApplication& application) {
  ui::UiDesktopWindow& window = UiMainWindow(application);
  (void)window;
  auto presenter = ui::UiListContainerPresenter::ptr::Declare(
      ae::CreateWith{*application.domain}.with_id(
          example::minimal::MinimalRowListPresenterId()));
  presenter.Load();
  CHECK(presenter.is_valid());
  CHECK(presenter->container.id() == example::minimal::MinimalRowListId());
  return *presenter;
}

example::minimal::MinimalAppList& ModelRowList(MinimalApplication& application) {
  application.row_list.Load();
  CHECK(application.row_list.is_valid());
  return *application.row_list;
}

void PumpModelWork(std::deque<ModelObjectProxy::ModelWork>& deferred,
                   ae::Domain& model_domain) {
  while (!deferred.empty()) {
    auto work = std::move(deferred.front());
    deferred.pop_front();
    work(model_domain);
  }
}

std::vector<std::uint8_t> SerializeStructuralRoot(Node const& model_root) {
  ByteSink structural;
  SerializeStructuralNodePublication(model_root, structural);
  return structural.bytes;
}

void PumpModelWorkAndApplyStructural(
    std::deque<ModelObjectProxy::ModelWork>& deferred,
    ae::Domain& model_domain, Node const& model_root,
    ApplicationUiSession& session) {
  PumpModelWork(deferred, model_domain);
  session.ApplyStructural(SerializeStructuralRoot(model_root));
}

ui::UiLocalizationString& WindowTitleMirror(MinimalApplication& ui_app) {
  ui::UiDesktopWindow& window = UiMainWindow(ui_app);
  window.presenter.Load();
  CHECK(window.presenter->title.is_valid());
  return *window.presenter->title;
}

struct PublicationWaiter {
  std::mutex mu;
  std::condition_variable cv;
  int pending{0};
  ApplicationPublicationKind kind{ApplicationPublicationKind::Initial};
};

ApplicationPublicationKind WaitPublication(PublicationWaiter& waiter) {
  std::unique_lock<std::mutex> lock{waiter.mu};
  waiter.cv.wait(lock, [&] { return waiter.pending > 0; });
  --waiter.pending;
  return waiter.kind;
}

std::filesystem::path TestProfileDir() {
  auto const dir = std::filesystem::temp_directory_path() /
                   "apptraverse_test" / "minimal_app_headless_cold";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir, ec);
  return dir;
}

std::filesystem::path EmbeddedUserProfileDir() {
  auto const dir = std::filesystem::temp_directory_path() /
                   "apptraverse_test" / "minimal_app_embedded_user_only";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir, ec);
  return dir;
}

struct LayerKey {
  ae::ObjId::Type object_id{};
  std::uint32_t class_id{};
  std::uint8_t version{};
};

bool LayerKeyLess(LayerKey const& a, LayerKey const& b) {
  if (a.object_id != b.object_id) {
    return a.object_id < b.object_id;
  }
  if (a.class_id != b.class_id) {
    return a.class_id < b.class_id;
  }
  return a.version < b.version;
}

void PersistDistilledMinimalGraphForEmbed(
    ae::Domain& domain, example::minimal::MinimalApplication::ptr application) {
  ae::Ptr<example::minimal::MinimalApplication> root = application.Load();
  SaveDistilledRoot(*root);
  std::vector<Node*> nodes;
  CollectReachableNodes(*root, nodes);
  for (Node* node : nodes) {
    if (node->base.is_valid()) {
      node->base.Save();
    }
  }
  root->main_window.Save();
  if (root->main_window.is_valid()) {
    ae::Ptr<ui::UiDesktopWindow> window = root->main_window.Load();
    if (window->presenter.is_valid()) {
      window->presenter.Save();
    }
  }
  ae::DomainGraph graph{&domain};
  (void)graph.SaveRoot(root, example::minimal::MinimalApplicationRootId());
}

struct OwnedEmbeddedMinimalGraph {
  std::vector<std::vector<std::uint8_t>> owned_bytes;
  std::vector<EmbeddedDistilledLayerRecord> layer_records;
  std::vector<EmbeddedObjectScopeRecord> scopes;
  EmbeddedDistilledGraph graph{};
};

OwnedEmbeddedMinimalGraph BuildEmbeddedMinimalGraphFromDistillStorage(
    ae::RamDomainStorage const& storage) {
  struct Row {
    LayerKey key;
    ae::ObjectData const* bytes{};
  };
  std::vector<Row> rows;
  for (auto const& [obj_id, class_map_opt] : storage.state) {
    if (!class_map_opt) {
      continue;
    }
    for (auto const& [class_id, version_map] : *class_map_opt) {
      for (auto const& [version, bytes] : version_map) {
        rows.push_back(Row{.key = {.object_id = obj_id.id(),
                                   .class_id = class_id,
                                   .version = version},
                           .bytes = &bytes});
      }
    }
  }
  std::sort(rows.begin(), rows.end(),
            [](Row const& a, Row const& b) { return LayerKeyLess(a.key, b.key); });

  OwnedEmbeddedMinimalGraph out;
  out.layer_records.reserve(rows.size());
  out.owned_bytes.reserve(rows.size());
  for (Row const& row : rows) {
    out.owned_bytes.push_back(*row.bytes);
    std::vector<std::uint8_t> const& copy = out.owned_bytes.back();
    out.layer_records.push_back(
        EmbeddedDistilledLayerRecord{.object_id = row.key.object_id,
                                     .class_id = row.key.class_id,
                                     .version = row.key.version,
                                     .bytes = copy.data(),
                                     .size = copy.size()});
  }
  for (auto const& [id, _] : storage.state) {
    if (auto scope = storage.ReadObjectScope(id))
      out.scopes.push_back({id.id(), scope->root_id.id(), scope->parent_root_id.id(), scope->is_constant});
  }
  out.graph.object_scopes = out.scopes.data();
  out.graph.object_scope_count = out.scopes.size();
  out.graph.root_object_id = example::minimal::MinimalApplicationRootId().id();
  auto const& constants = example::minimal::MinimalEventPrefabIds();
  out.graph.supply_constant_ids = {constants.data(), constants.size()};
  out.graph.layers = out.layer_records.data();
  out.graph.layer_count = out.layer_records.size();
  return out;
}

OwnedEmbeddedMinimalGraph DistillHeadlessMinimalAppEmbeddedGraph() {
  ae::RamDomainStorage distill_storage;
  ae::Domain domain{distill_storage};
  auto application = BuildHeadlessMinimalApplicationGraph(domain);
  FinalizeDistilledGraph(*application);
  PersistDistilledMinimalGraphForEmbed(domain, application);
  return BuildEmbeddedMinimalGraphFromDistillStorage(distill_storage);
}

ae::RamDomainStorage::ObjClassData ReferenceEmbeddedBackingSnapshot(
    EmbeddedDistilledGraph const& graph) {
  ae::RamDomainStorage reference;
  InstallEmbeddedDistilledBacking(reference, graph);
  return reference.state;
}

void ExpectEmbeddedBackingUnchanged(
    EmbeddedDistilledGraph const& graph,
    ae::RamDomainStorage::ObjClassData const& reference) {
  ae::RamDomainStorage probe;
  InstallEmbeddedDistilledBacking(probe, graph);
  CHECK(probe.state == reference);
}

void TestMinimalAppEmbeddedBackingUserHeadlessE2e() {
  OwnedEmbeddedMinimalGraph owned = DistillHeadlessMinimalAppEmbeddedGraph();
  EmbeddedDistilledGraph const& graph = owned.graph;
  ae::RamDomainStorage::ObjClassData const reference_backing =
      ReferenceEmbeddedBackingSnapshot(graph);

  std::filesystem::path const user_dir = EmbeddedUserProfileDir();
  CHECK(std::filesystem::is_empty(user_dir));

  {
    DirectoryDomainStorage user_storage{user_dir};
    ApplicationModelRuntime runtime;
    PublicationWaiter waiter;
    std::unique_ptr<ApplicationUiSession> ui_session;
    int session_result = 1;

    ModelObjectProxy model_proxy{[&runtime](ModelObjectProxy::ModelWork work) {
      runtime.Post(std::move(work));
    }};

    ApplicationModelSessionHooks<MinimalApplication> hooks;
    hooks.prepare = [&](MinimalApplication& application) {
      PrepareMinimalApplicationForRun(application);
      ui::UiDesktopWindow& window = UiMainWindow(application);
      CHECK(window.x() == kInitialX);
      CHECK(window.y() == kInitialY);
      CHECK(window.client_width() == kInitialW);
      CHECK(window.client_height() == kInitialH);
    };
    hooks.persist = [&](MinimalApplication& application) -> int {
      return PersistMinimalApplicationEmbeddedUserOverlay(application,
                                                          user_storage);
    };

    std::thread model_thread{[&] {
      session_result = RunEmbeddedApplicationModelSession(
          user_storage, graph, runtime,
          [&](ApplicationPublicationKind kind) {
            {
              std::lock_guard<std::mutex> lock{waiter.mu};
              waiter.kind = kind;
              ++waiter.pending;
            }
            waiter.cv.notify_one();
          },
          hooks);
    }};

    CHECK(WaitPublication(waiter) == ApplicationPublicationKind::Initial);
    std::vector<std::uint8_t> initial_bytes = runtime.TakePublishedCopy();
    runtime.NotifyPublicationConsumed();
    ui_session = std::make_unique<ApplicationUiSession>(initial_bytes, nullptr,
                                                        model_proxy);
    MinimalApplication& ui_app =
        static_cast<MinimalApplication&>(ui_session->root());
    ui::UiDesktopWindow& ui_window = UiMainWindow(ui_app);
    CHECK(ui_window.obj_id == MinimalMainWindowId());
    CHECK(ui_window.presenter.id() == MinimalPresenterId());

    UiMainPresenter(ui_app).SubmitFrameFromNative(kReportedX, kReportedY,
                                                  kReportedW, kReportedH, true);

    CHECK(WaitPublication(waiter) == ApplicationPublicationKind::Incremental);
    std::vector<std::uint8_t> incremental_bytes = runtime.TakePublishedCopy();
    runtime.NotifyPublicationConsumed();
    ui_session->ApplyStructural(incremental_bytes);
    CHECK(ui_window.x() == kReportedX);
    CHECK(ui_window.y() == kReportedY);
    CHECK(ui_window.client_width() == kReportedW);
    CHECK(ui_window.client_height() == kReportedH);

    runtime.RequestStop();
    model_thread.join();
    ui_session.reset();

    CHECK(session_result == 0);
    CHECK(!std::filesystem::is_empty(user_dir));
    ExpectEmbeddedBackingUnchanged(graph, reference_backing);
  }

  {
    DirectoryDomainStorage user_storage{user_dir};
    ApplicationModelRuntime runtime;
    PublicationWaiter waiter;
    int session_result = 1;
    bool prepare_ran = false;

    ApplicationModelSessionHooks<MinimalApplication> hooks;
    hooks.prepare = [&](MinimalApplication& application) {
      prepare_ran = true;
      PrepareMinimalApplicationForRun(application);
      ui::UiDesktopWindow& window = UiMainWindow(application);
      CHECK(window.x() == kReportedX);
      CHECK(window.y() == kReportedY);
      CHECK(window.client_width() == kReportedW);
      CHECK(window.client_height() == kReportedH);
    };
    hooks.persist = [&](MinimalApplication& application) -> int {
      return PersistMinimalApplicationEmbeddedUserOverlay(application,
                                                          user_storage);
    };

    std::thread model_thread{[&] {
      session_result = RunEmbeddedApplicationModelSession(
          user_storage, graph, runtime,
          [&](ApplicationPublicationKind kind) {
            if (kind == ApplicationPublicationKind::Initial) {
              {
                std::lock_guard<std::mutex> lock{waiter.mu};
                waiter.kind = kind;
                ++waiter.pending;
              }
              waiter.cv.notify_one();
              runtime.TakePublishedCopy();
              runtime.NotifyPublicationConsumed();
              runtime.RequestStop();
            }
          },
          hooks);
    }};

    CHECK(WaitPublication(waiter) == ApplicationPublicationKind::Initial);
    model_thread.join();
    CHECK(session_result == 0);
    CHECK(prepare_ran);
    ExpectEmbeddedBackingUnchanged(graph, reference_backing);
  }
}

void TestMinimalAppHeadlessSessionE2e() {

  std::filesystem::path const profile_dir = TestProfileDir();
  {
    DirectoryDomainStorage bootstrap_storage{profile_dir};
    ae::Domain bootstrap_domain{bootstrap_storage};
    auto application = BuildHeadlessMinimalApplicationGraph(bootstrap_domain);
    FinalizeDistilledGraph(*application);
    SaveDistilledRoot(*application);
  }

  bool persist_save_failed = false;
  std::size_t native_frame_events_at_incremental = 0;

  // --- First model session: load, UI mirror, frame command, persist ---
  {
    DirectoryDomainStorage session_storage{profile_dir};
    ApplicationModelRuntime runtime;
    PublicationWaiter waiter;
    std::unique_ptr<ApplicationUiSession> ui_session;
    int session_result = 1;

    ModelObjectProxy model_proxy{[&runtime](ModelObjectProxy::ModelWork work) {
      runtime.Post(std::move(work));
    }};

    ApplicationModelSessionHooks<MinimalApplication> hooks;
    hooks.prepare = [](MinimalApplication& application) {
      PrepareMinimalApplicationForRun(application);
    };
    hooks.before_incremental = [&](MinimalApplication& application) {
      ui::UiDesktopWindow& window = UiMainWindow(application);
      CHECK(window.x() == kReportedX);
      CHECK(window.y() == kReportedY);
      CHECK(window.client_width() == kReportedW);
      CHECK(window.client_height() == kReportedH);
      native_frame_events_at_incremental = CountJournalEventsWithClass(
          window, ui::ReportUiDesktopWindowFrameFromNativeEvent::kClassId);
      CHECK(native_frame_events_at_incremental == 0);
      CHECK(window.journal.empty());
      auto const& base = static_cast<ui::UiDesktopWindow const&>(*window.base);
      CHECK(base.x() == kReportedX);
      CHECK(base.y() == kReportedY);
      CHECK(base.client_width() == kReportedW);
      CHECK(base.client_height() == kReportedH);
    };
    hooks.persist = [&](MinimalApplication& application) -> int {
      session_storage.BeginSaveSession();
      ui::SavePresentedWindow(application.main_window);
      MinimalApplication::ptr::MakeFromThis(&application).Save();
      persist_save_failed = session_storage.SaveSessionHadFailure();
      return persist_save_failed ? 1 : 0;
    };

    std::thread model_thread{[&] {
      session_result = RunApplicationModelSession(
          session_storage, MinimalApplicationRootId(), runtime,
          [&](ApplicationPublicationKind kind) {
            {
              std::lock_guard<std::mutex> lock{waiter.mu};
              waiter.kind = kind;
              ++waiter.pending;
            }
            waiter.cv.notify_one();
          },
          hooks);
    }};

    CHECK(WaitPublication(waiter) == ApplicationPublicationKind::Initial);
    std::vector<std::uint8_t> initial_bytes = runtime.TakePublishedCopy();
    runtime.NotifyPublicationConsumed();
    ui_session = std::make_unique<ApplicationUiSession>(initial_bytes, nullptr,
                                                        model_proxy);
    MinimalApplication& ui_app =
        static_cast<MinimalApplication&>(ui_session->root());
    ui::UiDesktopWindow& ui_window = UiMainWindow(ui_app);
    CHECK(ui_window.obj_id == MinimalMainWindowId());
    CHECK(ui_window.presenter.id() == MinimalPresenterId());
    CHECK(ui_window.x() == kInitialX);
    CHECK(ui_window.y() == kInitialY);
    CHECK(ui_window.client_width() == kInitialW);
    CHECK(ui_window.client_height() == kInitialH);

    UiMainPresenter(ui_app).SubmitFrameFromNative(kReportedX, kReportedY,
                                                  kReportedW, kReportedH, true);

    CHECK(WaitPublication(waiter) == ApplicationPublicationKind::Incremental);
    std::vector<std::uint8_t> incremental_bytes = runtime.TakePublishedCopy();
    runtime.NotifyPublicationConsumed();
    CHECK(ui_window.x() == kInitialX);
    CHECK(ui_window.y() == kInitialY);
    CHECK(ui_window.client_width() == kInitialW);
    CHECK(ui_window.client_height() == kInitialH);

    ui_session->ApplyStructural(incremental_bytes);
    CHECK(ui_window.x() == kReportedX);
    CHECK(ui_window.y() == kReportedY);
    CHECK(ui_window.client_width() == kReportedW);
    CHECK(ui_window.client_height() == kReportedH);

    runtime.RequestStop();
    model_thread.join();
    ui_session.reset();

    CHECK(session_result == 0);
    CHECK(!persist_save_failed);
    CHECK(native_frame_events_at_incremental == 0);
  }

  // --- Second model session: cold LoadApplication only, new runtime/UI ---
  DirectoryDomainStorage cold_storage{profile_dir};
  ApplicationModelRuntime cold_runtime;
  PublicationWaiter cold_waiter;
  std::unique_ptr<ApplicationUiSession> cold_ui_session;
  int cold_session_result = 1;

  ModelObjectProxy cold_proxy{
      [&cold_runtime](ModelObjectProxy::ModelWork work) {
        cold_runtime.Post(std::move(work));
      }};

  ApplicationModelSessionHooks<MinimalApplication> cold_hooks;
  cold_hooks.prepare = [&](MinimalApplication& application) {
    PrepareMinimalApplicationForRun(application);
    ui::UiDesktopWindow& window = UiMainWindow(application);
    CHECK(window.x() == kReportedX);
    CHECK(window.y() == kReportedY);
    CHECK(window.client_width() == kReportedW);
    CHECK(window.client_height() == kReportedH);
    CHECK(window.obj_id == MinimalMainWindowId());
    CHECK(window.presenter.id() == MinimalPresenterId());
    CHECK(window.journal.empty());
  };
  cold_hooks.before_incremental = [&](MinimalApplication& application) {
    ui::UiDesktopWindow& window = UiMainWindow(application);
    CHECK(window.x() == kSecondSessionX);
    CHECK(window.y() == kSecondSessionY);
    CHECK(window.client_width() == kSecondSessionW);
    CHECK(window.client_height() == kSecondSessionH);
    CHECK(window.journal.empty());
    auto const& base = static_cast<ui::UiDesktopWindow const&>(*window.base);
    CHECK(base.x() == kSecondSessionX);
    CHECK(base.y() == kSecondSessionY);
    CHECK(base.client_width() == kSecondSessionW);
    CHECK(base.client_height() == kSecondSessionH);
  };
  cold_hooks.persist = [&cold_storage](MinimalApplication& application) -> int {
    cold_storage.BeginSaveSession();
    ui::SavePresentedWindow(application.main_window);
    MinimalApplication::ptr::MakeFromThis(&application).Save();
    return cold_storage.SaveSessionHadFailure() ? 1 : 0;
  };

  std::thread cold_thread{[&] {
    cold_session_result = RunApplicationModelSession(
        cold_storage, MinimalApplicationRootId(), cold_runtime,
        [&](ApplicationPublicationKind kind) {
          {
            std::lock_guard<std::mutex> lock{cold_waiter.mu};
            cold_waiter.kind = kind;
            ++cold_waiter.pending;
          }
          cold_waiter.cv.notify_one();
        },
        cold_hooks);
  }};

  CHECK(WaitPublication(cold_waiter) == ApplicationPublicationKind::Initial);
  std::vector<std::uint8_t> cold_initial_bytes =
      cold_runtime.TakePublishedCopy();
  cold_runtime.NotifyPublicationConsumed();
  cold_ui_session = std::make_unique<ApplicationUiSession>(
      cold_initial_bytes, nullptr, cold_proxy);
  MinimalApplication& cold_ui_app =
      static_cast<MinimalApplication&>(cold_ui_session->root());
  ui::UiDesktopWindow& cold_ui_window = UiMainWindow(cold_ui_app);
  CHECK(cold_ui_window.obj_id == MinimalMainWindowId());
  CHECK(cold_ui_window.presenter.id() == MinimalPresenterId());
  CHECK(cold_ui_window.x() == kReportedX);
  CHECK(cold_ui_window.y() == kReportedY);
  CHECK(cold_ui_window.client_width() == kReportedW);
  CHECK(cold_ui_window.client_height() == kReportedH);

  UiMainPresenter(cold_ui_app)
      .SubmitFrameFromNative(kSecondSessionX, kSecondSessionY, kSecondSessionW,
                             kSecondSessionH, true);

  CHECK(WaitPublication(cold_waiter) ==
        ApplicationPublicationKind::Incremental);
  std::vector<std::uint8_t> cold_incremental_bytes =
      cold_runtime.TakePublishedCopy();
  cold_runtime.NotifyPublicationConsumed();
  CHECK(cold_ui_window.x() == kReportedX);
  CHECK(cold_ui_window.y() == kReportedY);
  CHECK(cold_ui_window.client_width() == kReportedW);
  CHECK(cold_ui_window.client_height() == kReportedH);

  cold_ui_session->ApplyStructural(cold_incremental_bytes);
  CHECK(cold_ui_window.x() == kSecondSessionX);
  CHECK(cold_ui_window.y() == kSecondSessionY);
  CHECK(cold_ui_window.client_width() == kSecondSessionW);
  CHECK(cold_ui_window.client_height() == kSecondSessionH);

  cold_runtime.RequestStop();
  cold_thread.join();
  cold_ui_session.reset();

  CHECK(cold_session_result == 0);
}

void TestMinimalAppHeadlessUiCommandE2e() {

  ae::RamDomainStorage model_storage;
  ae::Domain model_domain{model_storage};
  auto model_root = BuildHeadlessMinimalApplicationGraph(model_domain);

  std::deque<ModelObjectProxy::ModelWork> deferred;
  ModelObjectProxy proxy{[&](ModelObjectProxy::ModelWork work) {
    deferred.push_back(std::move(work));
  }};

  ByteSink initial;
  SerializeInitialPublication(*model_root, initial);
  ApplicationUiSession ui_session(initial.bytes, nullptr, proxy);

  MinimalApplication& ui_app =
      static_cast<MinimalApplication&>(ui_session.root());
  CHECK(WindowTitleMirror(ui_app).Resolve(0) == "Minimal App");
  ui_app.apply_button.Load();
  CHECK(ui_app.apply_button->enabled());
  MinimalApplication& model_app = *model_root;
  CHECK(ModelRowList(model_app).selection_index == -1);
  CHECK(ModelRowList(ui_app).selection_index == -1);

  UiRowListPresenter(ui_app).SubmitListRowSelectionChangedFromUi(1);
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(ModelRowList(model_app).selection_index == 1);
  CHECK(ModelRowList(ui_app).selection_index == 1);

  UiApplyButtonPresenter(ui_app).SimulateClickForTest();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(WindowTitleMirror(ui_app).Resolve(0) == "Applied");
  CHECK(ModelRowList(ui_app).selection_index == -1);
  CHECK(!ui_app.apply_button->enabled());

  UiRowListPresenter(ui_app).SubmitListRowSelectionChangedFromUi(0);
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(ModelRowList(ui_app).selection_index == 0);

  UiRowListPresenter(ui_app).SubmitListRowActivatedFromUi(0);
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(WindowTitleMirror(ui_app).Resolve(0) == "Activated Row A");
}

ui::UiLocalizationString& AuxiliaryWindowTitleMirror(MinimalApplication& app) {
  app.auxiliary.window.Load();
  CHECK(app.auxiliary.window.is_valid());
  app.auxiliary.window->presenter.Load();
  CHECK(app.auxiliary.window->presenter.is_valid());
  auto& presenter = static_cast<ui::UiDesktopWindowPresenter&>(
      *app.auxiliary.window->presenter);
  CHECK(presenter.title.is_valid());
  return *presenter.title;
}

ui::UiListContainer& ModelAuxiliaryRowList(MinimalApplication& app) {
  app.auxiliary.row_list.Load();
  CHECK(app.auxiliary.row_list.is_valid());
  return *app.auxiliary.row_list;
}

ui::UiListContainer& UiAuxiliaryRowList(MinimalApplication& app) {
  app.auxiliary.row_list.Load();
  CHECK(app.auxiliary.row_list.is_valid());
  return *app.auxiliary.row_list;
}

ui::UiListContainerPresenter& UiAuxiliaryRowListPresenter(
    MinimalApplication& app) {
  app.auxiliary.presenters.row_list.Load();
  CHECK(app.auxiliary.presenters.row_list.is_valid());
  return *app.auxiliary.presenters.row_list;
}

ui::UiPushButtonPresenter& UiAuxiliaryApplyButtonPresenter(
    MinimalApplication& app) {
  app.auxiliary.presenters.apply_button.Load();
  CHECK(app.auxiliary.presenters.apply_button.is_valid());
  CHECK(app.auxiliary.presenters.apply_button->button.id() ==
        example::minimal::MinimalAuxiliaryApplyButtonId());
  return *app.auxiliary.presenters.apply_button;
}

ui::UiPushButtonPresenter& UiAuxiliaryCloserPresenter(
    MinimalApplication& app) {
  app.auxiliary.presenters.closer.Load();
  CHECK(app.auxiliary.presenters.closer.is_valid());
  return *app.auxiliary.presenters.closer;
}

ui::UiPushButtonPresenter& UiAuxiliaryOpenerPresenter(
    MinimalApplication& app) {
  app.presenters.auxiliary_opener.Load();
  CHECK(app.presenters.auxiliary_opener.is_valid());
  return *app.presenters.auxiliary_opener;
}

void CheckOpenCloseOwnerWiring(MinimalApplication& app, ae::Domain& domain) {
  ae::Ptr<ae::Obj> const opener_obj = domain.Find(MinimalAuxiliaryOpenerId());
  CHECK(opener_obj);
  auto& opener = static_cast<MinimalAuxiliaryOpenerButton&>(*opener_obj);
  CHECK(opener.application.is_valid());
  CHECK(opener.application.id() == app.obj_id);

  ae::Ptr<ae::Obj> const closer_obj = domain.Find(MinimalAuxiliaryCloserId());
  if (closer_obj) {
    auto& closer = static_cast<MinimalAuxiliaryCloserButton&>(*closer_obj);
    CHECK(closer.application.is_valid());
    CHECK(closer.application.id() == app.obj_id);
  }

  CHECK(!app.auxiliary.window.is_loaded());
}

void TestMinimalAppAuxiliaryPersistColdLoad() {

  std::filesystem::path const profile_dir =
      std::filesystem::temp_directory_path() / "minimal_app_aux_persist_test";
  std::error_code ec;
  std::filesystem::remove_all(profile_dir, ec);

  {
    DirectoryDomainStorage storage{profile_dir};
    ae::Domain domain{storage};
    auto application = BuildHeadlessMinimalApplicationGraph(domain);
    PrepareMinimalApplicationForRun(*application);
    application->OpenAuxiliaryWindow();
    CHECK(application->AuxiliaryIsOpen());
    CHECK(PersistMinimalApplication(*application, storage) == 0);
  }

  {
    DirectoryDomainStorage storage{profile_dir};
    ae::Domain domain{storage};
    auto application =
        LoadApplication<MinimalApplication>(domain, MinimalApplicationRootId());
    CHECK(application->AuxiliaryIsOpen());
    PrepareMinimalApplicationForRun(*application);
    application->auxiliary.window.Load();
    CHECK(application->auxiliary.window.is_valid());
    CHECK(application->auxiliary.window.is_loaded());
  }
}

void TestMinimalAppAuxiliaryCloseOpenHeadless() {

  ae::RamDomainStorage model_storage;
  ae::Domain model_domain{model_storage};
  auto model_root = BuildHeadlessMinimalApplicationGraph(model_domain);

  std::deque<ModelObjectProxy::ModelWork> deferred;
  ModelObjectProxy proxy{[&](ModelObjectProxy::ModelWork work) {
    deferred.push_back(std::move(work));
  }};

  ByteSink initial;
  SerializeInitialPublication(*model_root, initial);
  ApplicationUiSession ui_session(initial.bytes, nullptr, proxy);

  MinimalApplication& ui_app =
      static_cast<MinimalApplication&>(ui_session.root());
  MinimalApplication& model_app = *model_root;
  CHECK(!model_app.AuxiliaryIsOpen());
  CHECK(!ui_app.AuxiliaryIsOpen());
  CHECK(!ui_app.auxiliary.window.is_loaded());
  CHECK(!ui_app.domain->Find(example::minimal::MinimalAuxiliaryWindowId()));

  model_app.OpenAuxiliaryWindow();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(model_app.AuxiliaryIsOpen());
  CHECK(ui_app.AuxiliaryIsOpen());
  CHECK(AuxiliaryWindowTitleMirror(ui_app).Resolve(0) == "Detail Panel");

  // Selection goes presenter -> ModelObjectProxy -> Event -> structural
  // publication; the apply updates the existing mirror list and keeps the
  // live presenter.
  ui::UiListContainerPresenter* const aux_list_presenter =
      &UiAuxiliaryRowListPresenter(ui_app);
  ui::UiListContainer* const aux_list_mirror = &UiAuxiliaryRowList(ui_app);
  CHECK(aux_list_presenter->presentation_loaded);
  aux_list_presenter->SubmitListRowSelectionChangedFromUi(1);
  CHECK(UiAuxiliaryRowList(ui_app).selection_index == -1);
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(ModelAuxiliaryRowList(model_app).selection_index == 1);
  CHECK(UiAuxiliaryRowList(ui_app).selection_index ==
        ModelAuxiliaryRowList(model_app).selection_index);
  CHECK(&UiAuxiliaryRowList(ui_app) == aux_list_mirror);
  CHECK(&UiAuxiliaryRowListPresenter(ui_app) == aux_list_presenter);
  CHECK(aux_list_presenter->presentation_loaded);
  CHECK(ModelRowList(model_app).selection_index == -1);

  UiApplyButtonPresenter(ui_app).SimulateClickForTest();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(WindowTitleMirror(ui_app).Resolve(0) == "Applied");
  CHECK(UiAuxiliaryRowList(ui_app).selection_index == 1);
  CHECK(AuxiliaryWindowTitleMirror(ui_app).Resolve(0) == "Detail Panel");

  UiAuxiliaryApplyButtonPresenter(ui_app).NotifyClickedFromUi();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(ModelAuxiliaryRowList(model_app).selection_index == -1);
  CHECK(UiAuxiliaryRowList(ui_app).selection_index == -1);
  CHECK(AuxiliaryWindowTitleMirror(ui_app).Resolve(0) == "Applied");
  ui_app.auxiliary.apply_button.Load();
  CHECK(ui_app.auxiliary.apply_button.is_valid());
  CHECK(!ui_app.auxiliary.apply_button->enabled());
  model_app.auxiliary.apply_button.Load();
  CHECK(model_app.auxiliary.apply_button.is_valid());
  CHECK(!model_app.auxiliary.apply_button->enabled());

  UiAuxiliaryCloserPresenter(ui_app).NotifyClickedFromUi();
  UiAuxiliaryCloserPresenter(ui_app).NotifyClickedFromUi();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(!model_app.AuxiliaryIsOpen());
  CHECK(!ui_app.AuxiliaryIsOpen());

  UiAuxiliaryOpenerPresenter(ui_app).NotifyClickedFromUi();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(model_app.AuxiliaryIsOpen());
  CHECK(ui_app.AuxiliaryIsOpen());
  CHECK(UiAuxiliaryRowList(ui_app).selection_index == -1);
  CHECK(AuxiliaryWindowTitleMirror(ui_app).Resolve(0) == "Applied");
  ui_app.auxiliary.apply_button.Load();
  CHECK(!ui_app.auxiliary.apply_button->enabled());
}

void TestMinimalAppLazyDetailPublishesThroughModelRuntime() {
  auto const supply = DistillHeadlessMinimalAppEmbeddedGraph();
  ae::RamDomainStorage user;
  ae::RamDomainStorage local;
  ApplicationModelRuntime runtime;
  PublicationWaiter waiter;
  int session_result = 1;
  ApplicationModelSessionHooks<MinimalApplication> hooks;
  hooks.prepare = PrepareMinimalApplicationForRun;
  hooks.persist = example::minimal::SaveMinimalApplicationEmbeddedUserState;
  ModelObjectProxy proxy{[&](ModelObjectProxy::ModelWork work) {
    runtime.Post(std::move(work));
  }};
  std::thread worker{[&] {
    session_result = RunEmbeddedApplicationModelSession(
        user, local, supply.graph, runtime,
        [&](ApplicationPublicationKind kind) {
          {
            std::lock_guard<std::mutex> lock{waiter.mu};
            waiter.kind = kind;
            ++waiter.pending;
          }
          waiter.cv.notify_one();
        },
        hooks);
  }};
  auto next_publication = [&] {
    std::unique_lock<std::mutex> lock{waiter.mu};
    CHECK(waiter.cv.wait_for(lock, std::chrono::seconds{10},
                             [&] { return waiter.pending > 0; }));
    auto kind = waiter.kind;
    --waiter.pending;
    return kind;
  };
  CHECK(next_publication() == ApplicationPublicationKind::Initial);
  auto initial = runtime.TakePublishedCopy();
  runtime.NotifyPublicationConsumed();
  ApplicationUiSession session{initial, nullptr, proxy};
  auto& ui_app = static_cast<MinimalApplication&>(session.root());
  auto apply_incremental = [&] {
    CHECK(next_publication() == ApplicationPublicationKind::Incremental);
    auto bytes = runtime.TakePublishedCopy();
    runtime.NotifyPublicationConsumed();
    session.ApplyStructural(bytes);
  };

  proxy.Invoke(ui_app.obj_id, &MinimalApplication::SubmitViewport, 700, 400, 160, true);
  apply_incremental();
  CHECK(ui_app.PresentationState().viewport.width == 700);
  CHECK(ui_app.PresentationState().viewport.single_page);
  proxy.Invoke(ui_app.obj_id, &MinimalApplication::SubmitDesktopEnvironment, 120);
  apply_incremental();
  CHECK(ui_app.PresentationState().viewport.density_dpi == 120);
  CHECK(!ui_app.PresentationState().viewport.hosted);

  UiAuxiliaryOpenerPresenter(ui_app).NotifyClickedFromUi();
  apply_incremental();
  CHECK(ui_app.AuxiliaryIsOpen());
  CHECK(ui_app.auxiliary.apply_button->enabled());
  UiAuxiliaryRowListPresenter(ui_app).SubmitListRowSelectionChangedFromUi(1);
  apply_incremental();
  CHECK(UiAuxiliaryRowList(ui_app).selection_index == 1);
  UiAuxiliaryApplyButtonPresenter(ui_app).NotifyClickedFromUi();
  apply_incremental();
  CHECK(AuxiliaryWindowTitleMirror(ui_app).Resolve(0) == "Applied");
  CHECK(UiAuxiliaryRowList(ui_app).selection_index == -1);
  CHECK(!ui_app.auxiliary.apply_button->enabled());

  UiAuxiliaryCloserPresenter(ui_app).NotifyClickedFromUi();
  UiAuxiliaryCloserPresenter(ui_app).NotifyClickedFromUi();
  apply_incremental();
  CHECK(!ui_app.AuxiliaryIsOpen());
  UiAuxiliaryOpenerPresenter(ui_app).NotifyClickedFromUi();
  apply_incremental();
  CHECK(ui_app.AuxiliaryIsOpen());
  CHECK(!ui_app.auxiliary.apply_button->enabled());
  UiAuxiliaryRowListPresenter(ui_app).SubmitListRowSelectionChangedFromUi(0);
  apply_incremental();
  CHECK(UiAuxiliaryRowList(ui_app).selection_index == 0);

  runtime.RequestStop();
  worker.join();
  CHECK(session_result == 0);
}

void TestMinimalAppAuxiliaryCloseEmbeddedUserShutdownColdLoad() {

  std::filesystem::path const user_dir =
      std::filesystem::temp_directory_path() /
      "minimal_app_aux_close_embedded_user_test";
  std::error_code ec;
  std::filesystem::remove_all(user_dir, ec);

  ae::RamDomainStorage backing;
  {
    ae::Domain distill_domain{backing};
    auto distilled = BuildHeadlessMinimalApplicationGraph(distill_domain);
    PrepareMinimalApplicationForRun(*distilled);
    FinalizeDistilledGraph(*distilled);
    SaveDistilledRoot(*distilled);
  }

  DirectoryDomainStorage user_storage{user_dir};
  OverlayDomainStorage model_overlay{user_storage, backing, {}};
  ae::Domain model_domain{model_overlay};
  auto model_root = LoadApplication<MinimalApplication>(
      model_domain, MinimalApplicationRootId());
  PrepareMinimalApplicationForRun(*model_root);

  std::deque<ModelObjectProxy::ModelWork> deferred;
  ModelObjectProxy proxy{[&](ModelObjectProxy::ModelWork work) {
    deferred.push_back(std::move(work));
  }};

  ByteSink initial;
  SerializeInitialPublication(*model_root, initial);
  ApplicationUiSession ui_session(initial.bytes, nullptr, proxy);

  MinimalApplication& ui_app =
      static_cast<MinimalApplication&>(ui_session.root());
  MinimalApplication& model_app = *model_root;

  UiAuxiliaryOpenerPresenter(ui_app).NotifyClickedFromUi();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  UiAuxiliaryRowListPresenter(ui_app).SubmitListRowSelectionChangedFromUi(1);
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  UiApplyButtonPresenter(ui_app).SimulateClickForTest();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  UiAuxiliaryApplyButtonPresenter(ui_app).NotifyClickedFromUi();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(AuxiliaryWindowTitleMirror(ui_app).Resolve(0) == "Applied");

  UiAuxiliaryCloserPresenter(ui_app).NotifyClickedFromUi();
  PumpModelWorkAndApplyStructural(deferred, model_domain, model_app,
                                  ui_session);
  CHECK(!model_app.AuxiliaryIsOpen());
  CHECK(WindowTitleMirror(ui_app).Resolve(0) == "Applied");

  CHECK(PersistMinimalApplicationEmbeddedUserOverlay(model_app, user_storage) ==
        0);

  OverlayDomainStorage cold_overlay{user_storage, backing, {}};
  ae::Domain cold_domain{cold_overlay};
  auto cold_app =
      LoadApplication<MinimalApplication>(cold_domain, MinimalApplicationRootId());
  CHECK(cold_app->journal.empty());
  cold_app->main_window.Load();
  CHECK(cold_app->main_window->journal.empty());

  CheckOpenCloseOwnerWiring(*cold_app, cold_domain);
  PrepareMinimalApplicationForRun(*cold_app);
  CHECK(!cold_app->AuxiliaryIsOpen());
  cold_app->row_list.Load();
  cold_app->apply_button.Load();
  cold_app->row_list->window_title.Load();
  CHECK(cold_app->row_list->window_title->Resolve(0) == "Applied");

  cold_app->OpenAuxiliaryWindow();
  cold_app->auxiliary.window.Load();
  cold_app->auxiliary.window->presenter.Load();
  auto& aux_presenter = static_cast<ui::UiDesktopWindowPresenter&>(
      *cold_app->auxiliary.window->presenter);
  aux_presenter.title.Load();
  CHECK(aux_presenter.title->Resolve(0) == "Applied");
  CHECK(cold_app->auxiliary.window->journal.empty());
  cold_app->auxiliary.row_list.Load();
  CHECK(cold_app->auxiliary.row_list->journal.empty());
  CHECK(cold_app->auxiliary.row_list->selection_index == -1);
  cold_app->auxiliary.row_list->window_title.Load();
  CHECK(cold_app->auxiliary.row_list->window_title->journal.empty());
  CHECK(cold_app->auxiliary.row_list->window_title->Resolve(0) == "Applied");
}

void TestMinimalAppAuxiliaryCloseSessionUserFlushCold() {
  OwnedEmbeddedMinimalGraph owned = DistillHeadlessMinimalAppEmbeddedGraph();
  std::filesystem::path const user_dir =
      std::filesystem::temp_directory_path() /
      "minimal_app_aux_close_session_flush_cold";
  std::error_code ec;
  std::filesystem::remove_all(user_dir, ec);

  ae::ObjId aux_window_id{};
  ae::ObjId aux_presenter_id{};

  {
    DirectoryDomainStorage disk{user_dir};
    ae::RamDomainStorage backing;
    InstallEmbeddedDistilledBacking(backing, owned.graph);
    OverlayDomainStorage overlay{
        disk, backing, EmbeddedSupplyConstantIdSet(owned.graph)};
    ae::Domain domain{overlay};
    auto app = LoadApplication<MinimalApplication>(
        domain, MinimalApplicationRootId());
    PrepareMinimalApplicationForRun(*app);
    app->OpenAuxiliaryWindow();
    app->auxiliary.window.Load();
    ui::UiDesktopWindow& aux = *app->auxiliary.window;
    aux.SubmitFrameFromNative(77, 88, 400, 300, true);
    aux_window_id = aux.obj_id;
    aux_presenter_id = aux.presenter.id();
    app->NotifyAuxiliaryCloseFromUi(MinimalAuxiliaryWindowId().id());
    CHECK(app->auxiliary.window.is_valid());
    CHECK(!app->auxiliary.window.is_loaded());
    CHECK(!app->AuxiliaryIsOpen());
    CHECK(CountRegularFiles(user_dir) > 0);
  }

  {
    DirectoryDomainStorage cold_disk{user_dir};
    ae::RamDomainStorage cold_backing;
    InstallEmbeddedDistilledBacking(cold_backing, owned.graph);
    OverlayDomainStorage cold_overlay{
        cold_disk, cold_backing, EmbeddedSupplyConstantIdSet(owned.graph)};
    ae::Domain cold_domain{cold_overlay};
    auto cold_app = LoadApplication<MinimalApplication>(
        cold_domain, MinimalApplicationRootId());
    CHECK(cold_app->auxiliary.window.id() == aux_window_id);
    CHECK(!cold_app->AuxiliaryIsOpen());
    CHECK(!cold_app->auxiliary.window.is_loaded());
    cold_app->auxiliary.window.Load();
    ui::UiDesktopWindow& loaded = *cold_app->auxiliary.window;
    CHECK(loaded.x() == 77);
    CHECK(loaded.y() == 88);
    CHECK(loaded.restore_client_width() == 400);
    CHECK(loaded.restore_client_height() == 300);
    CHECK(loaded.presenter.is_valid());
    CHECK(!loaded.presenter.is_loaded());
    loaded.presenter.Load();
    CHECK(loaded.presenter.id() == aux_presenter_id);
  }
}

void TestMinimalAppAuxiliaryCloseRamUserShutdownCold() {
  OwnedEmbeddedMinimalGraph owned = DistillHeadlessMinimalAppEmbeddedGraph();
  std::filesystem::path const user_dir =
      std::filesystem::temp_directory_path() /
      "minimal_app_aux_close_ram_user_shutdown_cold";
  std::error_code ec;
  std::filesystem::remove_all(user_dir, ec);

  ae::ObjId aux_window_id{};
  ae::ObjId aux_presenter_id{};

  {
    ae::RamDomainStorage disk;
    ae::RamDomainStorage backing;
    InstallEmbeddedDistilledBacking(backing, owned.graph);
    OverlayDomainStorage overlay{
        disk, backing, EmbeddedSupplyConstantIdSet(owned.graph)};
    ae::Domain domain{overlay};
    auto app = LoadApplication<MinimalApplication>(
        domain, MinimalApplicationRootId());
    PrepareMinimalApplicationForRun(*app);
    app->OpenAuxiliaryWindow();
    app->auxiliary.window.Load();
    ui::UiDesktopWindow& aux = *app->auxiliary.window;
    aux.SubmitFrameFromNative(77, 88, 400, 300, true);
    aux_window_id = aux.obj_id;
    aux_presenter_id = aux.presenter.id();
    app->NotifyAuxiliaryCloseFromUi(MinimalAuxiliaryWindowId().id());
    CHECK(app->auxiliary.window.is_valid());
    CHECK(!app->auxiliary.window.is_loaded());
    CHECK(!app->AuxiliaryIsOpen());
    CHECK(CountRegularFiles(user_dir) == 0);
    CHECK(SaveMinimalApplicationEmbeddedUserState(*app) == 0);
    CHECK(CountRegularFiles(user_dir) == 0);
    CHECK(SaveUserStorageFile(disk, user_dir));
    CHECK(CountRegularFiles(user_dir) == 1);
  }

  {
    ae::RamDomainStorage cold_disk;
    CHECK(LoadUserStorageFile(cold_disk, user_dir));
    ae::RamDomainStorage cold_backing;
    InstallEmbeddedDistilledBacking(cold_backing, owned.graph);
    OverlayDomainStorage cold_overlay{
        cold_disk, cold_backing, EmbeddedSupplyConstantIdSet(owned.graph)};
    ae::Domain cold_domain{cold_overlay};
    auto cold_app = LoadApplication<MinimalApplication>(
        cold_domain, MinimalApplicationRootId());
    CHECK(cold_app->auxiliary.window.id() == aux_window_id);
    CHECK(!cold_app->AuxiliaryIsOpen());
    CHECK(!cold_app->auxiliary.window.is_loaded());
    cold_app->auxiliary.window.Load();
    ui::UiDesktopWindow& loaded = *cold_app->auxiliary.window;
    CHECK(loaded.x() == 77);
    CHECK(loaded.y() == 88);
    CHECK(loaded.restore_client_width() == 400);
    CHECK(loaded.restore_client_height() == 300);
    CHECK(loaded.presenter.is_valid());
    CHECK(!loaded.presenter.is_loaded());
    loaded.presenter.Load();
    CHECK(loaded.presenter.id() == aux_presenter_id);
  }
}

constexpr char kOpenerProbeLabel[] = "OpenerLabel-A1R1-probe";

enum class OpenerLabelState {
  kMissingOpener,
  kInvalidLabelRef,
  kValidLabelRefNotLoaded,
  kLoadedEmptyText,
  kLoadedText,
};

struct OpenerLabelProbe {
  OpenerLabelState state;
  std::string text;
};

OpenerLabelProbe ProbeOpenerLabel(MinimalApplication& app) {
  OpenerLabelProbe out{OpenerLabelState::kMissingOpener, {}};
  app.auxiliary_opener.Load();
  if (!app.auxiliary_opener) {
    return out;
  }
  if (!app.auxiliary_opener->label.is_valid()) {
    out.state = OpenerLabelState::kInvalidLabelRef;
    return out;
  }
  app.auxiliary_opener->label.Load();
  if (!app.auxiliary_opener->label) {
    out.state = OpenerLabelState::kValidLabelRefNotLoaded;
    return out;
  }
  out.text = app.auxiliary_opener->label->Resolve(0);
  out.state = out.text.empty() ? OpenerLabelState::kLoadedEmptyText
                               : OpenerLabelState::kLoadedText;
  return out;
}

void CheckOpenerLabelProbe(char const* stage, OpenerLabelProbe const& probe) {
  CHECK(probe.state == OpenerLabelState::kLoadedText);
  CHECK(probe.text == kOpenerProbeLabel);
  (void)stage;
}

MinimalApplication::ptr BuildHeadlessGraphWithOpenerProbeLabel(
    ae::Domain& domain) {
  auto application = BuildHeadlessMinimalApplicationGraph(domain);
  application->auxiliary_opener.Load();
  auto label = MakeMinimalLabel(domain, kOpenerProbeLabel);
  InitializeRuntimeNode(*label, *application->auxiliary_opener);
  application->auxiliary_opener->label = label;
  return application;
}

ae::Obj const* AsObj(ae::Obj const& obj) { return &obj; }

// row_list is referenced from the application, the apply button and the
// opener; main window and its presenter reference each other.
void CheckSharedRefsAndCycleIdentity(MinimalApplication& app) {
  CHECK(app.row_list.is_loaded());
  CHECK(app.apply_button.is_loaded());
  CHECK(app.auxiliary_opener.is_loaded());
  CHECK(app.apply_button->row_list.is_loaded());
  CHECK(app.auxiliary_opener->row_list.is_loaded());
  CHECK(AsObj(*app.apply_button->row_list) == AsObj(*app.row_list));
  CHECK(AsObj(*app.auxiliary_opener->row_list) == AsObj(*app.row_list));
  CHECK(app.auxiliary_opener->application.is_valid());
  CHECK(app.auxiliary_opener->application.id() == app.obj_id);

  CHECK(app.main_window.is_loaded());
  CHECK(app.main_window->presenter.is_loaded());
  CHECK(app.main_window->presenter->window.is_loaded());
  CHECK(AsObj(*app.main_window->presenter->window) ==
        AsObj(*app.main_window));

  CHECK(app.presenters.auxiliary_opener.is_loaded());
  CHECK(app.presenters.auxiliary_opener->button.is_loaded());
  CHECK(AsObj(*app.presenters.auxiliary_opener->button) ==
        AsObj(*app.auxiliary_opener));
  CHECK(app.auxiliary_opener->label.is_valid());
}

void TestMinimalAppProductionOpenerColdLoadInitialPublication() {

  std::filesystem::path const profile_dir =
      std::filesystem::temp_directory_path() /
      "minimal_app_production_opener_cold_pub_test";
  std::error_code ec;
  std::filesystem::remove_all(profile_dir, ec);

  BootstrapMinimalApplicationProfileIfAbsent(
      profile_dir,
      [](ae::Domain& domain) { return BuildHeadlessMinimalApplicationGraph(domain); });

  DirectoryDomainStorage model_storage{profile_dir};
  ae::Domain model_domain{model_storage};
  auto model_root =
      LoadApplication<MinimalApplication>(model_domain, MinimalApplicationRootId());
  CHECK(model_root->auxiliary_opener->label.is_valid());

  PrepareMinimalApplicationForRun(*model_root);
  ae::ObjId const model_label_id = model_root->auxiliary_opener->label.id();
  CHECK(model_label_id.is_valid());
  ByteSink initial;
  SerializeInitialPublication(*model_root, initial);

  CHECK(InitialPublicationPayloadHasLayer(
      initial.bytes, MinimalAuxiliaryOpenerId(), ui::UiPushButton::kClassId));
  CHECK(InitialPublicationPayloadContainsObject(initial.bytes, model_label_id));

  ae::RamDomainStorage ui_storage;
  ae::Domain ui_domain{ui_storage};
  ByteSource in;
  in.data = initial.bytes.data();
  in.size = initial.bytes.size();
  ae::Ptr<ae::Obj> ui_root = TryLoadInitialPublication(in, ui_domain, ui_storage);

  CHECK(ui_root);
  auto& ui_app = static_cast<MinimalApplication&>(*ui_root);
  CheckSharedRefsAndCycleIdentity(*model_root);
  CheckSharedRefsAndCycleIdentity(ui_app);
  CheckOpenCloseOwnerWiring(ui_app, ui_domain);
  ui_app.presenters.auxiliary_opener->button->label.Load();
  CHECK(ui_app.presenters.auxiliary_opener->button->label);
  CHECK(ui_app.presenters.auxiliary_opener->button->label->Resolve(0) ==
        "Open Detail");

  // The closed auxiliary window is a lazy ref: present in the mirror graph,
  // not materialized by the initial load.
  CHECK(ui_app.auxiliary.window.is_valid());
  CHECK(!ui_app.auxiliary.window.is_loaded());
  CHECK(!ui_domain.Find(example::minimal::MinimalAuxiliaryWindowId()));
}

void TestMinimalAppProductionOpenerInitialPublication() {

  ae::RamDomainStorage build_storage;
  ae::Domain build_domain{build_storage};
  auto built = BuildHeadlessMinimalApplicationGraph(build_domain);
  built->auxiliary_opener.Load();
  ae::ObjId const built_label_id = built->auxiliary_opener->label.id();
  CHECK(built_label_id.is_valid());

  PrepareMinimalApplicationForRun(*built);
  ByteSink initial;
  SerializeInitialPublication(*built, initial);

  ae::RamDomainStorage ui_storage;
  ae::Domain ui_domain{ui_storage};
  ByteSource in;
  in.data = initial.bytes.data();
  in.size = initial.bytes.size();
  ae::Ptr<ae::Obj> root = LoadInitialPublication(in, ui_domain, ui_storage);
  auto& ui_app = static_cast<MinimalApplication&>(*root);

  ui_app.presenters.auxiliary_opener.Load();
  ui_app.presenters.auxiliary_opener->button.Load();
  ui_app.presenters.auxiliary_opener->button->label.Load();
  CHECK(ui_app.presenters.auxiliary_opener->button->label);
  CHECK(ui_app.presenters.auxiliary_opener->button->label->Resolve(0) ==
        "Open Detail");
}

void TestMinimalAppProductionOpenerColdLoadBeforePrepare() {

  std::filesystem::path const profile_dir =
      std::filesystem::temp_directory_path() /
      "minimal_app_production_opener_cold_load_test";
  std::error_code ec;
  std::filesystem::remove_all(profile_dir, ec);

  ae::ObjId built_label_id{};
  BootstrapMinimalApplicationProfileIfAbsent(
      profile_dir, [&built_label_id](ae::Domain& domain) {
        auto built = BuildHeadlessMinimalApplicationGraph(domain);
        built->auxiliary_opener.Load();
        built_label_id = built->auxiliary_opener->label.id();
        CHECK(built_label_id.is_valid());
        return built;
      });

  DirectoryDomainStorage model_storage{profile_dir};
  ae::Domain model_domain{model_storage};
  auto model_root =
      LoadApplication<MinimalApplication>(model_domain, MinimalApplicationRootId());

  ae::Ptr<ae::Obj> const opener_obj = model_domain.Find(MinimalAuxiliaryOpenerId());
  CHECK(opener_obj);
  auto& opener = static_cast<MinimalAuxiliaryOpenerButton&>(*opener_obj);
  CHECK(opener.label.is_valid());
  CHECK(opener.label.id() == built_label_id);

  ae::Ptr<ae::Obj> const apply_obj = model_domain.Find(MinimalApplyButtonId());
  CHECK(apply_obj);
  auto& apply = static_cast<MinimalApplyButton&>(*apply_obj);
  CHECK(apply.label.is_valid());

  CheckOpenCloseOwnerWiring(*model_root, model_domain);
  CHECK(!model_domain.Find(MinimalAuxiliaryCloserId()));
  CHECK(model_root->auxiliary.closer.id() == MinimalAuxiliaryCloserId());
  auto closer = model_root->auxiliary.closer.Load();
  CHECK(closer && closer->application.id() == model_root.id());
  CHECK(!model_root->auxiliary.window.is_loaded());

  model_root->auxiliary_opener.Load();
  CHECK(model_root->auxiliary_opener->label.is_valid());
  CHECK(model_root->auxiliary_opener->label.id() == built_label_id);
  model_root->auxiliary_opener->label.Load();
  CHECK(model_root->auxiliary_opener->label->Resolve(0) == "Open Detail");
}

void TestMinimalAppOpenerLabelInInitialPublication() {

  std::filesystem::path const profile_dir =
      std::filesystem::temp_directory_path() /
      "minimal_app_opener_label_publication_test";
  std::error_code ec;
  std::filesystem::remove_all(profile_dir, ec);

  {
    ae::RamDomainStorage build_storage;
    ae::Domain build_domain{build_storage};
    auto built = BuildHeadlessGraphWithOpenerProbeLabel(build_domain);
    CheckOpenerLabelProbe("after_graph_build", ProbeOpenerLabel(*built));
  }

  BootstrapMinimalApplicationProfileIfAbsent(
      profile_dir, [](ae::Domain& domain) {
        return BuildHeadlessGraphWithOpenerProbeLabel(domain);
      });

  DirectoryDomainStorage model_storage{profile_dir};
  ae::Domain model_domain{model_storage};
  auto model_root =
      LoadApplication<MinimalApplication>(model_domain, MinimalApplicationRootId());

  CheckOpenerLabelProbe("after_load_before_prepare",
                        ProbeOpenerLabel(*model_root));

  PrepareMinimalApplicationForRun(*model_root);
  CheckOpenerLabelProbe("after_prepare_before_publication",
                        ProbeOpenerLabel(*model_root));

  ByteSink initial;
  SerializeInitialPublication(*model_root, initial);

  ae::RamDomainStorage ui_storage;
  ae::Domain ui_domain{ui_storage};
  ByteSource in;
  in.data = initial.bytes.data();
  in.size = initial.bytes.size();
  ae::Ptr<ae::Obj> root = LoadInitialPublication(in, ui_domain, ui_storage);
  auto& ui_app = static_cast<MinimalApplication&>(*root);

  CheckOpenerLabelProbe("ui_domain_after_publication",
                        ProbeOpenerLabel(ui_app));

  ui_app.presenters.auxiliary_opener.Load();
  CHECK(ui_app.presenters.auxiliary_opener.is_valid());
  ui_app.presenters.auxiliary_opener->button.Load();
  CHECK(ui_app.presenters.auxiliary_opener->button.is_valid());
  ui_app.presenters.auxiliary_opener->button->label.Load();
  CHECK(ui_app.presenters.auxiliary_opener->button->label);
  CHECK(ui_app.presenters.auxiliary_opener->button->label->Resolve(0) ==
        kOpenerProbeLabel);
}

void TestMinimalAppApplyCheckpointPersistColdLoad() {

  std::filesystem::path const profile_dir =
      std::filesystem::temp_directory_path() /
      "minimal_app_apply_checkpoint_persist_test";
  std::error_code ec;
  std::filesystem::remove_all(profile_dir, ec);

  {
    DirectoryDomainStorage storage{profile_dir};
    ae::Domain domain{storage};
    auto application = BuildHeadlessMinimalApplicationGraph(domain);
    PrepareMinimalApplicationForRun(*application);
    ModelRowList(*application).HandleListRowSelectionChanged(1);
    application->apply_button.Load();
    static_cast<example::minimal::MinimalApplyButton&>(*application->apply_button)
        .HandlePushButtonClicked();
    CHECK(ModelRowList(*application).selection_index == -1);
    CHECK(WindowTitleMirror(*application).Resolve(0) == "Applied");
    CHECK(!application->apply_button->enabled());
    CHECK(example::minimal::PersistMinimalApplication(*application, storage) == 0);
  }

  {
    DirectoryDomainStorage storage{profile_dir};
    ae::Domain domain{storage};
    auto application = LoadApplication<example::minimal::MinimalApplication>(
        domain, example::minimal::MinimalApplicationRootId());
    application->row_list.Load();
    application->apply_button.Load();
    application->row_list->window_title.Load();
    CHECK(application->row_list->selection_index == -1);
    CHECK(!application->apply_button->enabled());
    CHECK(application->row_list->window_title->Resolve(0) == "Applied");
  }
}

struct BilingualMinimalStrings {
  char const* apply_en;
  char const* apply_ru;
  char const* row_a_en;
  char const* row_a_ru;
  char const* row_b_en;
  char const* row_b_ru;
  char const* opener_en;
  char const* opener_ru;
  char const* title_en;
  char const* title_ru;
};

struct BilingualLabelIds {
  ae::ObjId en;
  ae::ObjId ru;
};

ui::UiLocalizationString::ptr MakeBilingualMinimalLabel(
    ae::Domain& domain, char const* en_utf8, char const* ru_utf8,
    BilingualLabelIds* ids) {
  auto label = ui::UiLocalizationString::ptr::Create(ae::CreateWith{domain});
  auto en = ui::UiString::ptr::Create(ae::CreateWith{domain});
  auto ru = ui::UiString::ptr::Create(ae::CreateWith{domain});
  en->utf8 = en_utf8;
  ru->utf8 = ru_utf8;
  en.Save();
  ru.Save();
  if (ids != nullptr) {
    ids->en = en->obj_id;
    ids->ru = ru->obj_id;
  }
  label->strings = {
      ui::UiString::ptr::Declare(
          ae::CreateWith{domain}
              .with_id(en->obj_id)
              .with_flags(ae::ObjFlags::kUnloadedByDefault)),
      ui::UiString::ptr::Declare(
          ae::CreateWith{domain}
              .with_id(ru->obj_id)
              .with_flags(ae::ObjFlags::kUnloadedByDefault)),
  };
  ui::UiLocalizationString::ptr::MakeFromThis(&*label).Save();
  return label;
}

void CommitActiveLanguage(ae::Domain& domain, int language_index) {
  auto locale = ui::UiLocaleSettings::ptr::Declare(
      ae::CreateWith{domain}.with_id(MinimalLocaleId()));
  locale.Load();
  auto event = ui::SetUiLanguageIndexEvent::ptr::Create(ae::CreateWith{domain});
  event->language_index = language_index;
  locale->Commit(std::move(event));
}

void InstallBilingualMinimalLabels(MinimalApplication& application,
                                   ae::Domain& domain,
                                   BilingualMinimalStrings const& text) {
  application.apply_button.Load();
  application.auxiliary_opener.Load();
  application.row_list.Load();
  application.main_window.Load();
  application.main_window->presenter.Load();

  BilingualLabelIds apply_ids{};
  application.apply_button->label =
      MakeBilingualMinimalLabel(domain, text.apply_en, text.apply_ru, &apply_ids);
  BilingualLabelIds opener_ids{};
  application.auxiliary_opener->label = MakeBilingualMinimalLabel(
      domain, text.opener_en, text.opener_ru, &opener_ids);
  for (auto const& row : application.row_list->rows) {
    row.Load();
  }
  application.row_list->rows[0]->primary_text = MakeBilingualMinimalLabel(
      domain, text.row_a_en, text.row_a_ru, nullptr);
  application.row_list->rows[1]->primary_text = MakeBilingualMinimalLabel(
      domain, text.row_b_en, text.row_b_ru, nullptr);

  ui::UiLocalizationString::ptr title_label = MakeBilingualMinimalLabel(
      domain, text.title_en, text.title_ru, nullptr);
  application.main_window->presenter->title = title_label;
  application.apply_button->window_title = title_label;
  application.row_list->window_title = title_label;
  application.auxiliary_opener->window_title = title_label;

  (void)apply_ids;
  (void)opener_ids;
}

void CheckActiveLanguageSlots(ui::UiLocalizationString& label, int active_index,
                              char const* active_text,
                              ae::ObjId inactive_string_id,
                              char const* inactive_persisted_utf8) {
  CHECK(label.strings.size() >= 2);
  int const inactive_index = active_index == 0 ? 1 : 0;
  CHECK(label.strings[static_cast<std::size_t>(active_index)].is_loaded());
  CHECK(label.strings[static_cast<std::size_t>(inactive_index)].is_valid());
  CHECK(!label.strings[static_cast<std::size_t>(inactive_index)].is_loaded());
  CHECK(label.strings[static_cast<std::size_t>(inactive_index)].id() ==
        inactive_string_id);
  CHECK(label.Resolve(active_index) == active_text);
  {
    auto inactive_view = label.strings[static_cast<std::size_t>(inactive_index)].Load();
    CHECK(inactive_view->utf8 == inactive_persisted_utf8);
    label.strings[static_cast<std::size_t>(inactive_index)].Reset();
  }
  CHECK(!label.strings[static_cast<std::size_t>(inactive_index)].is_loaded());
}

void TestMinimalAppPrepareMaterializesActiveLanguageOnly(int active_language) {

  BilingualMinimalStrings const text{
      "Apply-EN", "Apply-RU", "RowA-EN", "RowA-RU", "RowB-EN", "RowB-RU",
      "Open-EN",  "Open-RU",  "Title-EN", "Title-RU",
  };
  char const* const active_apply =
      active_language == 0 ? text.apply_en : text.apply_ru;
  char const* const active_title =
      active_language == 0 ? text.title_en : text.title_ru;

  std::filesystem::path const profile_dir =
      std::filesystem::temp_directory_path() /
      ("minimal_app_prepare_active_lang_" + std::to_string(active_language));
  std::error_code ec;
  std::filesystem::remove_all(profile_dir, ec);

  BilingualLabelIds apply_ids{};
  BootstrapMinimalApplicationProfileIfAbsent(
      profile_dir, [&](ae::Domain& domain) {
        auto application = BuildHeadlessMinimalApplicationGraph(domain);
        InstallBilingualMinimalLabels(*application, domain, text);
        application->apply_button->label.Load();
        apply_ids.en = application->apply_button->label->strings[0].id();
        apply_ids.ru = application->apply_button->label->strings[1].id();
        CommitActiveLanguage(domain, active_language);
        return application;
      });

  DirectoryDomainStorage model_storage{profile_dir};
  ae::Domain model_domain{model_storage};
  auto model_root =
      LoadApplication<MinimalApplication>(model_domain, MinimalApplicationRootId());

  model_root->apply_button.Load();
  model_root->apply_button->label.Load();
  CHECK(!model_root->apply_button->label->strings[0].is_loaded());
  CHECK(!model_root->apply_button->label->strings[1].is_loaded());

  PrepareMinimalApplicationForRun(*model_root);

  ae::ObjId const inactive_apply_id =
      active_language == 0 ? apply_ids.ru : apply_ids.en;
  char const* const inactive_apply =
      active_language == 0 ? text.apply_ru : text.apply_en;
  CheckActiveLanguageSlots(*model_root->apply_button->label, active_language,
                           active_apply, inactive_apply_id, inactive_apply);
  CHECK(WindowTitleMirror(*model_root).Resolve(active_language) == active_title);
  CHECK(!model_root->auxiliary.window.is_loaded());

  PrepareMinimalApplicationForRun(*model_root);
  CheckActiveLanguageSlots(*model_root->apply_button->label, active_language,
                           active_apply, inactive_apply_id, inactive_apply);

  ByteSink initial;
  SerializeInitialPublication(*model_root, initial);
  ae::RamDomainStorage ui_storage;
  ae::Domain ui_domain{ui_storage};
  ByteSource in;
  in.data = initial.bytes.data();
  in.size = initial.bytes.size();
  ae::Ptr<ae::Obj> ui_root = LoadInitialPublication(in, ui_domain, ui_storage);
  auto& ui_app = static_cast<MinimalApplication&>(*ui_root);
  ui_app.apply_button.Load();
  ui_app.apply_button->label.Load();
  CHECK(ui_app.apply_button->label->Resolve(active_language) == active_apply);
  CHECK(WindowTitleMirror(ui_app).Resolve(active_language) == active_title);
  CHECK(!ui_app.auxiliary.window.is_loaded());
}

void TestMinimalAppPrepareActiveLanguageOpenDetail() {

  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  BilingualMinimalStrings const main_text{
      "Apply-EN", "Apply-RU", "RowA-EN", "RowA-RU", "RowB-EN", "RowB-RU",
      "Open-EN",  "Open-RU",  "MainTitle-EN", "MainTitle-RU",
  };
  auto application = BuildHeadlessMinimalApplicationGraph(domain);
  InstallBilingualMinimalLabels(*application, domain, main_text);
  application->auxiliary.apply_button.Load();
  BilingualLabelIds aux_apply_ids{};
  application->auxiliary.apply_button->label = MakeBilingualMinimalLabel(
      domain, "DetailApply-EN", "DetailApply-RU", &aux_apply_ids);
  application->auxiliary.window.Load();
  application->auxiliary.window->presenter.Load();
  BilingualLabelIds aux_title_ids{};
  application->auxiliary.window->presenter->title = MakeBilingualMinimalLabel(
      domain, "DetailTitle-EN", "DetailTitle-RU", &aux_title_ids);
  application->auxiliary.closer.Load();
  application->auxiliary.closer->label = MakeBilingualMinimalLabel(
      domain, "DetailClose-EN", "DetailClose-RU", nullptr);
  for (auto const& row : application->auxiliary.row_list->rows) {
    row.Load();
  }
  application->auxiliary.row_list->rows[0]->primary_text = MakeBilingualMinimalLabel(
      domain, "DetailA-EN", "DetailA-RU", nullptr);
  application->auxiliary.row_list->rows[1]->primary_text = MakeBilingualMinimalLabel(
      domain, "DetailB-EN", "DetailB-RU", nullptr);
  CommitActiveLanguage(domain, 1);
  application->OpenAuxiliaryWindow();
  PrepareMinimalApplicationForRun(*application);

  CheckActiveLanguageSlots(*application->auxiliary.apply_button->label, 1,
                           "DetailApply-RU", aux_apply_ids.en, "DetailApply-EN");
  CHECK(AuxiliaryWindowTitleMirror(*application).Resolve(1) == "DetailTitle-RU");
}

void TestMinimalAppPrepareUnloadedRequiredApplyLabelRef() {

  BilingualMinimalStrings const text{
      "Apply-EN", "Apply-RU", "RowA-EN", "RowA-RU", "RowB-EN", "RowB-RU",
      "Open-EN",  "Open-RU",  "Title-EN", "Title-RU",
  };
  std::filesystem::path const profile_dir =
      std::filesystem::temp_directory_path() /
      "minimal_app_prepare_unloaded_apply_label_ref";
  std::error_code ec;
  std::filesystem::remove_all(profile_dir, ec);

  BilingualLabelIds apply_ids{};
  BootstrapMinimalApplicationProfileIfAbsent(
      profile_dir, [&](ae::Domain& domain) {
        auto application = BuildHeadlessMinimalApplicationGraph(domain);
        InstallBilingualMinimalLabels(*application, domain, text);
        application->apply_button->label.Load();
        apply_ids.en = application->apply_button->label->strings[0].id();
        apply_ids.ru = application->apply_button->label->strings[1].id();
        CommitActiveLanguage(domain, 0);
        return application;
      });

  DirectoryDomainStorage model_storage{profile_dir};
  ae::Domain model_domain{model_storage};
  auto model_root =
      LoadApplication<MinimalApplication>(model_domain, MinimalApplicationRootId());

  model_root->apply_button.Load();
  ae::ObjId const label_id = model_root->apply_button->label.id();
  // Reset() drops the cached label body but keeps ObjId — reference-contract
  // check, not a natural cold-load path.
  model_root->apply_button->label.Reset();
  CHECK(model_root->apply_button->label.is_valid());
  CHECK(!model_root->apply_button->label.is_loaded());
  CHECK(model_root->apply_button->label.id() == label_id);

  PrepareMinimalApplicationForRun(*model_root);

  CheckActiveLanguageSlots(*model_root->apply_button->label, 0, text.apply_en,
                           apply_ids.ru, text.apply_ru);
  CHECK(WindowTitleMirror(*model_root).Resolve(0) == text.title_en);
  CHECK(!model_root->auxiliary.window.is_loaded());
}

void TestStandardCompositionLocalSession() {
  auto owned = DistillHeadlessMinimalAppEmbeddedGraph();
  ae::RamDomainStorage user, local;
  ae::ObjId device_id, definition_id;
  auto const profile = std::filesystem::temp_directory_path() /
      ("minimal-standard-local-" + std::to_string(ae::ObjId::GenerateUnique().id()));
  ui::UiDeviceEnvironment environment;
  environment.monitors = {{"minimal-monitor", {0, 0, 1280, 960}, {0, 0, 1280, 920}, true, 0, 60}};
  for (int session = 0; session != 3; ++session) {
    ApplicationModelRuntime runtime;
    bool prepared = false, published = false;
    ApplicationModelSessionHooks<MinimalApplication> hooks;
    hooks.prepare = [&](MinimalApplication& app) {
      PrepareMinimalApplicationForRun(app);
      auto& window = *app.main_window;
      auto& presenter = *window.presenter;
      CHECK(presenter.LayoutRoot() == &window.layout_state->EffectiveRoot());
      CHECK(presenter.LocalDeviceState() == &*window.device_state);
      device_id = window.device_state.id();
      definition_id = window.layout_state->definition.id();
      auto& device = *window.device_state;
      if (session != 0) {
        CHECK(device.has_environment);
        CHECK(device.appearance.theme == ui::UiThemeMode::kDark);
        CHECK(device.PlacementFor(window.obj_id)->frame_dip.width == 600);
      }
      auto generation = device.Generation();
      device.ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
      if (session != 0) CHECK(device.Generation() == generation);
      if (session == 0) {
        device.SetAppearance({ui::UiThemeMode::kDark, true});
        device.ObserveWindow({window.obj_id, "minimal-monitor", 144, 144, {20, 40, 600, 400}}, ui::UiEnvironmentReason::kStartup);
        window.SetImmediateEventCompaction(true);
        window.RequestFrame(150, 100, 700, 500);
        CHECK(window.device_state.id() == device_id);
        CHECK(window.layout_state->definition.id() == definition_id);
        CHECK(window.TryReplayFromBase());
        CHECK(window.device_state.id() == device_id);
        CHECK(window.layout_state->definition.id() == definition_id);
      }
      prepared = true;
    };
    hooks.persist = [&](MinimalApplication& app) {
      CHECK(published);
      return example::minimal::SaveMinimalApplicationEmbeddedUserState(app);
    };
    int const status = RunEmbeddedApplicationModelSession(user, local, owned.graph, runtime,
        [&](ApplicationPublicationKind kind) {
          CHECK(prepared);
          CHECK(kind == ApplicationPublicationKind::Initial);
          published = true;
          auto bytes = runtime.TakePublishedCopy();
          CHECK(!bytes.empty());
          runtime.NotifyPublicationConsumed();
          runtime.RequestStop();
        }, hooks);
    CHECK(status == 0 && published);
    CHECK(!local.state.empty());
    CHECK(SaveUserStorageFile(user, profile));
    CHECK(SaveUserStorageFile(local, profile / "local"));
    ae::RamDomainStorage cold_user, cold_local;
    CHECK(LoadUserStorageFile(cold_user, profile));
    CHECK(LoadUserStorageFile(cold_local, profile / "local"));
    user = std::move(cold_user);
    local = std::move(cold_local);
    CHECK(!user.state.contains(device_id));
    for (auto const& [id, _] : user.state) {
      auto const scope = user.ReadObjectScope(id);
      CHECK(!scope || scope->root_id != device_id);
    }
    if (session == 0) {
      ae::RamDomainStorage transferred;
      SeedClientLocalStorage(transferred, local);
      CHECK(transferred.state == local.state);
      auto const existing = transferred.state;
      ae::RamDomainStorage other;
      SeedClientLocalStorage(transferred, other);
      CHECK(transferred.state == existing);
      local = std::move(transferred);
    }
  }
  std::filesystem::remove(profile / "local" / "user.bin");
  std::filesystem::remove(profile / "local");
  std::filesystem::remove(profile / "user.bin");
  std::filesystem::remove(profile);
}

void TestSnapshotTreeLocalSession() {
  struct State {
    std::string_view title;
    ui::UiThemeMode theme;
    std::int32_t width;
    bool detail_open;
    std::optional<std::size_t> activated_row;
  };
  State const original{"Minimal App", ui::UiThemeMode::kAuto, 600, false, std::nullopt};
  State const dark{"Activated Row A", ui::UiThemeMode::kDark, 700, true, 0};
  State const light{"Activated Row B", ui::UiThemeMode::kLight, 800, false, 1};
  auto owned = DistillHeadlessMinimalAppEmbeddedGraph();
  auto const temp = std::filesystem::canonical(std::filesystem::temp_directory_path());
  auto const profile = temp /
      ("minimal-snapshot-tree-" + std::to_string(ae::ObjId::GenerateUnique().id()));
  CHECK(std::filesystem::create_directory(profile));
  ui::UiDeviceEnvironment environment;
  environment.monitors = {{"snapshot-monitor", {0, 0, 1280, 960},
                           {0, 0, 1280, 920}, true, 0, 60}};

  auto run_session = [&](ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                         State const& state, bool edit) {
    CHECK(example::minimal::ValidateMinimalAppPersistedPartitions(user, local));
    ApplicationModelRuntime runtime;
    ApplicationModelSessionHooks<MinimalApplication> hooks;
    ae::ObjId device_id;
    bool published = false;
    hooks.prepare = [&](MinimalApplication& app) {
      PrepareMinimalApplicationForRun(app);
      auto& window = UiMainWindow(app);
      auto& device = *window.device_state;
      device_id = window.device_state.id();
      CHECK(window.presenter->LocalDeviceState() == &device);
      device.ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
      if (edit) {
        if (state.activated_row) {
          ModelRowList(app).HandleListRowActivated(*state.activated_row);
        }
        if (state.detail_open) {
          app.OpenAuxiliaryWindow();
        } else {
          app.NotifyAuxiliaryCloseFromUi(MinimalAuxiliaryWindowId().id());
        }
        app.SubmitViewport(state.width, 400, 160, false);
        CHECK(app.PresentationState().TryReplayFromBase());
        device.SetAppearance({state.theme, true});
        device.ObserveWindow({window.obj_id, "snapshot-monitor", 144, 144,
                              {20, 40, state.width, 400}},
                             ui::UiEnvironmentReason::kUserWindowChange);
      }
      CHECK(WindowTitleMirror(app).Resolve(0) == state.title);
      CHECK(app.AuxiliaryIsOpen() == state.detail_open);
      CHECK(app.auxiliary.window.is_loaded() == state.detail_open);
      CHECK(app.PresentationState().viewport.width == state.width);
      CHECK(app.ActivePageId() == (state.detail_open ? app.auxiliary.window.id() : window.obj_id));
      CHECK(device.appearance.theme == state.theme);
      auto const* placement = device.PlacementFor(window.obj_id);
      CHECK(placement && placement->frame_dip.width == state.width);
    };
    hooks.persist = example::minimal::SaveMinimalApplicationEmbeddedUserState;
    int const status = RunEmbeddedApplicationModelSession(
        user, local, owned.graph, runtime,
        [&](ApplicationPublicationKind kind) {
          CHECK(kind == ApplicationPublicationKind::Initial);
          auto const bytes = runtime.TakePublishedCopy();
          CHECK(!bytes.empty());
          CHECK(InitialPublicationPayloadContainsObject(bytes, MinimalAuxiliaryWindowId()) ==
                state.detail_open);
          published = true;
          runtime.NotifyPublicationConsumed();
          runtime.RequestStop();
        }, hooks);
    CHECK(status == 0 && published);
    CHECK(local.state.contains(device_id));
    CHECK(!user.state.contains(device_id));
    auto const presentation_id = example::minimal::MinimalPresentationStateId();
    CHECK(local.state.contains(presentation_id));
    CHECK(!user.state.contains(presentation_id));
    for (auto const& entry : user.object_scopes) {
      CHECK(entry.second.root_id != presentation_id);
    }
  };

  auto save = [&](std::optional<std::uint64_t> parent, State const& state) {
    ae::RamDomainStorage user, local;
    run_session(user, local, state, true);
    std::uint64_t id{};
    CHECK(SaveStateSnapshot(user, local, profile, parent, id));
    return id;
  };
  auto const root = save(std::nullopt, original);
  auto const left = save(root, dark);
  auto const right = save(root, light);
  CHECK(root != left && root != right && left != right);

  auto cold_open = [&](std::uint64_t id, State const& state) {
    ae::RamDomainStorage user, local;
    CHECK(LoadStateSnapshot(user, local, profile, id));
    run_session(user, local, state, false);
  };
  cold_open(root, original);
  cold_open(left, dark);
  cold_open(right, light);
  ae::RamDomainStorage latest_user, latest_local;
  CHECK(LoadStateSnapshot(latest_user, latest_local, profile));
  run_session(latest_user, latest_local, light, false);

  ae::RamDomainStorage imported_user, donor_local, receiver_user, receiver_local;
  CHECK(LoadStateSnapshot(imported_user, donor_local, profile, left));
  CHECK(LoadStateSnapshot(receiver_user, receiver_local, profile, right));
  State const imported{dark.title, light.theme, light.width, light.detail_open, std::nullopt};
  run_session(imported_user, receiver_local, imported, false);
  State const reverse{light.title, dark.theme, dark.width, dark.detail_open, std::nullopt};
  run_session(receiver_user, donor_local, reverse, false);

  // A pre-split LOCAL file can contain device state without an S0 Detail owner.
  receiver_local.state.erase(example::minimal::MinimalPresentationStateId());
  CHECK(!example::minimal::ValidateMinimalAppPersistedPartitions(receiver_user, receiver_local));

  CHECK(std::filesystem::canonical(profile).parent_path() == temp);
  std::filesystem::remove_all(profile);
}

}  // namespace
}  // namespace apptraverse::test

int main() {
  apptraverse::example::minimal::EnsureHeadlessMinimalApplicationGraphRegistration();
  apptraverse::test::TestStandardCompositionLocalSession();
  apptraverse::test::TestSnapshotTreeLocalSession();
  apptraverse::test::TestMinimalAppProductionOpenerColdLoadInitialPublication();
  apptraverse::test::TestMinimalAppProductionOpenerInitialPublication();
  apptraverse::test::TestMinimalAppProductionOpenerColdLoadBeforePrepare();
  apptraverse::test::TestMinimalAppOpenerLabelInInitialPublication();
  apptraverse::test::TestMinimalAppEmbeddedBackingUserHeadlessE2e();
  apptraverse::test::TestMinimalAppHeadlessSessionE2e();
  apptraverse::test::TestMinimalAppHeadlessUiCommandE2e();
  apptraverse::test::TestMinimalAppApplyCheckpointPersistColdLoad();
  apptraverse::test::TestMinimalAppAuxiliaryPersistColdLoad();
  apptraverse::test::TestMinimalAppAuxiliaryCloseOpenHeadless();
  apptraverse::test::TestMinimalAppLazyDetailPublishesThroughModelRuntime();
  apptraverse::test::TestMinimalAppAuxiliaryCloseEmbeddedUserShutdownColdLoad();
  apptraverse::test::TestMinimalAppAuxiliaryCloseSessionUserFlushCold();
  apptraverse::test::TestMinimalAppAuxiliaryCloseRamUserShutdownCold();
  apptraverse::test::TestMinimalAppPrepareMaterializesActiveLanguageOnly(0);
  apptraverse::test::TestMinimalAppPrepareMaterializesActiveLanguageOnly(1);
  apptraverse::test::TestMinimalAppPrepareActiveLanguageOpenDetail();
  apptraverse::test::TestMinimalAppPrepareUnloadedRequiredApplyLabelRef();
  std::cout << "minimal_app_headless_test OK\n";
  return 0;
}
