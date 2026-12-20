#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <filesystem>
#include <optional>
#include <string_view>

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/windows/win_application_host.h"
#include "apptraverse/platform/windows/win_ui_environment.h"

#include "minimal_app_desktop_close.h"
#include "minimal_app_lifecycle.h"
#include "minimal_app_registration.h"

int main(int argc, char** argv) {
  FreeConsole();
  apptraverse::example::minimal::RegisterMinimalApplicationTypes();

  std::optional<apptraverse::DesktopProfileDirectories> profile;
  for (int i = 1; i < argc; ++i) {
    if (std::string_view{argv[i]} != "--state-dir" || i + 1 == argc ||
        argv[i + 1][0] == '\0') {
      apptraverse::WriteFatalStderr("usage: MinimalApp [--state-dir <profile-directory>]\n");
      return 2;
    }
    std::filesystem::path const state_dir = argv[++i];
    profile = apptraverse::DesktopProfileDirectories{state_dir, state_dir / "local"};
  }
  if (!profile) profile = apptraverse::ResolveDesktopProfile("MinimalApp");
  if (!profile) {
    apptraverse::WriteFatalStderr("fatal: cannot resolve MinimalApp USER and LOCAL directories\n");
    return 1;
  }

  apptraverse::ui::windows::EnsureWinProcessDpiAwareness();
  apptraverse::ui::windows::WinUiEnvironment environment_reader{nullptr};
  auto const startup_environment = environment_reader.snapshot();
  apptraverse::ApplicationModelRuntime runtime;
  int model_exit_status = 1;

  apptraverse::windows::WinApplicationHostCallbacks callbacks;
  callbacks.run_model = [&](apptraverse::ApplicationPublishedCallback on_published) {
    model_exit_status = apptraverse::example::minimal::RunMinimalApplicationModel(
        *profile, runtime, on_published, startup_environment);
  };
  callbacks.request_stop = [&] { runtime.RequestStop(); };
  callbacks.on_desktop_window_close =
      [&](ae::Obj& root, ae::Obj& closed_window,
          apptraverse::ModelObjectProxy& proxy) {
        apptraverse::example::minimal::HandleMinimalAppDesktopWindowClose(
            root, closed_window, proxy, [&] { runtime.RequestStop(); });
      };

  apptraverse::windows::WinApplicationLoadingOptions loading{
      L"AppTraverseMinimalAppLoading", L"Loading", L"Loading", 200, 200, 320,
      120};

  apptraverse::windows::WinApplicationHost host(runtime, loading,
                                              std::move(callbacks));
  host.Run();
  return model_exit_status;
}
