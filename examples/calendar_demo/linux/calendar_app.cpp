#include <gtk/gtk.h>
#include <glib-unix.h>
#include <glib/gstdio.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/platform/linux/linux_application_host.h"
#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "apptraverse/platform/linux/linux_fatal.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "apptraverse/single_file_user_storage.h"
#include "common/calendar_model.h"
#include "common/calendar_reminder_delivery.h"
#include "calendar_app_graph.h"
#include "calendar_presenters.h"

#ifndef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
#include "embedded_calendar_supply.h"
#endif

namespace apptraverse::example::calendar {
namespace {

GtkWidget* NativeWindow(ui::UiDesktopWindow const& window) {
  return static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window.presenter.operator->())->TopLevelWindow();
}

GtkWidget* FindControl(GtkWidget* parent, char const* name) {
  if (g_strcmp0(gtk_widget_get_name(parent), name) == 0) return parent;
  if (!GTK_IS_CONTAINER(parent)) return nullptr;
  auto* children = gtk_container_get_children(GTK_CONTAINER(parent));
  GtkWidget* found = nullptr;
  for (auto* child = children; child && !found; child = child->next)
    found = FindControl(GTK_WIDGET(child->data), name);
  g_list_free(children);
  return found;
}

class CalendarShell {
 public:
  explicit CalendarShell(ApplicationModelRuntime& runtime)
      : runtime_{runtime}, proxy_{[&runtime](ModelObjectProxy::ModelWork work) { runtime.Post(std::move(work)); }} {}

  ~CalendarShell() {
    if (timer_) g_source_remove(timer_);
    for (auto source : signals_) if (source) g_source_remove(source);
    if (tray_selection_) g_signal_handlers_disconnect_by_data(tray_selection_, this);
    if (menu_) {
      g_object_remove_weak_pointer(G_OBJECT(menu_), reinterpret_cast<gpointer*>(&menu_));
      gtk_widget_destroy(menu_);
    }
    if (tray_) {
      g_signal_handlers_disconnect_by_data(tray_, this);
      g_object_unref(tray_);
    }
    if (bus_) {
      if (notification_signal_) g_dbus_connection_signal_unsubscribe(bus_, notification_signal_);
      g_object_unref(bus_);
    }
  }

  void Attach(CalendarApplication const& app) {
    main_ = NativeWindow(*app.main_window);
    widget_ = NativeWindow(*app.widget_window);
    main_presenter_ = static_cast<ui::linux::LinuxDesktopWindowPresenter*>(app.main_window->presenter.operator->());
    clock_ = FindControl(widget_, "apptraverse-control-106");
    meeting_ = FindControl(widget_, "apptraverse-control-107");
    if (!clock_ || !GTK_IS_LABEL(clock_) || !meeting_ || !GTK_IS_LABEL(meeting_))
      FatalLinux("Calendar requires its supplied clock and meeting controls");
    main_id_ = app.main_window.id();
    widget_id_ = app.widget_window.id();
    auto* presenter = static_cast<ui::linux::LinuxDesktopWindowPresenter*>(app.widget_window->presenter.operator->());
    widget_viewport_ = presenter->ClientViewport();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(widget_viewport_), GTK_POLICY_NEVER, GTK_POLICY_NEVER);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(widget_), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(widget_), GDK_WINDOW_TYPE_HINT_UTILITY);
    auto* header = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(header), TRUE);
    gtk_header_bar_set_title(GTK_HEADER_BAR(header), gtk_window_get_title(GTK_WINDOW(main_)));
    menu_button_ = gtk_button_new();
    gtk_container_add(GTK_CONTAINER(menu_button_), gtk_image_new_from_icon_name("open-menu-symbolic", GTK_ICON_SIZE_BUTTON));
    g_signal_connect(menu_button_, "clicked", G_CALLBACK(HeaderMenu), this);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), menu_button_);
    gtk_widget_show_all(header);
    gtk_widget_set_no_show_all(menu_button_, TRUE);
    main_presenter_->ApplyNativeAppearance(header);
    // GTK requires titlebar composition before the native window is realized.
    // Presenter mounting already showed it, so remap once during attachment.
    gtk_widget_hide(main_);
    gtk_widget_unrealize(main_);
    gtk_window_set_titlebar(GTK_WINDOW(main_), header);
    gtk_widget_show(main_);
    // GtkWindow synchronizes its GtkHeaderBar title in both directions.
    g_signal_connect(main_, "window-state-event", G_CALLBACK(WindowState), this);
    g_signal_connect(widget_, "window-state-event", G_CALLBACK(WindowState), this);
    tray_ = gtk_status_icon_new_from_icon_name("x-office-calendar");
    gtk_status_icon_set_tooltip_text(tray_, "Google Calendar");
    gtk_status_icon_set_visible(tray_, TRUE);
    g_signal_connect(tray_, "activate", G_CALLBACK(Activate), this);
    g_signal_connect(tray_, "popup-menu", G_CALLBACK(Popup), this);
    g_signal_connect(tray_, "notify::embedded", G_CALLBACK(Embedded), this);
    // A window manager can reparent an orphaned icon, leaving GtkStatusIcon
    // embedded after the panel exits. Observe the XEmbed tray owner as well.
    auto* screen = gtk_status_icon_get_screen(tray_);
    auto* display = gdk_screen_get_display(screen);
    if (gdk_display_supports_selection_notification(display)) {
      auto const name = "_NET_SYSTEM_TRAY_S" + std::to_string(gdk_screen_get_number(screen));
      tray_selection_ = gtk_clipboard_get_for_display(display, gdk_atom_intern(name.c_str(), FALSE));
      g_signal_connect(tray_selection_, "owner-change", G_CALLBACK(TrayOwnerChanged), this);
    }
    GError* error = nullptr;
    bus_ = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &error);
    if (error) { std::fprintf(stderr, "Calendar notifications unavailable: %s\n", error->message); g_error_free(error); }
    if (bus_) notification_signal_ = g_dbus_connection_signal_subscribe(bus_, "org.freedesktop.Notifications",
        "org.freedesktop.Notifications", "ActionInvoked", "/org/freedesktop/Notifications", nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE, NotificationAction, this, nullptr);
    timer_ = g_timeout_add(250, Tick, this);
    signals_[0] = g_unix_signal_add(SIGTERM, Stop, this);
    signals_[1] = g_unix_signal_add(SIGINT, Stop, this);
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    signals_[2] = g_unix_signal_add(SIGUSR1, FixtureRefresh, this);
#endif
    Apply(app);
  }

  void Apply(CalendarApplication const& app) {
    settings_ = app.local.preferences->value;
    widget_visible_ = app.visibility.widget;
    requested_main_visible_ = app.visibility.main;
    refresh_enabled_ = app.controls.refresh->enabled();
    auto const* menu_name = settings_.language == 1 ? "Меню календаря" : "Calendar menu";
    gtk_widget_set_tooltip_text(menu_button_, menu_name);
    atk_object_set_name(gtk_widget_get_accessible(menu_button_), menu_name);
    gtk_status_icon_set_tooltip_text(tray_, settings_.language == 1 ? "Календарь Google" : "Google Calendar");
    gtk_window_set_keep_above(GTK_WINDOW(widget_), settings_.pinned);
    UpdateTrayAccess();
    ApplyWindow(main_, requested_main_visible_, settings_.main_maximized,
                shown_main_, main_maximized_);
    ApplyWindow(widget_, app.visibility.widget, settings_.widget_maximized, shown_widget_, widget_maximized_);
    if (activate_pending_ && requested_main_visible_) {
      gtk_window_present(GTK_WINDOW(main_));
      activate_pending_ = false;
    }
    FitWidget();
    bool const enabled = app.status != CalendarStatus::Disconnected && app.status != CalendarStatus::Reconnect &&
                         app.status != CalendarStatus::AuthorizationFailed;
    reminder_.Update(enabled, app.session.reminder_sequence, app.session.reminder_id,
                     app.session.reminder_title, app.session.reminder_url);
    if (reminder_.TryDeliver([this](std::string const& title) { return Notify(title); }))
      proxy_.Invoke(kCalendarRootId, &CalendarApplication::AcknowledgeReminder, reminder_.displayed_sequence());
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    ObserveFixture(app);
#endif
  }

  void Close(ae::ObjId id) {
    if (id == widget_id_) Action(CalendarWindowAction::HideWidget);
    else if (TrayAvailable()) Action(CalendarWindowAction::HideCalendar);
    else runtime_.RequestStop();
  }

 private:
  bool TrayAvailable() const { return !tray_owner_lost_ && tray_ && gtk_status_icon_is_embedded(tray_); }
  void UpdateTrayAccess() {
    bool const available = TrayAvailable();
    gtk_widget_set_visible(menu_button_, !available);
    // Status icons embed asynchronously. Allow the panel to claim the icon
    // before asking the model to restore the only remaining route to the menu.
    if (available || requested_main_visible_) restore_main_at_ = 0;
    else if (!restore_main_at_) restore_main_at_ = g_get_monotonic_time() + G_TIME_SPAN_SECOND;
  }
  void Action(CalendarWindowAction action) { proxy_.Invoke(kCalendarRootId, &CalendarApplication::RequestWindowAction, action); }
  void Command(CalendarCommand command) { proxy_.Invoke(kCalendarRootId, &CalendarApplication::Submit, command); }
  void ShowMain() {
    activate_pending_ = true;
    if (requested_main_visible_) {
      gtk_window_present(GTK_WINDOW(main_));
      activate_pending_ = false;
    } else Action(CalendarWindowAction::ShowCalendar);
  }
  static void Activate(GtkStatusIcon*, gpointer data) { static_cast<CalendarShell*>(data)->ShowMain(); }
  static void HeaderMenu(GtkButton* button, gpointer data) {
    auto& self = *static_cast<CalendarShell*>(data);
    auto* menu = self.CreateMenu();
    gtk_menu_popup_at_widget(GTK_MENU(menu), GTK_WIDGET(button), GDK_GRAVITY_SOUTH_EAST,
                             GDK_GRAVITY_NORTH_EAST, nullptr);
  }
  static void Embedded(GObject*, GParamSpec*, gpointer data) {
    static_cast<CalendarShell*>(data)->UpdateTrayAccess();
  }
  static void TrayOwnerChanged(GtkClipboard*, GdkEventOwnerChange* event, gpointer data) {
    auto& self = *static_cast<CalendarShell*>(data);
    self.tray_owner_lost_ = event->reason != GDK_OWNER_CHANGE_NEW_OWNER || !event->owner;
    self.UpdateTrayAccess();
  }
  static gboolean Stop(gpointer data) { static_cast<CalendarShell*>(data)->runtime_.RequestStop(); return G_SOURCE_CONTINUE; }
  static gboolean Tick(gpointer data) {
    auto& self = *static_cast<CalendarShell*>(data);
    if (self.restore_main_at_ > 0 && g_get_monotonic_time() >= self.restore_main_at_) {
      self.restore_main_at_ = -1;
      if (!self.TrayAvailable() && !self.requested_main_visible_)
        self.Action(CalendarWindowAction::ShowCalendar);
    }
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    self.ApplyFixtureAction();
#endif
    auto const now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    if (now != self.last_tick_) {
      self.proxy_.Invoke(kCalendarRootId, &CalendarApplication::AdvanceClock);
      if (self.last_tick_ && (now < self.last_tick_ || now - self.last_tick_ > 5)) self.Command(CalendarCommand::Refresh);
      self.last_tick_ = now;
    }
    return G_SOURCE_CONTINUE;
  }
  static gboolean WindowState(GtkWidget* window, GdkEventWindowState* event, gpointer data) {
    auto& self = *static_cast<CalendarShell*>(data);
    if (event->changed_mask & GDK_WINDOW_STATE_MAXIMIZED)
      self.proxy_.Invoke(kCalendarRootId, &CalendarApplication::SetPreference,
          window == self.main_ ? CalendarSetting::MainMaximized : CalendarSetting::WidgetMaximized,
          static_cast<int>((event->new_window_state & GDK_WINDOW_STATE_MAXIMIZED) != 0));
    return FALSE;
  }
  static void MenuCommand(GtkMenuItem* item, gpointer data) {
    auto& self = *static_cast<CalendarShell*>(data);
    switch (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(item), "calendar-action"))) {
      case 1: self.ShowMain(); break;
      case 2: self.Action(CalendarWindowAction::ToggleWidget); break;
      case 3: self.proxy_.Invoke(kCalendarRootId, &CalendarApplication::SetPreference,
                               CalendarSetting::PinWidget, static_cast<int>(!self.settings_.pinned)); break;
      case 4: self.Command(CalendarCommand::Refresh); break;
      case 5: self.runtime_.RequestStop(); break;
    }
  }
  static void Popup(GtkStatusIcon* icon, guint button, guint time, gpointer data) {
    auto& self = *static_cast<CalendarShell*>(data);
    gtk_menu_popup(GTK_MENU(self.CreateMenu()), nullptr, nullptr, gtk_status_icon_position_menu, icon, button, time);
  }
  GtkWidget* CreateMenu() {
    if (menu_) {
      g_object_remove_weak_pointer(G_OBJECT(menu_), reinterpret_cast<gpointer*>(&menu_));
      gtk_widget_destroy(menu_);
    }
    auto* menu = gtk_menu_new();
    menu_ = menu;
    g_object_add_weak_pointer(G_OBJECT(menu), reinterpret_cast<gpointer*>(&menu_));
    char const* en[] = {"Open calendar", widget_visible_ ? "Hide widget" : "Show widget", "Keep widget on top", "Refresh events", "Exit"};
    char const* ru[] = {"Открыть календарь", widget_visible_ ? "Скрыть виджет" : "Показать виджет", "Виджет поверх всех окон", "Обновить события", "Выход"};
    for (int index = 0; index < 5; ++index) {
      auto const label = settings_.language == 1 ? ru[index] : en[index];
      auto* item = index == 2 ? gtk_check_menu_item_new_with_label(label) : gtk_menu_item_new_with_label(label);
      if (index == 2) gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), settings_.pinned);
      if (index == 3) gtk_widget_set_sensitive(item, refresh_enabled_);
      g_object_set_data(G_OBJECT(item), "calendar-action", GINT_TO_POINTER(index + 1));
      g_signal_connect(item, "activate", G_CALLBACK(MenuCommand), this);
      gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    }
    g_signal_connect_swapped(menu, "selection-done", G_CALLBACK(gtk_widget_destroy), menu);
    gtk_widget_show_all(menu);
    main_presenter_->ApplyNativeAppearance(menu);
    return menu;
  }
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
  void ApplyFixtureAction() {
    auto const* path = std::getenv("APPTRAVERSE_CALENDAR_FIXTURE_ACTION_FILE");
    if (!path || !*path) return;
    gchar* contents{};
    if (!g_file_get_contents(path, &contents, nullptr, nullptr)) return;
    std::string const action{contents};
    g_free(contents);
    g_remove(path);
    if (action == "hide-main") Action(CalendarWindowAction::HideCalendar);
    else if (action == "language-ru" || action == "language-en") {
      auto* language = FindControl(main_, "apptraverse-control-108");
      if (GTK_IS_COMBO_BOX(language))
        gtk_combo_box_set_active(GTK_COMBO_BOX(language), action == "language-ru" ? 1 : 0);
    } else if (action == "scroll") {
      auto* scroll = FindControl(main_, "apptraverse-control-105");
      auto* child = gtk_bin_get_child(GTK_BIN(scroll));
      if (GTK_IS_VIEWPORT(child)) child = gtk_bin_get_child(GTK_BIN(child));
      auto* row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(child), 4);
      GtkAllocation bounds{};
      gtk_widget_get_allocation(GTK_WIDGET(row), &bounds);
      gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll)),
                               bounds.y + 3.0);
    } else if (action == "refresh") {
      auto* refresh = FindControl(main_, "apptraverse-control-103");
      if (GTK_IS_BUTTON(refresh) && gtk_widget_is_sensitive(refresh))
        gtk_button_clicked(GTK_BUTTON(refresh));
    }
  }
  static gboolean FixtureRefresh(gpointer data) {
    static_cast<CalendarShell*>(data)->Command(CalendarCommand::Refresh);
    return G_SOURCE_CONTINUE;
  }
  void ObserveFixture(CalendarApplication const& app) {
    auto const* file = std::getenv("APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE");
    if (!file || !*file) return;
    auto* state = g_key_file_new();
    auto* status = FindControl(main_, "apptraverse-control-101");
    auto* clock = FindControl(widget_, "apptraverse-control-106");
    auto* list = FindControl(main_, "apptraverse-control-105");
    int rows = 0;
    int top = -1;
    double offset = 0;
    std::vector<char const*> labels;
    if (list && GTK_IS_BIN(list)) {
      auto* child = gtk_bin_get_child(GTK_BIN(list));
      if (GTK_IS_VIEWPORT(child)) child = gtk_bin_get_child(GTK_BIN(child));
      if (GTK_IS_LIST_BOX(child)) {
        auto* children = gtk_container_get_children(GTK_CONTAINER(child));
        rows = g_list_length(children); g_list_free(children);
        offset = gtk_adjustment_get_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(list)));
        auto* row = gtk_list_box_get_row_at_y(GTK_LIST_BOX(child), static_cast<int>(offset));
        if (row) top = gtk_list_box_row_get_index(row);
        for (int index = 0; index < rows; ++index) {
          auto* entry = gtk_list_box_get_row_at_index(GTK_LIST_BOX(child), index);
          if (!entry) break;
          auto* label = gtk_bin_get_child(GTK_BIN(entry));
          if (GTK_IS_LABEL(label)) labels.push_back(gtk_label_get_text(GTK_LABEL(label)));
        }
      }
    }
    g_key_file_set_integer(state, "Calendar", "rows", rows);
    auto* header = GTK_HEADER_BAR(gtk_window_get_titlebar(GTK_WINDOW(main_)));
    g_key_file_set_string(state, "Calendar", "header-title", gtk_header_bar_get_title(header));
    g_key_file_set_integer(state, "Calendar", "top-row", top);
    g_key_file_set_double(state, "Calendar", "scroll-offset", offset);
    g_key_file_set_integer(state, "Calendar", "model-top-row", app.local.view->top_row);
    g_key_file_set_string(state, "Calendar", "top-meeting", app.local.view->top_meeting.c_str());
    if (rows > 4 && labels.size() == static_cast<std::size_t>(rows)) {
      g_key_file_set_string_list(state, "Calendar", "row-labels", labels.data(), labels.size());
      g_key_file_set_boolean(state, "Calendar", "rows-3-and-4-same-label",
          g_strcmp0(labels[3], labels[4]) == 0);
    }
    for (auto const& label : kCalendarDropdownLabels) {
      auto const id = std::to_string(label.control);
      auto* combo = FindControl(main_, ("apptraverse-control-" + id).c_str());
      auto const* name = combo ? atk_object_get_name(gtk_widget_get_accessible(combo)) : nullptr;
      g_key_file_set_string(state, "Calendar", ("dropdown-name-" + id).c_str(), name ? name : "");
    }
    g_key_file_set_string(state, "Calendar", "status", status && GTK_IS_LABEL(status) ? gtk_label_get_text(GTK_LABEL(status)) : "");
    g_key_file_set_string(state, "Calendar", "clock", clock && GTK_IS_LABEL(clock) ? gtk_label_get_text(GTK_LABEL(clock)) : "");
    g_key_file_set_boolean(state, "Calendar", "pinned", settings_.pinned);
    g_key_file_set_boolean(state, "Calendar", "main-visible", gtk_widget_get_visible(main_));
    g_key_file_set_boolean(state, "Calendar", "main-requested", requested_main_visible_);
    g_key_file_set_boolean(state, "Calendar", "tray-available", TrayAvailable());
    g_key_file_set_boolean(state, "Calendar", "header-menu", gtk_widget_get_visible(menu_button_));
    g_key_file_set_boolean(state, "Calendar", "widget-visible", gtk_widget_get_visible(widget_));
    auto* horizontal = gtk_scrolled_window_get_hscrollbar(GTK_SCROLLED_WINDOW(widget_viewport_));
    auto* vertical = gtk_scrolled_window_get_vscrollbar(GTK_SCROLLED_WINDOW(widget_viewport_));
    // show_all leaves the scrollbar's own visible property set even when the
    // scrolled window excludes it under GTK_POLICY_NEVER. Mapping determines
    // whether the scrollbar actually appears in the native window.
    g_key_file_set_boolean(state, "Calendar", "widget-scrollbars", gtk_widget_get_mapped(horizontal) || gtk_widget_get_mapped(vertical));
    GtkPolicyType horizontal_policy{}, vertical_policy{};
    gtk_scrolled_window_get_policy(GTK_SCROLLED_WINDOW(widget_viewport_), &horizontal_policy, &vertical_policy);
    g_key_file_set_boolean(state, "Calendar", "widget-scrollbars-disabled",
        horizontal_policy == GTK_POLICY_NEVER && vertical_policy == GTK_POLICY_NEVER);
    auto* meeting = FindControl(widget_, "apptraverse-control-107");
    if (meeting && GTK_IS_LABEL(meeting)) {
      int text_width{}, text_height{};
      pango_layout_get_pixel_size(gtk_label_get_layout(GTK_LABEL(meeting)), &text_width, &text_height);
      g_key_file_set_boolean(state, "Calendar", "widget-text-fits",
          text_width <= gtk_widget_get_allocated_width(meeting) &&
          text_height <= gtk_widget_get_allocated_height(meeting));
      g_key_file_set_integer(state, "Calendar", "widget-text-height", text_height);
      g_key_file_set_integer(state, "Calendar", "widget-label-height", gtk_widget_get_allocated_height(meeting));
    }
    gsize length{}; auto* bytes = g_key_file_to_data(state, &length, nullptr);
    GError* error = nullptr;
    if (!g_file_set_contents(file, bytes, length, &error)) {
      std::fprintf(stderr, "Calendar fixture observation failed: %s\n", error->message); g_error_free(error);
    }
    g_free(bytes); g_key_file_unref(state);
  }
#endif
  void ApplyWindow(GtkWidget* window, bool visible, bool maximized, bool& previous,
                   std::optional<bool>& previous_maximized) {
    if (!previous_maximized || *previous_maximized != maximized) {
      if (maximized) gtk_window_maximize(GTK_WINDOW(window));
      else gtk_window_unmaximize(GTK_WINDOW(window));
      previous_maximized = maximized;
    }
    if (visible != previous) {
      if (visible) {
        gtk_widget_show(window);
      } else gtk_widget_hide(window);
      previous = visible;
    }
  }
  void FitWidget() {
    if (settings_.widget_maximized || !gtk_widget_get_visible(widget_)) return;
    auto* clock = clock_;
    auto* meeting = meeting_;
    int clock_width{}, clock_natural{}, meeting_width{}, meeting_natural{};
    gtk_widget_get_preferred_width(clock, &clock_width, &clock_natural);
    gtk_widget_get_preferred_width(meeting, &meeting_width, &meeting_natural);
    int const width = std::clamp(std::max(clock_natural, meeting_natural) + 28, 260, 480);
    int minimum{}, clock_height{}, meeting_height{};
    gtk_widget_get_preferred_height_for_width(clock, width - 28, &minimum, &clock_height);
    gtk_widget_get_preferred_height_for_width(meeting, width - 28, &minimum, &meeting_height);
    int const height = clock_height + meeting_height + 36;
    if (width != fit_width_ || height != fit_height_) {
      fit_width_ = width; fit_height_ = std::max(height, 100);
      gtk_window_resize(GTK_WINDOW(widget_), fit_width_, fit_height_);
    }
  }
  bool Notify(std::string const& title) {
    if (!bus_) return false;
    GVariantBuilder actions;
    g_variant_builder_init(&actions, G_VARIANT_TYPE("as"));
    g_variant_builder_add(&actions, "s", "default");
    g_variant_builder_add(&actions, "s", settings_.language == 1 ? "Открыть" : "Open");
    GVariantBuilder hints;
    g_variant_builder_init(&hints, G_VARIANT_TYPE("a{sv}"));
    GError* error = nullptr;
    auto* result = g_dbus_connection_call_sync(bus_, "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
        "org.freedesktop.Notifications", "Notify", g_variant_new("(susssasa{sv}i)", "AppTraverse Calendar", 0u,
        "x-office-calendar", settings_.language == 1 ? "Ближайшая встреча" : "Upcoming meeting", title.c_str(),
        &actions, &hints, -1), G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 1000, nullptr, &error);
    if (error) { g_error_free(error); return false; }
    if (!result) return false;
    g_variant_get(result, "(u)", &notification_id_);
    g_variant_unref(result);
    return true;
  }
  static void NotificationAction(GDBusConnection*, gchar const*, gchar const*, gchar const*, gchar const*,
                                 GVariant* parameters, gpointer data) {
    auto& self = *static_cast<CalendarShell*>(data);
    guint id{}; gchar const* action{};
    g_variant_get(parameters, "(u&s)", &id, &action);
    if (id != self.notification_id_ || g_strcmp0(action, "default")) return;
    auto const& url = self.reminder_.active_url();
    GError* error = nullptr;
    bool const valid = url.starts_with("https://") && url.size() < 4096 &&
        std::none_of(url.begin(), url.end(), [](unsigned char c) { return c <= ' ' || c == 127; });
    if (!valid || !g_app_info_launch_default_for_uri(url.c_str(), nullptr, &error)) self.ShowMain();
    if (error) g_error_free(error);
  }

  ApplicationModelRuntime& runtime_;
  ModelObjectProxy proxy_;
  GtkWidget* main_{};
  GtkWidget* widget_{};
  GtkWidget* clock_{};
  GtkWidget* meeting_{};
  GtkWidget* menu_button_{};
  GtkWidget* menu_{};
  ui::linux::LinuxDesktopWindowPresenter* main_presenter_{};
  GtkWidget* widget_viewport_{};
  GtkStatusIcon* tray_{};
  GtkClipboard* tray_selection_{};
  bool tray_owner_lost_{};
  GDBusConnection* bus_{};
  guint notification_signal_{}, notification_id_{}, timer_{}, signals_[3]{};
  ae::ObjId main_id_{}, widget_id_{};
  CalendarPreferences settings_{0, ui::UiThemeMode::kAuto, false, true, true, false, false};
  CalendarReminderDelivery reminder_;
  bool shown_main_{true}, shown_widget_{true};
  bool widget_visible_{true}, refresh_enabled_{false}, requested_main_visible_{true}, activate_pending_{};
  std::optional<bool> main_maximized_, widget_maximized_;
  int fit_width_{}, fit_height_{};
  std::int64_t last_tick_{};
  gint64 restore_main_at_{};
};

int RunCalendar(DesktopProfileDirectories const& profile) {
  auto const environment = ui::linux::ReadLinuxDeviceEnvironment();
  ApplicationModelRuntime runtime;
  CalendarService service([&runtime](CalendarSnapshot snapshot) {
    runtime.Post([snapshot = std::move(snapshot)](ae::Domain& domain) mutable {
      domain.Find(kCalendarRootId).as<CalendarApplication>()->Receive(std::move(snapshot));
    });
  });
  CalendarShell shell{runtime};
  int result = 1;
  linux::LinuxApplicationHostCallbacks callbacks;
  callbacks.run_model = [&](ApplicationPublishedCallback publish) {
    ae::RamDomainStorage user, local;
#ifndef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
    if ((!profile.user.empty() && !LoadUserStorageFile(user, profile.user)) ||
        (!profile.local.empty() && !LoadUserStorageFile(local, profile.local))) {
      std::fputs("Could not load Calendar state\n", stderr); return;
    }
    if (!ValidateCalendarPartitions(user, local)) {
      std::fputs("Invalid Calendar S0 USER or LOCAL partition\n", stderr); return;
    }
#endif
    ApplicationModelSessionHooks<CalendarApplication> hooks;
    hooks.prepare = [&](CalendarApplication& app) {
      app.Prepare([&service](CalendarCommand command) { service.Submit(command); });
      app.main_window->device_state->ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
    };
    hooks.persist = [&](CalendarApplication& app) {
      bool success = true;
      if (!profile.user.empty()) {
        auto const& state = app.user_state;
        auto const saved = ae::DomainGraph{state.domain()}.SaveRoot(state.cached(), state.id());
        success = saved.IsOk() && SaveUserStorageFile(user, profile.user);
      }
      if (!profile.local.empty()) {
        auto save = [](auto const& root) { return ae::DomainGraph{root.domain()}.SaveRoot(root.cached(), root.id()).IsOk(); };
        bool const device = save(app.main_window->device_state);
        bool const preferences = save(app.local.preferences);
        bool const view = save(app.local.view);
        bool const written = device && preferences && view && SaveUserStorageFile(local, profile.local);
        success = device && preferences && view && written && success;
      }
      if (!success) std::fputs("Could not save Calendar state\n", stderr);
      return success ? 0 : 1;
    };
#ifdef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
    ae::RamDomainStorage backing;
    BuildCalendarSupply(backing);
    result = RunClientLocalApplicationModelSession(user, local, backing, CollectCalendarSupplyConstantIds(backing),
        kCalendarRootId, runtime, std::move(publish), hooks);
#else
    result = RunEmbeddedApplicationModelSession(user, local, embedded_distilled::calendar::kEmbeddedGraph,
        runtime, std::move(publish), hooks);
#endif
  };
  callbacks.request_stop = [&runtime] { runtime.RequestStop(); };
  callbacks.on_desktop_window_close = [&](ae::Obj&, ae::Obj& closed, ModelObjectProxy&) { shell.Close(closed.obj_id); };
  callbacks.after_initial = [&](ae::Obj& root) { shell.Attach(static_cast<CalendarApplication&>(root)); };
  callbacks.after_incremental = [&](ae::Obj& root) { shell.Apply(static_cast<CalendarApplication&>(root)); };
  linux::LinuxApplicationHost host{runtime, std::move(callbacks)};
  host.Run();
  return result;
}
}  // namespace
}  // namespace apptraverse::example::calendar

int main() {
  using namespace apptraverse;
  using namespace apptraverse::example::calendar;
  if (!gtk_init_check(nullptr, nullptr)) { std::fputs("Calendar requires a graphical desktop\n", stderr); return 1; }
  EnsureCoreObjectRegistration();
  ui::linux::EnsureLinuxUiPresenterRegistration();
  RegisterCalendarModel();
  EnsureCalendarPresenterRegistration();
  DesktopProfileDirectories profile;
#if !defined(APPTRAVERSE_CALENDAR_DEBUG_SUPPLY)
  auto resolved = ResolveDesktopProfile(kCalendarProfileName);
  if (!resolved) { std::fputs("Could not resolve Calendar profile\n", stderr); return 1; }
  profile = std::move(*resolved);
#endif
  return RunCalendar(profile);
}
