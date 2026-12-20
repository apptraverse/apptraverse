#include "calendar_presenters.h"

#include <algorithm>
#include <utility>

#include "apptraverse/model_object_proxy.h"
#include "apptraverse/platform/linux/linux_fatal.h"
#include "apptraverse/platform/linux/linux_ui_client_mount.h"

namespace apptraverse::example::calendar {
namespace {
APPTRAVERSE_REGISTER(LinuxCalendarClockPresenter);
APPTRAVERSE_REGISTER(LinuxCalendarDropDownPresenter);
APPTRAVERSE_REGISTER(LinuxCalendarMeetingListPresenter);

ui::linux::LinuxDesktopWindowPresenter& Desktop(ui::UiWindowPresenter::ptr const& window) {
  return *static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window.operator->());
}

void Place(ui::UiListContainerPresenter& presenter, GtkWidget* widget) {
  auto const frame = presenter.window_presenter->ResolveChildLayout(
      {presenter.layout_x, presenter.layout_y, presenter.layout_width,
       presenter.layout_height, presenter.control_id});
  ui::linux::SetClientMountChildFrameIfChanged(widget, frame.x, frame.y, frame.width, frame.height);
}
}  // namespace

void EnsureCalendarPresenterRegistration() {
  (void)g_apptraverse_registrar_LinuxCalendarClockPresenter;
  (void)g_apptraverse_registrar_LinuxCalendarDropDownPresenter;
  (void)g_apptraverse_registrar_LinuxCalendarMeetingListPresenter;
}

void LinuxCalendarClockPresenter::OnLoad() {
  LinuxTextControlPresenter::OnLoad();
  auto* attributes = pango_attr_list_new();
  pango_attr_list_insert(attributes, pango_attr_scale_new(2.0));
  gtk_label_set_attributes(GTK_LABEL(NativeWidget()), attributes);
  pango_attr_list_unref(attributes);
  Desktop(window_presenter).RefreshLayout();
}

void LinuxCalendarDropDownPresenter::OnLoad() {
  combo_ = gtk_combo_box_text_new();
  if (!combo_) FatalLinux("gtk_combo_box_text_new Calendar");
  gtk_widget_set_name(combo_, ("apptraverse-control-" + std::to_string(control_id)).c_str());
  gtk_fixed_put(GTK_FIXED(window_presenter->NativeChildParentHandle()), combo_, 0, 0);
  g_signal_connect(combo_, "changed", G_CALLBACK(Changed), this);
  g_signal_connect(combo_, "notify::popup-shown", G_CALLBACK(PopupChanged), this);
  OnModelChanged();
  gtk_widget_show(combo_);
  Desktop(window_presenter).RegisterChildControl(combo_, control_id);
}

void LinuxCalendarDropDownPresenter::OnModelChanged() {
  auto const language = window_presenter->locale->language_index();
  auto const label = std::find_if(kCalendarDropdownLabels.begin(), kCalendarDropdownLabels.end(),
      [this](auto const& entry) { return entry.control == control_id; });
  if (label != kCalendarDropdownLabels.end()) {
    auto* accessible = gtk_widget_get_accessible(combo_);
    if (g_strcmp0(atk_object_get_name(accessible), label->Name(language)) != 0)
      atk_object_set_name(accessible, label->Name(language));
  }
  gboolean open{};
  g_object_get(combo_, "popup-shown", &open, nullptr);
  if (open) return;
  applying_ = true;
  auto labels = ResolveListRowPrimaryTexts(language);
  if (labels != labels_) {
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combo_));
    for (auto const& label : labels) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_), label.c_str());
    labels_ = std::move(labels);
  }
  auto const selection = container->selection_index;
  if (!submitted_ || *submitted_ == selection) {
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo_), selection);
    submitted_.reset();
  }
  Place(*this, combo_);
  applying_ = false;
}

void LinuxCalendarDropDownPresenter::Changed(GtkComboBox* combo, gpointer data) {
  auto& self = *static_cast<LinuxCalendarDropDownPresenter*>(data);
  if (self.applying_ || !self.notify_list_selection_change) return;
  auto const selected = gtk_combo_box_get_active(combo);
  if (selected >= 0 && self.submitted_ != selected) {
    self.submitted_ = selected;
    self.SubmitListRowSelectionChangedFromUi(static_cast<std::size_t>(selected));
  }
}

void LinuxCalendarDropDownPresenter::PopupChanged(GObject*, GParamSpec*, gpointer data) {
  static_cast<LinuxCalendarDropDownPresenter*>(data)->OnModelChanged();
}

void LinuxCalendarDropDownPresenter::OnUnload() {
  g_signal_handlers_disconnect_by_data(combo_, this);
  Desktop(window_presenter).UnregisterChildControl(combo_);
  gtk_widget_destroy(combo_);
  combo_ = nullptr;
  labels_.clear();
  submitted_.reset();
}

void LinuxCalendarMeetingListPresenter::OnLoad() {
  scroll_ = gtk_scrolled_window_new(nullptr, nullptr);
  list_ = gtk_list_box_new();
  if (!scroll_ || !list_) FatalLinux("create Calendar meeting list");
  gtk_list_box_set_selection_mode(GTK_LIST_BOX(list_), GTK_SELECTION_NONE);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_container_add(GTK_CONTAINER(scroll_), list_);
  gtk_widget_set_name(scroll_, ("apptraverse-control-" + std::to_string(control_id)).c_str());
  gtk_fixed_put(GTK_FIXED(window_presenter->NativeChildParentHandle()), scroll_, 0, 0);
  g_signal_connect(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll_)),
                   "value-changed", G_CALLBACK(Scrolled), this);
  OnModelChanged();
  gtk_widget_show_all(scroll_);
  Desktop(window_presenter).RegisterChildControl(scroll_, control_id);
}

void LinuxCalendarMeetingListPresenter::OnModelChanged() {
  applying_ = true;
  auto labels = ResolveListRowPrimaryTexts(window_presenter->locale->language_index());
  bool const replaced = labels != labels_;
  if (replaced) {
    auto* children = gtk_container_get_children(GTK_CONTAINER(list_));
    for (auto* next = children; next; next = next->next) gtk_widget_destroy(GTK_WIDGET(next->data));
    g_list_free(children);
    for (auto const& text : labels) {
      auto* label = gtk_label_new(text.c_str());
      if (!label) FatalLinux("create Calendar meeting label");
      gtk_label_set_xalign(GTK_LABEL(label), 0);
      gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
      gtk_widget_set_tooltip_text(label, text.c_str());
      gtk_widget_set_margin_top(label, 5);
      gtk_widget_set_margin_bottom(label, 5);
      gtk_list_box_insert(GTK_LIST_BOX(list_), label, -1);
    }
    labels_ = std::move(labels);
    gtk_widget_show_all(list_);
    Desktop(window_presenter).ApplyNativeAppearance(list_);
  }
  Place(*this, scroll_);
  if (replaced || published_top_ != view->top_row) {
    bool const own_scroll = !replaced && submitted_top_.has_value();
    published_top_ = view->top_row;
    if (submitted_top_ == view->top_row || replaced) submitted_top_.reset();
    if (!own_scroll) {
      ApplyTop();
      if (!restore_idle_) restore_idle_ = g_idle_add(RestoreTop, this);
    }
  }
  applying_ = false;
}

void LinuxCalendarMeetingListPresenter::ApplyTop() {
  if (labels_.empty()) return;
  auto const top = std::clamp(view->top_row, 0, static_cast<int>(labels_.size() - 1));
  auto* row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(list_), top);
  if (!row) return;
  GtkAllocation bounds{};
  gtk_widget_get_allocation(GTK_WIDGET(row), &bounds);
  auto* adjustment = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll_));
  gtk_adjustment_set_value(adjustment, bounds.y);
}

gboolean LinuxCalendarMeetingListPresenter::RestoreTop(gpointer data) {
  auto& self = *static_cast<LinuxCalendarMeetingListPresenter*>(data);
  self.restore_idle_ = 0;
  self.applying_ = true;
  self.ApplyTop();
  self.applying_ = false;
  return G_SOURCE_REMOVE;
}

void LinuxCalendarMeetingListPresenter::Scrolled(GtkAdjustment* adjustment, gpointer data) {
  auto& self = *static_cast<LinuxCalendarMeetingListPresenter*>(data);
  if (self.applying_ || self.restore_idle_) return;
  auto* row = gtk_list_box_get_row_at_y(GTK_LIST_BOX(self.list_),
                                       static_cast<int>(gtk_adjustment_get_value(adjustment)));
  if (!row) return;
  int const top = gtk_list_box_row_get_index(row);
  if (self.submitted_top_ != top) {
    self.submitted_top_ = top;
    self.model_proxy->Invoke(self.application.id(), &CalendarApplication::SetListTop, top);
  }
}

void LinuxCalendarMeetingListPresenter::OnUnload() {
  if (restore_idle_) g_source_remove(std::exchange(restore_idle_, 0));
  g_signal_handlers_disconnect_by_data(
      gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll_)), this);
  Desktop(window_presenter).UnregisterChildControl(scroll_);
  gtk_widget_destroy(scroll_);
  scroll_ = list_ = nullptr;
  labels_.clear();
  submitted_top_.reset();
  published_top_.reset();
}

}  // namespace apptraverse::example::calendar
