#include "apptraverse/platform/linux/linux_ui_list_presenter.h"

#include <algorithm>
#include <cmath>

#include "apptraverse/platform/linux/linux_fatal.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "apptraverse/platform/linux/linux_ui_client_mount.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_localization_string.h"

namespace apptraverse::ui::linux {

void LinuxListContainerPresenter::OnRowSelected(GtkListBox* box,
                                              GtkListBoxRow* row,
                                              gpointer user_data) {
  auto* self = static_cast<LinuxListContainerPresenter*>(user_data);
  (void)box;
  self->HandleRowSelected(row);
}

void LinuxListContainerPresenter::HandleRowSelected(GtkListBoxRow* row) {
  if (applying_mirror_sync_ || !notify_list_selection_change || row == nullptr) {
    return;
  }
  int const index = gtk_list_box_row_get_index(row);
  if (index < 0) {
    return;
  }
  SubmitListRowSelectionChangedFromUi(static_cast<std::size_t>(index));
}

void LinuxListContainerPresenter::OnRowActivated(GtkListBox* box,
                                                GtkListBoxRow* row,
                                                gpointer user_data) {
  (void)box;
  auto* self = static_cast<LinuxListContainerPresenter*>(user_data);
  if (self->applying_mirror_sync_ || row == nullptr) {
    return;
  }
  int const index = gtk_list_box_row_get_index(row);
  if (index >= 0) {
    self->SubmitListRowActivatedFromUi(static_cast<std::size_t>(index));
  }
}

void LinuxListContainerPresenter::OnLoad() {
  auto* parent = static_cast<GtkWidget*>(
      window_presenter->NativeChildParentHandle());

  ui::UiControlLayout const layout =
      window_presenter->ResolveChildLayout({layout_x, layout_y, layout_width,
                                            layout_height, control_id});

  list_box_ = gtk_list_box_new();
  if (list_box_ == nullptr) {
    FatalLinux("gtk_list_box_new");
  }
  gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(list_box_), FALSE);
  unloading_ = false;
  restored_scroll_ = false;
  last_native_scroll_.reset();
  pending_native_scroll_.reset();
  last_model_scroll_.reset();
  if (PresentationScrollAnchor()) {
    scroll_viewport_ = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_viewport_),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll_viewport_), list_box_);
    scroll_adjustment_ = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll_viewport_));
    g_signal_connect(scroll_adjustment_, "value-changed", G_CALLBACK(OnAdjustmentValueChanged), this);
    g_signal_connect(scroll_adjustment_, "changed", G_CALLBACK(OnAdjustmentChanged), this);
    for (auto* widget : {list_box_, scroll_viewport_}) {
      gtk_widget_add_events(widget, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK | GDK_KEY_PRESS_MASK);
      g_signal_connect(widget, "size-allocate", G_CALLBACK(OnScrollSizeAllocated), this);
      g_signal_connect(widget, "scroll-event", G_CALLBACK(OnNativeScrollInput), this);
      g_signal_connect(widget, "key-press-event", G_CALLBACK(OnNativeScrollInput), this);
    }
    auto* scrollbar = gtk_scrolled_window_get_vscrollbar(GTK_SCROLLED_WINDOW(scroll_viewport_));
    g_signal_connect(scrollbar, "change-value", G_CALLBACK(OnRangeChangeValue), this);
  }
  gtk_widget_set_size_request(LayoutWidget(), layout.width, layout.height);
  row_selected_handler_ = g_signal_connect(
      list_box_, "row-selected", G_CALLBACK(OnRowSelected), this);
  row_activated_handler_ = g_signal_connect(
      list_box_, "row-activated", G_CALLBACK(OnRowActivated), this);
  gtk_fixed_put(GTK_FIXED(parent), LayoutWidget(), layout.x, layout.y);
  gtk_widget_show_all(LayoutWidget());
  SyncFromMirror();
  static_cast<LinuxDesktopWindowPresenter*>(window_presenter.operator->())->RegisterChildControl(LayoutWidget(), control_id);
}

LinuxListContainerPresenter::NativeRow
LinuxListContainerPresenter::CreateNativeRow(ae::ObjId row_id,
                                             std::string const& label) {
  NativeRow native{};
  native.row_id = row_id;
  native.row = gtk_list_box_row_new();
  native.label = gtk_label_new(label.c_str());
  if (native.row == nullptr || native.label == nullptr) {
    FatalLinux("create GTK list row");
  }
  native.text = label;
  gtk_widget_set_halign(native.label, GTK_ALIGN_START);
  gtk_widget_set_tooltip_text(native.row, label.c_str());
  gtk_container_add(GTK_CONTAINER(native.row), native.label);
  gtk_widget_show_all(native.row);
  return native;
}

void LinuxListContainerPresenter::SyncFromMirror() {
  applying_mirror_sync_ = true;
  auto const model_scroll = PresentationScrollAnchor();
  bool const native_echo = pending_native_scroll_.has_value();
  bool restore_scroll = scroll_viewport_ && (!restored_scroll_ ||
      (model_scroll != last_model_scroll_ && !native_echo));
  last_model_scroll_ = model_scroll;
  if (pending_native_scroll_ && model_scroll == pending_native_scroll_)
    pending_native_scroll_.reset();
  int const language_index = window_presenter->locale->language_index();
  auto const accessible_title =
      window_presenter->ResolvePresentedWindowTitle(language_index);
  auto* accessible = gtk_widget_get_accessible(list_box_);
  auto const* accessible_name = atk_object_get_name(accessible);
  if (accessible_title != (accessible_name ? accessible_name : ""))
    atk_object_set_name(accessible, accessible_title.c_str());
  GtkListBox* const box = GTK_LIST_BOX(list_box_);

  // Layout may change after load (adaptive catalog chrome).
  ui::UiControlLayout const layout =
      window_presenter->ResolveChildLayout({layout_x, layout_y, layout_width,
                                            layout_height, control_id});
  SetClientMountChildFrameIfChanged(LayoutWidget(), layout.x, layout.y, layout.width, layout.height);

  std::vector<NativeRow> previous = std::move(native_rows_);
  bool added_rows = false;
  native_rows_.clear();
  native_rows_.reserve(container->rows.size());
  for (UiListRow::ptr const& row : container->rows) {
    ae::ObjId const row_id = row.id();
    std::string const label =
        ResolveListRowPrimaryText(row, language_index);
    auto existing = std::find_if(
        previous.begin(), previous.end(),
        [&](NativeRow const& native) { return native.row_id == row_id; });
    if (existing == previous.end()) {
      native_rows_.push_back(CreateNativeRow(row_id, label));
      added_rows = true;
      restore_scroll = true;
      continue;
    }
    NativeRow native = *existing;
    previous.erase(existing);
    if (native.text != label) {
      restore_scroll = true;
      gtk_label_set_text(GTK_LABEL(native.label), label.c_str());
      gtk_widget_set_tooltip_text(native.row, label.c_str());
      native.text = label;
    }
    native_rows_.push_back(native);
  }
  for (NativeRow const& removed : previous) {
    restore_scroll = true;
    gtk_widget_destroy(removed.row);
  }

  for (std::size_t i = 0; i < native_rows_.size(); ++i) {
    GtkWidget* const row = native_rows_[i].row;
    int const index = static_cast<int>(i);
    if (gtk_widget_get_parent(row) == nullptr) {
      gtk_list_box_insert(box, row, index);
      continue;
    }
    if (gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(row)) == index) {
      continue;
    }
    restore_scroll = true;
    g_object_ref(row);
    gtk_container_remove(GTK_CONTAINER(box), row);
    gtk_list_box_insert(box, row, index);
    g_object_unref(row);
  }

  if (added_rows)
    static_cast<LinuxDesktopWindowPresenter*>(window_presenter.operator->())->ApplyNativeAppearance(list_box_);
  if (notify_list_selection_change) {
    std::int32_t const desired = container->PresentationSelectionIndex();
    GtkListBoxRow* const current = gtk_list_box_get_selected_row(box);
    GtkListBoxRow* const target =
        desired == -1
            ? nullptr
            : GTK_LIST_BOX_ROW(native_rows_[static_cast<std::size_t>(desired)].row);
    if (target != current) {
      restore_scroll = true;
      if (target != nullptr) {
        gtk_list_box_select_row(box, target);
      } else {
        gtk_list_box_unselect_all(box);
      }
    }
  }

  // Selection, row reordering and text/layout changes can scroll GTK as a
  // side effect. Restore the LOCAL referent after GTK measures this frame;
  // these effects never become new user observations.
  if (restore_scroll) QueueScrollRestore();
  applying_mirror_sync_ = false;
}

void LinuxListContainerPresenter::OnModelChanged() { SyncFromMirror(); static_cast<LinuxDesktopWindowPresenter*>(window_presenter.operator->())->RefreshLayout(); }

void LinuxListContainerPresenter::OnUnload() {
  unloading_ = true;
  if (scroll_tick_) {
    gtk_widget_remove_tick_callback(scroll_viewport_, scroll_tick_);
    scroll_tick_ = 0;
  }
  if (scroll_viewport_) {
    auto* scrollbar = gtk_scrolled_window_get_vscrollbar(GTK_SCROLLED_WINDOW(scroll_viewport_));
    for (auto* object : {G_OBJECT(scroll_adjustment_), G_OBJECT(scrollbar),
                         G_OBJECT(scroll_viewport_), G_OBJECT(list_box_)})
      g_signal_handlers_disconnect_by_data(object, this);
  } else {
    g_signal_handler_disconnect(list_box_, row_selected_handler_);
    g_signal_handler_disconnect(list_box_, row_activated_handler_);
  }
  row_selected_handler_ = 0;
  row_activated_handler_ = 0;
  static_cast<LinuxDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(LayoutWidget());
  gtk_widget_destroy(LayoutWidget());
  list_box_ = nullptr;
  scroll_viewport_ = nullptr;
  scroll_adjustment_ = nullptr;
  native_rows_.clear();
  restore_scroll_anchor_.reset();
  last_model_scroll_.reset();
  pending_native_scroll_.reset();
  last_native_scroll_.reset();
  pending_scroll_restore_ = false;
  list_width_ = list_height_ = viewport_width_ = viewport_height_ = 0;
}

std::optional<UiListScrollAnchor> LinuxListContainerPresenter::CaptureNativeScroll() const {
  if (!scroll_adjustment_ || gtk_adjustment_get_page_size(scroll_adjustment_) <= 0) return std::nullopt;
  if (native_rows_.empty()) return UiListScrollAnchor{ae::ObjId{}, 0};
  double const top = gtk_adjustment_get_value(scroll_adjustment_);
  for (auto const& native : native_rows_) {
    GtkAllocation allocation{};
    gtk_widget_get_allocation(native.row, &allocation);
    int x{}, y{};
    if (allocation.height <= 0 || !gtk_widget_translate_coordinates(native.row, list_box_, 0, 0, &x, &y))
      return std::nullopt;
    if (top < y + allocation.height) {
      auto const offset = std::clamp(static_cast<int>(std::lround(top - y)), 0, allocation.height - 1);
      return UiListScrollAnchor{native.row_id, offset};
    }
  }
  return std::nullopt;
}

void LinuxListContainerPresenter::QueueScrollRestore() {
  if (!scroll_viewport_ || unloading_) return;
  auto const model = PresentationScrollAnchor();
  if (!model) return;
  if (pending_native_scroll_ && (*model == *pending_native_scroll_ ||
      std::none_of(native_rows_.begin(), native_rows_.end(), [&](auto const& row) {
        return row.row_id == pending_native_scroll_->row_id;
      }))) pending_native_scroll_.reset();
  // A mirror can lag behind an ongoing native gesture. Never pull that gesture
  // back to an earlier publication while its latest observation is in flight.
  restore_scroll_anchor_ = pending_native_scroll_ ? pending_native_scroll_ : model;
  pending_scroll_restore_ = true;
  restore_wait_frames_ = 1;
  if (!scroll_tick_)
    scroll_tick_ = gtk_widget_add_tick_callback(scroll_viewport_, OnRestoreScrollTick, this, nullptr);
}

void LinuxListContainerPresenter::BeginNativeScroll() {
  if (!scroll_viewport_ || unloading_ || applying_mirror_sync_ || restoring_scroll_) return;
  if (scroll_tick_) {
    gtk_widget_remove_tick_callback(scroll_viewport_, scroll_tick_);
    scroll_tick_ = 0;
  }
  pending_scroll_restore_ = false;
  restored_scroll_ = true;
  last_native_scroll_ = CaptureNativeScroll();
}

void LinuxListContainerPresenter::ObserveNativeScroll() {
  if (unloading_ || applying_mirror_sync_ || restoring_scroll_ ||
      pending_scroll_restore_ || !restored_scroll_) return;
  auto const anchor = CaptureNativeScroll();
  if (!anchor || last_native_scroll_ == anchor) return;
  last_native_scroll_ = anchor;
  pending_native_scroll_ = anchor;
  SubmitListScrollFromUi(*anchor);
}

void LinuxListContainerPresenter::OnAdjustmentValueChanged(GtkAdjustment*, gpointer data) {
  static_cast<LinuxListContainerPresenter*>(data)->ObserveNativeScroll();
}
void LinuxListContainerPresenter::OnAdjustmentChanged(GtkAdjustment*, gpointer data) {
  static_cast<LinuxListContainerPresenter*>(data)->QueueScrollRestore();
}
void LinuxListContainerPresenter::OnScrollSizeAllocated(GtkWidget* widget, GtkAllocation* allocation, gpointer data) {
  auto& self = *static_cast<LinuxListContainerPresenter*>(data);
  auto& width = widget == self.list_box_ ? self.list_width_ : self.viewport_width_;
  auto& height = widget == self.list_box_ ? self.list_height_ : self.viewport_height_;
  if (width == allocation->width && height == allocation->height) return;
  width = allocation->width; height = allocation->height;
  self.QueueScrollRestore();
}
gboolean LinuxListContainerPresenter::OnNativeScrollInput(GtkWidget*, GdkEvent* event, gpointer data) {
  if (event->type == GDK_SCROLL || (event->type == GDK_KEY_PRESS &&
      (event->key.keyval == GDK_KEY_Up || event->key.keyval == GDK_KEY_Down ||
       event->key.keyval == GDK_KEY_Page_Up || event->key.keyval == GDK_KEY_Page_Down ||
       event->key.keyval == GDK_KEY_Home || event->key.keyval == GDK_KEY_End)))
    static_cast<LinuxListContainerPresenter*>(data)->BeginNativeScroll();
  return FALSE;
}
gboolean LinuxListContainerPresenter::OnRangeChangeValue(GtkRange*, GtkScrollType, gdouble, gpointer data) {
  static_cast<LinuxListContainerPresenter*>(data)->BeginNativeScroll();
  return FALSE;
}
gboolean LinuxListContainerPresenter::OnRestoreScrollTick(GtkWidget*, GdkFrameClock*, gpointer data) {
  auto& self = *static_cast<LinuxListContainerPresenter*>(data);
  if (!self.pending_scroll_restore_ || self.unloading_) {
    self.scroll_tick_ = 0;
    return G_SOURCE_REMOVE;
  }
  if (self.restore_wait_frames_) { --self.restore_wait_frames_; return G_SOURCE_CONTINUE; }
  if (!gtk_widget_get_realized(self.scroll_viewport_) ||
      gtk_adjustment_get_page_size(self.scroll_adjustment_) <= 0) return G_SOURCE_CONTINUE;
  double target = gtk_adjustment_get_lower(self.scroll_adjustment_);
  auto const anchor = *self.restore_scroll_anchor_;
  for (auto const& row : self.native_rows_) {
    if (row.row_id != anchor.row_id) continue;
    GtkAllocation allocation{}; gtk_widget_get_allocation(row.row, &allocation);
    int x{}, y{};
    if (allocation.height <= 0 || !gtk_widget_translate_coordinates(row.row, self.list_box_, 0, 0, &x, &y))
      return G_SOURCE_CONTINUE;
    target = y + std::clamp(anchor.offset_dip, 0, allocation.height - 1);
    break;
  }
  // Missing referent/fitting viewport uses a view-only clamp. The authored
  // LOCAL preference survives until a genuine subsequent user scroll.
  target = std::clamp(target, gtk_adjustment_get_lower(self.scroll_adjustment_),
      std::max(gtk_adjustment_get_lower(self.scroll_adjustment_),
          gtk_adjustment_get_upper(self.scroll_adjustment_) - gtk_adjustment_get_page_size(self.scroll_adjustment_)));
  self.restoring_scroll_ = true;
  gtk_adjustment_set_value(self.scroll_adjustment_, target);
  self.last_native_scroll_ = self.CaptureNativeScroll();
  self.restoring_scroll_ = false;
  self.restored_scroll_ = true;
  self.pending_scroll_restore_ = false;
  self.scroll_tick_ = 0;
  return G_SOURCE_REMOVE;
}

}  // namespace apptraverse::ui::linux
