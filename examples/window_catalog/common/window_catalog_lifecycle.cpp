#include "window_catalog_lifecycle.h"

#include "window_catalog_prepare.h"

#include <filesystem>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

#include "window_catalog_graph.h"
#include "window_catalog_ids.h"
#include "window_catalog_localization.h"
#include "window_catalog_model.h"

#include "apptraverse/application_model_session.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/client_local_state.h"
#include "apptraverse/distill.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/distilled_domain_export.h"
#if defined(APPTRAVERSE_WINDOW_CATALOG_USE_EMBEDDED_DISTILL)
#include "embedded_distilled_window_catalog_supply.h"
#endif
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/node.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
#include "window_catalog_supply_constant_ids.h"
#endif

namespace apptraverse {

namespace {

ae::ObjId CatalogRootId() {
  return ae::ObjId{
      window_catalog_demo::ToObjId(window_catalog_demo::ObjId::Catalog)};
}

}  // namespace

int WindowCatalogModelSession::Run(
    ApplicationPublishedCallback on_published) {
  main_native_frame_queue.BindPostWork(
      [this](ModelObjectProxy::ModelWork work) {
        runtime.Post(std::move(work));
      });
  ApplicationModelSessionHooks<WindowCatalog> hooks;
  hooks.before_incremental = [this](WindowCatalog& catalog) {
    pending_focus_for_ui = catalog.pending_focus_window.is_valid()
                               ? catalog.pending_focus_window.id()
                               : ae::ObjId{};
    catalog.pending_focus_window = {};

  };

#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
  // Ordinary Debug constructs the current supply in RAM. Only lifecycle
  // checkpointing writes USER; the dedicated exporter owns supply export.
  state_dir /= "debug-run-" + std::to_string(ae::ObjId::GenerateUnique().id());
  if (!local_state_dir.empty()) local_state_dir /= state_dir.filename();
  state_dir /= "user";
  ae::RamDomainStorage backing;
  std::set<ae::ObjId> constant_ids;
  {
    ae::Domain producer_domain{backing};
    auto catalog = BuildWindowCatalogGraph(producer_domain);
    FinalizeDistilledGraph(*catalog);
    SaveDistilledRoot(*catalog);
    auto constants = CollectWindowCatalogSupplyConstantIds(*catalog);
    constant_ids.insert(constants.begin(), constants.end());
  }
#elif defined(APPTRAVERSE_WINDOW_CATALOG_USE_EMBEDDED_DISTILL)
  ae::RamDomainStorage backing;
  auto const& graph = embedded_distilled::window_catalog::kEmbeddedGraph;
  InstallEmbeddedDistilledBacking(backing, graph);
  auto constant_ids = EmbeddedSupplyConstantIdSet(graph);
#else
#error "WindowCatalog requires fresh Debug producer or current embedded supply"

#endif
  ae::RamDomainStorage user_storage;
  ae::RamDomainStorage local_storage;
  auto const local_dir = local_state_dir.empty() ? state_dir / "local" : local_state_dir;
#if !defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
  if (!LoadUserStorageFile(user_storage, state_dir) ||
      !LoadUserStorageFile(local_storage, local_dir)) {
    WriteFatalStderr("fatal: cannot load catalog object state\n");
    return 1;
  }
  std::error_code local_status_error;
  bool const local_exists = std::filesystem::exists(
      local_dir / "user.bin", local_status_error);
  if (local_status_error) {
    WriteFatalStderr("fatal: cannot inspect catalog LOCAL object state: ");
    WriteFatalStderr(local_status_error.message().c_str());
    WriteFatalStderr("\n");
    return 1;
  }
  if (!local_exists && !local_seed_dir.empty()) {
    auto const seed_file = local_seed_dir / "user.bin";
    std::error_code seed_status_error;
    bool const seed_exists = std::filesystem::exists(seed_file, seed_status_error);
    if (seed_status_error) {
      WriteFatalStderr("fatal: cannot inspect initial LOCAL seed file: ");
      WriteFatalStderr(seed_file.string().c_str());
      WriteFatalStderr(": ");
      WriteFatalStderr(seed_status_error.message().c_str());
      WriteFatalStderr("\n");
      return 1;
    }
    if (!seed_exists) {
      WriteFatalStderr("fatal: initial LOCAL seed file does not exist: ");
      WriteFatalStderr(seed_file.string().c_str());
      WriteFatalStderr("\n");
      return 1;
    }
    ae::RamDomainStorage seed;
    if (!LoadUserStorageFile(seed, local_seed_dir)) {
      WriteFatalStderr("fatal: cannot load initial LOCAL object state\n");
      return 1;
    }
    SeedClientLocalStorage(local_storage, seed);
  }
#endif
  if (!ValidateWindowCatalogPersistedPartitions(user_storage, local_storage)) return 1;
  hooks.prepare = [this](WindowCatalog& catalog) {
    catalog.persisted.device_state.Load();
    if (prepare_local_state) prepare_local_state(catalog);
    PrepareWindowCatalogForRun(catalog);
  };
  hooks.persist = [&](WindowCatalog& catalog) -> int {
    SaveWindowCatalogPersistentSnapshot(catalog);
    if (!SaveUserStorageFile(user_storage, state_dir) ||
        !SaveUserStorageFile(local_storage, local_dir)) {
      WriteFatalStderr("fatal: WindowCatalog shutdown save failed\n");
      return 1;
    }
    return 0;
  };
  return RunClientLocalApplicationModelSession(user_storage, local_storage, backing,
      constant_ids, CatalogRootId(), runtime, std::move(on_published), hooks);
}

}  // namespace apptraverse
