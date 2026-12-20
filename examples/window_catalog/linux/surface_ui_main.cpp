#include <filesystem>
#include <string_view>
#include "apptraverse/platform/linux/linux_application_host.h"
#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "apptraverse/platform/linux/linux_ui_push_button_presenter.h"
#include "surface_ui_session.h"
#include "surface_ui_platform.h"
#include <iostream>
namespace demo = apptraverse::example::surface_ui;
namespace {
GtkWidget* NativeWindow(demo::SurfaceWindow& w) {
  return static_cast<apptraverse::ui::linux::LinuxDesktopWindowPresenter&>(*w.presenter).TopLevelWindow();
}
std::vector<std::uint32_t> CaptureOrder(demo::SurfaceApplication& app) {
  auto* screen = gdk_screen_get_default();
  auto* stack = gdk_screen_get_window_stack(screen);
  std::vector<std::uint32_t> result;
  for (auto* node = g_list_last(stack); node; node = node->prev) {
    for (auto const& w : app.windows)
      if (gtk_widget_get_window(NativeWindow(*w)) == node->data) result.push_back(w.id().id());
  }
  g_list_free_full(stack, g_object_unref);
  return result;
}
void RestoreOrder(demo::SurfaceApplication& app) {
  auto const order = app.WindowOrder();
  for (auto it = order.rbegin(); it != order.rend(); ++it)
    for (auto const& w : app.windows) if (w.id() == *it) gdk_window_raise(gtk_widget_get_window(NativeWindow(*w)));
  for (auto const& w : app.windows) if (!order.empty() && w.id() == order.front()) gtk_window_present(GTK_WINDOW(NativeWindow(*w)));
}
}
int main(int argc, char** argv) {
  apptraverse::EnsureCoreObjectRegistration();
  demo::EnsureSurfaceUiNativeRegistration();
  demo::EnsureSurfaceUiRegistration();
  demo::SurfaceSession session;
  session.factories = demo::SurfaceUiNativeFactories();
  auto has_path_value = [&](int index) {
    return index + 1 < argc && argv[index + 1][0] != '\0' && argv[index + 1][0] != '-';
  };
  for (int i = 1; i < argc; ++i) {
    auto arg = std::string_view{argv[i]};
    if (arg == "--state-dir" && has_path_value(i)) session.state_dir = argv[++i];
    else if (arg == "--local-seed-dir" && has_path_value(i)) session.local_seed_dir = argv[++i];
    else if (arg == "--load-only") session.load_only = true;
    else {
      std::cerr << "Unknown or incomplete argument: " << arg
                << "\nUsage: " << argv[0]
                << " [--state-dir <profile>] [--load-only] [--local-seed-dir <local-profile>]\n";
      return 2;
    }
  }
#if defined(APPTRAVERSE_SURFACE_UI_DEBUG_BOOTSTRAP)
  if (!session.load_only && !session.local_seed_dir.empty()) {
    std::cerr << "--local-seed-dir requires --load-only in a fresh Debug application\n";
    return 2;
  }
#endif
  gtk_init(nullptr, nullptr);
  session.environment = apptraverse::ui::linux::ReadLinuxDeviceEnvironment();
  int result = 1;
  apptraverse::linux::LinuxApplicationHostCallbacks callbacks;
  callbacks.run_model = [&](auto published) { result = session.Run(std::move(published)); };
  callbacks.request_stop = [&] { session.runtime.RequestStop(); };
  callbacks.on_desktop_window_close = [&](ae::Obj& root, ae::Obj&, apptraverse::ModelObjectProxy& proxy) {
    auto& app = static_cast<demo::SurfaceApplication&>(root);
    proxy.Invoke(app.obj_id, &demo::SurfaceApplication::SetOrder, CaptureOrder(app));
    session.runtime.RequestStop();
  };
  callbacks.after_initial = [](ae::Obj& root) { RestoreOrder(static_cast<demo::SurfaceApplication&>(root)); };
  ae::ObjId pending_focus;
  callbacks.take_incremental_sidecar = [&] {
    pending_focus = session.pending_focus_for_ui;
    session.pending_focus_for_ui = {};
  };
  callbacks.after_incremental = [&](ae::Obj& root) {
    auto& app = static_cast<demo::SurfaceApplication&>(root);
    if (pending_focus.is_valid()) {
      for (auto const& w : app.windows) if (w.id() == pending_focus) gtk_window_present(GTK_WINDOW(NativeWindow(*w)));
      pending_focus = {};
    }
  };
  apptraverse::linux::LinuxApplicationHost host{session.runtime, std::move(callbacks)};
  host.Run();
  return result;
}
