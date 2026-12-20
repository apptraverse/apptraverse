#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifdef RegisterClass
#undef RegisterClass
#endif
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "surface_ui_platform.h"
#include "surface_ui_native_presenter.h"
namespace demo = apptraverse::example::surface_ui;
namespace {
class SurfaceNativeWindow : public demo::SurfacePresenterMixin<apptraverse::ui::windows::WinDesktopWindowPresenter> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::NativeWindow", SurfaceNativeWindow, apptraverse::ui::windows::WinDesktopWindowPresenter, 0)
 protected: SurfaceNativeWindow() = default;
 public:
  explicit SurfaceNativeWindow(ae::ObjProp p) : SurfacePresenterMixin{p} {}
  template <class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_); }
};
APPTRAVERSE_REGISTER(SurfaceNativeWindow);
}
namespace apptraverse::example::surface_ui {
void EnsureSurfaceUiNativeRegistration() {
  apptraverse::ui::windows::EnsureWinControlPresenterRegistration();
  (void)&g_apptraverse_registrar_SurfaceNativeWindow;
}
SurfaceFactories SurfaceUiNativeFactories() {
  return {[](ae::Domain& d) { return SurfaceNativeWindow::ptr::Create(ae::CreateWith{d}); },
          [](ae::Domain& d) { return apptraverse::ui::windows::WinPushButtonPresenter::ptr::Create(ae::CreateWith{d}); }};
}
}
