#include "../common/counter.h"
#include "session.h"

#include "apptraverse/platform/windows/win_application_host.h"
#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"

namespace guest_counter {
int RunWindow(DesktopProfileDirectories const& profile) {
  RegisterModel();
  ui::windows::EnsureWinControlPresenterRegistration();
  ui::windows::EnsureWinProcessDpiAwareness();
  ui::windows::WinUiEnvironment environment{nullptr};
  auto startup = environment.snapshot();
  ApplicationModelRuntime runtime;
  int result = 1;
  windows::WinApplicationHostCallbacks callbacks;
  callbacks.run_model = [&](ApplicationPublishedCallback published) {
    result = RunSession(profile, runtime, std::move(published), startup);
  };
  callbacks.request_stop = [&] { runtime.RequestStop(); };
  callbacks.on_desktop_window_close = [&](ae::Obj&, ae::Obj&, ModelObjectProxy&) {
    runtime.RequestStop();
  };
  windows::WinApplicationLoadingOptions loading{
      L"AppTraverseGuestCounterLoading", L"Guest Counter", L"Loading", 200, 200, 320, 120};
  windows::WinApplicationHost host(runtime, loading, std::move(callbacks));
  host.Run();
  return result;
}
}  // namespace guest_counter
