#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <filesystem>
#include <optional>
#include <string_view>
#include "apptraverse/application_model_runtime.h"
#include "apptraverse/application_persistence.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/windows/win_application_host.h"
#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/single_file_user_storage.h"
#include "runtime_ui_windows_factories.h"
#if defined(APPTRAVERSE_RUNTIME_UI_DEBUG_BOOTSTRAP)
#  include "runtime_ui_supply.h"
#else
#  include "embedded_distilled_runtime_ui_supply.h"
#endif
namespace demo = apptraverse::example::runtime_ui;
namespace {
int Save(demo::RuntimeApplication& app) {
  apptraverse::CompactApplicationNodesForUserOverlay(app);
  ae::DomainGraph graph{app.domain};
  return graph.SaveRoot(
                  demo::RuntimeApplication::ptr::MakeFromThis(&app).cached(),
                  app.obj_id)
                 .IsErr()
             ? 1
             : 0;
}
}  // namespace
int main(int argc, char** argv) {
  std::optional<std::filesystem::path> requested;
  for (int i = 1; i < argc; ++i) {
    std::string_view argument{argv[i]};
    if (argument != "--state-dir" || i + 1 == argc || argv[i + 1][0] == '\0') {
      apptraverse::WriteFatalStderr("usage: Runtime UI [--state-dir <profile-directory>]\n");
      return 2;
    }
    requested = argv[++i];
  }
  auto profile = requested
      ? std::optional{apptraverse::DesktopProfileDirectories{*requested, *requested / "local"}}
      : apptraverse::ResolveDesktopProfile(
            demo::kDynamicRuntimeUi ? "DynamicObjects" : "MainWindowRuntime");
  if (!profile) {
    apptraverse::WriteFatalStderr("fatal: cannot resolve Runtime UI USER and LOCAL directories\n");
    return 1;
  }
#if defined(APPTRAVERSE_RUNTIME_UI_DEBUG_BOOTSTRAP)
  auto const run = "debug-run-" + std::to_string(ae::ObjId::GenerateUnique().id());
  profile->user /= run;
  profile->user /= "user";
  if (requested) {
    profile->local = profile->user / "local";
  } else {
    profile->local /= run;
  }
#endif
  FreeConsole();
  demo::EnsureWindowsRuntimeUiRegistration();
  apptraverse::ui::windows::EnsureWinProcessDpiAwareness();
  apptraverse::ui::windows::WinUiEnvironment environment{nullptr};
  auto const snapshot = environment.snapshot();
  apptraverse::ApplicationModelRuntime runtime;
  int result = 1;
  apptraverse::windows::WinApplicationHostCallbacks callbacks;
  callbacks
      .run_model = [&](apptraverse::ApplicationPublishedCallback published) {
    ae::RamDomainStorage user, local;
#if defined(APPTRAVERSE_RUNTIME_UI_DEBUG_BOOTSTRAP)
    ae::RamDomainStorage backing;
    demo::MakeRuntimeUiSupply(backing, demo::kDynamicRuntimeUi, demo::WindowsRuntimeUiFactories());
#else
    if (!apptraverse::LoadUserStorageFile(user, profile->user)) {
      apptraverse::WriteFatalStderr("fatal: cannot load Runtime UI USER state\n");
      return;
    }
    if (!apptraverse::LoadUserStorageFile(local, profile->local)) {
      apptraverse::WriteFatalStderr("fatal: cannot load Runtime UI LOCAL state\n");
      return;
    }
#endif
    apptraverse::ApplicationModelSessionHooks<demo::RuntimeApplication> hooks;
    hooks.prepare = [&](demo::RuntimeApplication& app) {
      demo::PrepareRuntimeUi(app, demo::WindowsRuntimeUiFactories());
      app.window->device_state->ObserveEnvironment(
          snapshot, apptraverse::ui::UiEnvironmentReason::kStartup);
    };
    hooks.persist = [&](demo::RuntimeApplication& app) {
      if (Save(app) != 0) return 1;
      if (!apptraverse::SaveUserStorageFile(user, profile->user)) {
        apptraverse::WriteFatalStderr("fatal: cannot save Runtime UI USER state\n");
        return 1;
      }
      if (!apptraverse::SaveUserStorageFile(local, profile->local)) {
        apptraverse::WriteFatalStderr("fatal: cannot save Runtime UI LOCAL state\n");
        return 1;
      }
      return 0;
    };
#if defined(APPTRAVERSE_RUNTIME_UI_DEBUG_BOOTSTRAP)
    result = apptraverse::RunClientLocalApplicationModelSession(
        user, local, backing, demo::RuntimeUiSupplyConstants(backing),
        demo::RuntimeApplicationId(), runtime, std::move(published), hooks);
#else
    result = apptraverse::RunEmbeddedApplicationModelSession(
        user, local,
        apptraverse::embedded_distilled::runtime_ui::kEmbeddedGraph, runtime,
        std::move(published), hooks);
#endif
  };
  callbacks.request_stop = [&] { runtime.RequestStop(); };
  callbacks.on_desktop_window_close = [&](ae::Obj&, ae::Obj&,
                                          apptraverse::ModelObjectProxy&) {
    runtime.RequestStop();
  };
  apptraverse::windows::WinApplicationHost host{
      runtime,
      {L"AppTraverseRuntimeUiLoading", L"Loading", L"Loading", 120, 100, 320,
       120},
      std::move(callbacks)};
  host.Run();
  return result;
}
