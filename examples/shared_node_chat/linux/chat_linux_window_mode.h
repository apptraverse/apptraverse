#pragma once

#include "apptraverse/platform/linux/linux_fatal.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "chat_ui_session.h"

namespace apptraverse::chat::gui {

class LinuxWindowMode {
 public:
  LinuxWindowMode() = default;
  ~LinuxWindowMode() { Detach(); }
  LinuxWindowMode(LinuxWindowMode const&) = delete;
  LinuxWindowMode& operator=(LinuxWindowMode const&) = delete;

  void Apply(Session& session) {
    auto const& chat = *session.Mirror();
    auto* native = PresenterFor(chat).TopLevelWindow();
    if (!GTK_IS_WINDOW(native)) FatalLinux("SharedNode Chat window presentation");
    if (window_ == native) {
      RequestRestore();
      return;
    }

    Detach();
    window_ = native;
    session_ = &session;
    observed_maximized_ = chat.WindowMaximized();
    restoring_ = observed_maximized_ &&
                 !gtk_window_is_maximized(GTK_WINDOW(window_));
    g_object_add_weak_pointer(G_OBJECT(window_),
                              reinterpret_cast<gpointer*>(&window_));
    g_signal_connect(window_, "notify::is-maximized", G_CALLBACK(OnMaximized),
                     this);
    if (restoring_) {
      g_signal_connect_after(window_, "map-event", G_CALLBACK(OnWindowGeometry),
                             this);
      g_signal_connect_after(window_, "configure-event", G_CALLBACK(OnWindowGeometry),
                             this);
      if (gtk_widget_get_mapped(window_)) RequestRestore();
    }
  }

 private:
  static ui::linux::LinuxDesktopWindowPresenter const& PresenterFor(
      ChatUi const& chat) {
    return static_cast<ui::linux::LinuxDesktopWindowPresenter const&>(
        *chat.presenter);
  }

  static gboolean OnWindowGeometry(GtkWidget*, GdkEvent*, gpointer data) {
    static_cast<LinuxWindowMode*>(data)->RequestRestore();
    return FALSE;
  }

  void RequestRestore() {
    if (!restoring_ || restore_source_ || restore_requested_) return;
    // Let the library presenter submit its LOCAL normal placement on map
    // before asking the compositor to maximize that native window.
    restore_source_ = g_idle_add(
        [](gpointer data) -> gboolean {
          auto& state = *static_cast<LinuxWindowMode*>(data);
          state.restore_source_ = 0;
          auto const* chat = state.session_->Mirror();
          if (state.window_ && state.restoring_ && chat &&
              PresenterFor(*chat).NormalPlacementSettled()) {
            state.restore_requested_ = true;
            gtk_window_maximize(GTK_WINDOW(state.window_));
          }
          return G_SOURCE_REMOVE;
        },
        this);
  }

  static void OnMaximized(GObject* object, GParamSpec*, gpointer data) {
    auto& self = *static_cast<LinuxWindowMode*>(data);
    auto* widget = GTK_WIDGET(object);
    bool const maximized = gtk_window_is_maximized(GTK_WINDOW(widget));
    if (maximized) self.restoring_ = false;
    auto* native = gtk_widget_get_window(widget);
    if (!native || !gtk_widget_get_mapped(widget)) return;
    auto const state = gdk_window_get_state(native);
    if (state & (GDK_WINDOW_STATE_WITHDRAWN | GDK_WINDOW_STATE_ICONIFIED |
                 GDK_WINDOW_STATE_FULLSCREEN))
      return;
    if (self.restoring_) return;
    if (self.observed_maximized_ != maximized) {
      self.observed_maximized_ = maximized;
      self.session_->Proxy().Invoke(RootId(), &ChatUi::ObserveWindowMaximized,
                                    maximized);
    }
  }

  void Detach() {
    if (restore_source_) {
      g_source_remove(restore_source_);
      restore_source_ = 0;
    }
    if (window_) {
      g_signal_handlers_disconnect_by_data(window_, this);
      g_object_remove_weak_pointer(G_OBJECT(window_),
                                   reinterpret_cast<gpointer*>(&window_));
      window_ = nullptr;
    }
    restore_requested_ = false;
  }

  Session* session_{};
  GtkWidget* window_{};
  guint restore_source_{};
  bool observed_maximized_{}, restoring_{}, restore_requested_{};
};

}  // namespace apptraverse::chat::gui
