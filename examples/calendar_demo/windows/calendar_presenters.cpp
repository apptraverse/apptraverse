#include "calendar_presenters.h"

#include <algorithm>
#include <commctrl.h>
#include <cstring>
#include <utility>

#include "apptraverse/model_object_proxy.h"
#include "apptraverse/platform/windows/win32_fatal.h"

namespace apptraverse::example::calendar {
namespace {
constexpr UINT_PTR kControlSubclass = 0x07CA;
APPTRAVERSE_REGISTER(WinCalendarClockPresenter);
APPTRAVERSE_REGISTER(WinCalendarMeetingListPresenter);
}  // namespace

void EnsureCalendarPresenterRegistration() {
  (void)g_apptraverse_registrar_WinCalendarClockPresenter;
  (void)g_apptraverse_registrar_WinCalendarMeetingListPresenter;
}

void WinCalendarClockPresenter::OnLoad() {
  WinTextControlPresenter::OnLoad();
  if (!SetWindowSubclass(hwnd(), Subclass, kControlSubclass, reinterpret_cast<DWORD_PTR>(this)))
    FatalWin32("SetWindowSubclass Calendar clock", GetLastError());
  SendMessageW(hwnd(), WM_SETFONT, SendMessageW(hwnd(), WM_GETFONT, 0, 0), TRUE);
}

void WinCalendarClockPresenter::OnUnload() {
  RemoveWindowSubclass(hwnd(), Subclass, kControlSubclass);
  WinTextControlPresenter::OnUnload();
  if (font_) DeleteObject(std::exchange(font_, nullptr));
  font_spec_ = {};
}

LRESULT CALLBACK WinCalendarClockPresenter::Subclass(HWND window, UINT message, WPARAM word,
                                                     LPARAM parameter, UINT_PTR, DWORD_PTR data) {
  auto& self = *reinterpret_cast<WinCalendarClockPresenter*>(data);
  if (message == WM_SETFONT && word && reinterpret_cast<HFONT>(word) != self.font_) {
    LOGFONTW spec{};
    if (GetObjectW(reinterpret_cast<HFONT>(word), sizeof(spec), &spec) != sizeof(spec))
      FatalWin32("GetObjectW Calendar clock font", GetLastError());
    spec.lfHeight *= 2;
    spec.lfWidth = 0;
    if (!self.font_ || std::memcmp(&spec, &self.font_spec_, sizeof(spec)) != 0) {
      auto const font = CreateFontIndirectW(&spec);
      if (!font) FatalWin32("CreateFontIndirectW Calendar clock", GetLastError());
      auto const old = std::exchange(self.font_, font);
      self.font_spec_ = spec;
      auto const result = DefSubclassProc(window, message, reinterpret_cast<WPARAM>(font), parameter);
      if (old) DeleteObject(old);
      return result;
    }
    word = reinterpret_cast<WPARAM>(self.font_);
  }
  if (message == WM_NCDESTROY) RemoveWindowSubclass(window, Subclass, kControlSubclass);
  return DefSubclassProc(window, message, word, parameter);
}

void WinCalendarMeetingListPresenter::OnLoad() {
  applying_ = true;
  WinListContainerPresenter::OnLoad();
  if (!SetWindowSubclass(hwnd(), Subclass, kControlSubclass, reinterpret_cast<DWORD_PTR>(this)))
    FatalWin32("SetWindowSubclass Calendar meeting list", GetLastError());
  ApplyPublishedTop();
  applying_ = false;
}

void WinCalendarMeetingListPresenter::OnModelChanged() {
  applying_ = true;
  WinListContainerPresenter::OnModelChanged();
  ApplyPublishedTop();
  applying_ = false;
}

void WinCalendarMeetingListPresenter::ApplyPublishedTop() {
  auto const top = view->top_row;
  auto const count = SendMessageW(hwnd(), LB_GETCOUNT, 0, 0);
  if (count == LB_ERR) FatalWin32("LB_GETCOUNT Calendar meeting list", ERROR_INVALID_DATA);
  if ((rows_replaced_ || published_top_ != top) && count > 0) {
    auto const bounded_top = std::clamp<LRESULT>(top, 0, count - 1);
    if (SendMessageW(hwnd(), LB_SETTOPINDEX, static_cast<WPARAM>(bounded_top), 0) == LB_ERR)
      FatalWin32("LB_SETTOPINDEX Calendar meeting list", ERROR_INVALID_DATA);
    rows_replaced_ = false;
  }
  published_top_ = top;
  submitted_top_.reset();
}

void WinCalendarMeetingListPresenter::OnUnload() {
  RemoveWindowSubclass(hwnd(), Subclass, kControlSubclass);
  WinListContainerPresenter::OnUnload();
  rows_replaced_ = true;
  published_top_.reset();
  submitted_top_.reset();
}

LRESULT CALLBACK WinCalendarMeetingListPresenter::Subclass(HWND window, UINT message, WPARAM word,
                                                           LPARAM parameter, UINT_PTR, DWORD_PTR data) {
  auto& self = *reinterpret_cast<WinCalendarMeetingListPresenter*>(data);
  if (message == WM_NCDESTROY) RemoveWindowSubclass(window, Subclass, kControlSubclass);
  if (message == LB_RESETCONTENT) self.rows_replaced_ = true;
  auto const result = DefSubclassProc(window, message, word, parameter);
  if (!self.applying_ && !self.rows_replaced_ &&
      (message == WM_MOUSEWHEEL || message == WM_VSCROLL || message == WM_KEYDOWN || message == LB_SETTOPINDEX)) {
    int const top = static_cast<int>(SendMessageW(window, LB_GETTOPINDEX, 0, 0));
    if (top >= 0 && self.submitted_top_ != top) {
      self.submitted_top_ = top;
      self.model_proxy->Invoke(self.application.id(), &CalendarApplication::SetListTop, top);
    }
  }
  return result;
}

}  // namespace apptraverse::example::calendar
