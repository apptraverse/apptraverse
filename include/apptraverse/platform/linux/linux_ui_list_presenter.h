#ifndef APPTRAVERSE_PLATFORM_LINUX_LINUX_UI_LIST_PRESENTER_H_
#define APPTRAVERSE_PLATFORM_LINUX_LINUX_UI_LIST_PRESENTER_H_

#include <string>
#include <vector>

#include <gtk/gtk.h>

#include "apptraverse/ui/ui_native_presenter_schema.h"
#include "apptraverse/ui/ui_presenters.h"

namespace apptraverse::ui::linux {

class LinuxListContainerPresenter : public UiListContainerPresenter {
  APPTRAVERSE_NAMED_OBJECT(
      ::apptraverse::ui::native_schema::kList,
      LinuxListContainerPresenter, UiListContainerPresenter, 0)

 protected:
  LinuxListContainerPresenter() = default;

 public:
  explicit LinuxListContainerPresenter(ae::ObjProp prop)
      : UiListContainerPresenter{prop} {}

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_);
  }

  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;

  GtkWidget* ListWidget() const { return list_box_; }

 private:
  struct NativeRow {
    ae::ObjId row_id{};
    GtkWidget* row{nullptr};
    GtkWidget* label{nullptr};
    std::string text;
  };

  static NativeRow CreateNativeRow(ae::ObjId row_id, std::string const& label);
  void SyncFromMirror();
  void HandleRowSelected(GtkListBoxRow* row);
  static void OnRowSelected(GtkListBox* box, GtkListBoxRow* row, gpointer user_data);
  static void OnRowActivated(GtkListBox* box, GtkListBoxRow* row,
                             gpointer user_data);

  GtkWidget* LayoutWidget() const { return scroll_viewport_ ? scroll_viewport_ : list_box_; }
  std::optional<UiListScrollAnchor> CaptureNativeScroll() const;
  void QueueScrollRestore();
  void BeginNativeScroll();
  void ObserveNativeScroll();
  static void OnAdjustmentValueChanged(GtkAdjustment*, gpointer);
  static void OnAdjustmentChanged(GtkAdjustment*, gpointer);
  static void OnScrollSizeAllocated(GtkWidget*, GtkAllocation*, gpointer);
  static gboolean OnNativeScrollInput(GtkWidget*, GdkEvent*, gpointer);
  static gboolean OnRangeChangeValue(GtkRange*, GtkScrollType, gdouble, gpointer);
  static gboolean OnRestoreScrollTick(GtkWidget*, GdkFrameClock*, gpointer);

  GtkWidget* scroll_viewport_{nullptr};
  GtkAdjustment* scroll_adjustment_{nullptr}; // borrowed from the owned scroller
  guint scroll_tick_{0};
  unsigned restore_wait_frames_{0};
  int list_width_{0}, list_height_{0}, viewport_width_{0}, viewport_height_{0};
  bool restoring_scroll_{false};
  bool restored_scroll_{false};
  bool pending_scroll_restore_{false};
  bool unloading_{false};
  std::optional<UiListScrollAnchor> restore_scroll_anchor_;
  std::optional<UiListScrollAnchor> last_model_scroll_;
  std::optional<UiListScrollAnchor> last_native_scroll_;
  std::optional<UiListScrollAnchor> pending_native_scroll_;

  GtkWidget* list_box_{nullptr};
  std::vector<NativeRow> native_rows_;
  gulong row_selected_handler_{0};
  gulong row_activated_handler_{0};
  bool applying_mirror_sync_{false};
};

}  // namespace apptraverse::ui::linux

#endif  // APPTRAVERSE_PLATFORM_LINUX_LINUX_UI_LIST_PRESENTER_H_
