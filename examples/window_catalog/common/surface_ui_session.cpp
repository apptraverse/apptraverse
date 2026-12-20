#include "surface_ui_session.h"
#include "apptraverse/application_model_session.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/single_file_user_storage.h"
#include <iostream>
#include "embedded_surface_ui_supply.h"
namespace apptraverse::example::surface_ui {
int SurfaceSession::Run(ApplicationPublishedCallback published) {
  auto directory = state_dir;
  std::filesystem::path local_directory;
  if (directory.empty()) {
#if defined(APPTRAVERSE_SURFACE_UI_V1)
    auto profile = ResolveDesktopProfile("SurfaceUIVariantS0");
#else
    auto profile = ResolveDesktopProfile("SurfaceUIS0");
#endif
    if (!profile) {
      std::cerr << "Failed to resolve Surface profile directories\n";
      return 1;
    }
    directory = profile->user;
    local_directory = profile->local;
  }
  ae::RamDomainStorage user, local;
#if defined(APPTRAVERSE_SURFACE_UI_DEBUG_BOOTSTRAP)
  if (!load_only) {
    auto const run = "debug-run-" + std::to_string(ae::ObjId::GenerateUnique().id());
    directory /= run;
    if (!local_directory.empty()) local_directory /= run;
    directory /= "user";
  }
#endif
  // An explicitly supplied fixture owns both files under its isolated root.
  if (local_directory.empty()) local_directory = directory / "local";
#if defined(APPTRAVERSE_SURFACE_UI_DEBUG_BOOTSTRAP)
  if (load_only) {
#endif
  if (!LoadUserStorageFile(user, directory)) {
    std::cerr << "Failed to load Surface USER: " << directory << '\n';
    return 1;
  }
  std::error_code local_error;
  bool const has_local = std::filesystem::exists(local_directory / "user.bin", local_error);
  if (local_error) {
    std::cerr << "Failed to inspect Surface LOCAL: " << local_directory
              << ": " << local_error.message() << '\n';
    return 1;
  }
  if (!LoadUserStorageFile(local, local_directory)) {
    std::cerr << "Failed to load Surface LOCAL: " << local_directory << '\n';
    return 1;
  }
  if (!has_local && !local_seed_dir.empty()) {
    ae::RamDomainStorage seed;
    if (!LoadUserStorageFile(seed, local_seed_dir)) {
      std::cerr << "Failed to load Surface LOCAL seed: " << local_seed_dir << '\n';
      return 1;
    }
    SeedClientLocalStorage(local, seed);
  }
#if defined(APPTRAVERSE_SURFACE_UI_DEBUG_BOOTSTRAP)
  }
#endif
  ApplicationModelSessionHooks<SurfaceApplication> hooks;
  hooks.prepare = [&](SurfaceApplication& app) {
    PrepareSurfaceUi(app, factories);
    app.stop_when_empty = [&] { runtime.RequestStop(); };
    app.resources.device->ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
    if (app.windows.empty()) runtime.RequestStop();
  };
  hooks.before_incremental = [&](SurfaceApplication& app) {
    pending_focus_for_ui = app.focus_request;
    app.focus_request = {};
  };
  hooks.persist = [&](SurfaceApplication& app) {
    if (SaveSurfaceUi(app) != 0) {
      std::cerr << "Failed to capture Surface state in RAM\n";
      return 1;
    }
    if (!SaveUserStorageFile(user, directory)) {
      std::cerr << "Failed to persist Surface USER: " << directory << '\n';
      return 1;
    }
    if (!SaveUserStorageFile(local, local_directory)) {
      std::cerr << "Failed to persist Surface LOCAL: " << local_directory << '\n';
      return 1;
    }
    return 0;
  };
#if defined(APPTRAVERSE_SURFACE_UI_DEBUG_BOOTSTRAP)
  if (!load_only) {
    ae::RamDomainStorage backing;
    MakeSurfaceSupply(backing, factories,
#if defined(APPTRAVERSE_SURFACE_UI_V1)
                      true
#else
                      false
#endif
    );
    return RunClientLocalApplicationModelSession(user, local, backing,
        SurfaceSupplyConstants(backing), ApplicationId(), runtime, std::move(published), hooks);
  }
#endif
  return RunEmbeddedApplicationModelSession(user, local, embedded_distilled::surface_ui::kEmbeddedGraph,
      runtime, std::move(published), hooks);
}
}
