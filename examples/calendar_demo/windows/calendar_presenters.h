#pragma once

#include <optional>

#include "common/calendar_model.h"
#include "apptraverse/platform/windows/win_ui_text_control_presenter.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"

namespace apptraverse::example::calendar {

class WinCalendarClockPresenter : public ui::windows::WinTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::WinCalendarClockPresenter",
                           WinCalendarClockPresenter, ui::windows::WinTextControlPresenter, 0)
 protected:
  WinCalendarClockPresenter() = default;
 public:
  explicit WinCalendarClockPresenter(ae::ObjProp property) : WinTextControlPresenter{property} {}
  AE_OBJECT_REFLECT()
  template <class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_); }
  void OnLoad() override;
  void OnUnload() override;

 private:
  static LRESULT CALLBACK Subclass(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
  HFONT font_{};
  LOGFONTW font_spec_{};
};

class WinCalendarMeetingListPresenter : public ui::windows::WinListContainerPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::WinCalendarMeetingListPresenter",
                           WinCalendarMeetingListPresenter, ui::windows::WinListContainerPresenter, 0)
 protected:
  WinCalendarMeetingListPresenter() = default;
 public:
  explicit WinCalendarMeetingListPresenter(ae::ObjProp property) : WinListContainerPresenter{property} {}
  CalendarApplication::ptr application;
  CalendarViewState::ptr view;
  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(view))
  template <class D> void Load(ae::Version<0>, D& d) { d(base_, application, view); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, application, view); }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;

 private:
  static LRESULT CALLBACK Subclass(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
  void ApplyPublishedTop();
  bool applying_{};
  bool rows_replaced_{true};
  std::optional<int> published_top_;
  std::optional<int> submitted_top_;
};

void EnsureCalendarPresenterRegistration();

}  // namespace apptraverse::example::calendar
