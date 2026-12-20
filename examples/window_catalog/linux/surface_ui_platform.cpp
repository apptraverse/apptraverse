#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "apptraverse/platform/linux/linux_ui_push_button_presenter.h"
#include "surface_ui_platform.h"
#include "surface_ui_native_presenter.h"
namespace demo = apptraverse::example::surface_ui;
namespace {
class SurfaceNativeWindow : public demo::SurfacePresenterMixin<apptraverse::ui::linux::LinuxDesktopWindowPresenter> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::NativeWindow", SurfaceNativeWindow, apptraverse::ui::linux::LinuxDesktopWindowPresenter, 0)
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
  apptraverse::ui::linux::EnsureLinuxUiPresenterRegistration();
  (void)&g_apptraverse_registrar_SurfaceNativeWindow;
}
SurfaceFactories SurfaceUiNativeFactories() {
  return {[](ae::Domain& d) { return SurfaceNativeWindow::ptr::Create(ae::CreateWith{d}); },
          [](ae::Domain& d) { return apptraverse::ui::linux::LinuxPushButtonPresenter::ptr::Create(ae::CreateWith{d}); }};
}
}
