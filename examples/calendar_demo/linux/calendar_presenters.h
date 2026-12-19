#pragma once

#include <optional>
#include <string>
#include <vector>

#include "common/calendar_model.h"
#include "apptraverse/platform/linux/linux_ui_text_control_presenter.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"

namespace apptraverse::example::calendar {

class LinuxCalendarClockPresenter : public ui::linux::LinuxTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::LinuxCalendarClockPresenter",
                          LinuxCalendarClockPresenter, ui::linux::LinuxTextControlPresenter, 0)
 protected:
  LinuxCalendarClockPresenter() = default;
 public:
  explicit LinuxCalendarClockPresenter(ae::ObjProp p) : LinuxTextControlPresenter{p} {}
  AE_OBJECT_REFLECT()
  template <class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_); }
  void OnLoad() override;
};

class LinuxCalendarDropDownPresenter : public ui::UiListContainerPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::LinuxCalendarDropDownPresenter",
                          LinuxCalendarDropDownPresenter, ui::UiListContainerPresenter, 0)
 protected:
  LinuxCalendarDropDownPresenter() = default;
 public:
  explicit LinuxCalendarDropDownPresenter(ae::ObjProp p) : UiListContainerPresenter{p} {}
  AE_OBJECT_REFLECT()
  template <class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_); }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
  GtkWidget* NativeWidget() const { return combo_; }
 private:
  static void Changed(GtkComboBox*, gpointer);
  static void PopupChanged(GObject*, GParamSpec*, gpointer);
  GtkWidget* combo_{};
  bool applying_{};
  std::vector<std::string> labels_;
  std::optional<int> submitted_;
};

class LinuxCalendarMeetingListPresenter : public ui::UiListContainerPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::LinuxCalendarMeetingListPresenter",
                          LinuxCalendarMeetingListPresenter, ui::UiListContainerPresenter, 0)
 protected:
  LinuxCalendarMeetingListPresenter() = default;
 public:
  explicit LinuxCalendarMeetingListPresenter(ae::ObjProp p) : UiListContainerPresenter{p} {}
  CalendarApplication::ptr application;
  CalendarViewState::ptr view;
  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(view))
  template <class D> void Load(ae::Version<0>, D& d) { d(base_, application, view); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, application, view); }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
  GtkWidget* NativeWidget() const { return scroll_; }
 private:
  static void Scrolled(GtkAdjustment*, gpointer);
  static gboolean RestoreTop(gpointer);
  void ApplyTop();
  GtkWidget* scroll_{};
  GtkWidget* list_{};
  bool applying_{};
  guint restore_idle_{};
  std::vector<std::string> labels_;
  std::optional<int> published_top_;
  std::optional<int> submitted_top_;
};

void EnsureCalendarPresenterRegistration();

}  // namespace apptraverse::example::calendar
