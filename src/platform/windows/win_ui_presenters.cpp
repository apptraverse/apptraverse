#include "apptraverse/platform/windows/win_ui_presenters.h"

#include <algorithm>
#include <cmath>
#include <commctrl.h>
#include <dwmapi.h>
#include <limits>
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/platform/windows/win_ui_environment.h"

#include "apptraverse/platform/windows/win_presentation_host.h"
#include "apptraverse/platform/windows/win_ui_frame.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_localization_string.h"

namespace apptraverse::ui::windows {
namespace {

constexpr UINT kValidateLayoutChildren = WM_APP + 0x311;
constexpr wchar_t kDesktopWindowClass[] = L"AppTraverseUiDesktopWindow";
constexpr std::uint16_t kBnClicked = 0;
constexpr std::uint16_t kLbnSelchange = 1;
constexpr std::uint16_t kLbnDblclk = 2;

// Optional DWM APIs preserve the Win7 import surface and let older systems
// keep their ordinary opaque palette.
struct WinBackdropApi {
  using SetAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
  using ExtendFrame = HRESULT(WINAPI*)(HWND, MARGINS const*);
  HMODULE module{LoadWinSystemModule(L"dwmapi.dll")};
  SetAttribute set{module ? reinterpret_cast<SetAttribute>(GetProcAddress(module, "DwmSetWindowAttribute")) : nullptr};
  ExtendFrame extend{module ? reinterpret_cast<ExtendFrame>(GetProcAddress(module, "DwmExtendFrameIntoClientArea")) : nullptr};
  ~WinBackdropApi() { if (module) FreeLibrary(module); }
};

SIZE NonclientSize(HWND window) {
  using AdjustForDpi = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
  static auto const adjust = reinterpret_cast<AdjustForDpi>(GetProcAddress(
      GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi"));
  DWORD const style = static_cast<DWORD>(GetWindowLongPtrW(window, GWL_STYLE)) &
                      ~(WS_HSCROLL | WS_VSCROLL);
  DWORD const ex_style = static_cast<DWORD>(GetWindowLongPtrW(window, GWL_EXSTYLE));
  BOOL const has_menu = GetMenu(window) != nullptr;
  RECT bounds{};
  if (!(adjust ? adjust(&bounds, style, has_menu, ex_style, GetWinWindowDpi(window))
               : AdjustWindowRectEx(&bounds, style, has_menu, ex_style)))
    FatalWin32("AdjustWindowRectEx content fitting", GetLastError());
  return {bounds.right - bounds.left, bounds.bottom - bounds.top};
}

void SetUserData(HWND hwnd, void* value) {
  SetLastError(ERROR_SUCCESS);
  auto const previous =
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(value));
  if (previous == 0 && GetLastError() != ERROR_SUCCESS) {
    FatalWin32("SetWindowLongPtrW Ui presenter", GetLastError());
  }
}

Presenter* PresenterFromChildHwnd(HWND child) {
  if (child == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<Presenter*>(GetWindowLongPtrW(child, GWLP_USERDATA));
}

void ApplyScrollInfoIfChanged(HWND hwnd, int bar, SCROLLINFO requested) {
  // SetScrollInfo normalizes these values. Compare that effective request,
  // otherwise a finite layout maximum below the viewport redraws forever.
  requested.nPage = std::min(requested.nPage,
      static_cast<UINT>(requested.nMax - requested.nMin + 1));
  int const last_position = requested.nMax -
      std::max(static_cast<int>(requested.nPage) - 1, 0);
  requested.nPos = std::clamp(requested.nPos, requested.nMin, last_position);
  SCROLLINFO current{sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS};
  GetScrollInfo(hwnd, bar, &current);
  if (requested.nMin != current.nMin || requested.nMax != current.nMax ||
      requested.nPage != current.nPage || requested.nPos != current.nPos)
    SetScrollInfo(hwnd, bar, &requested, TRUE);
}

WinDesktopWindowPresenter* DesktopFromHwnd(HWND hwnd) {
  return reinterpret_cast<WinDesktopWindowPresenter*>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
}
void ApplyListLayoutFromMirror(HWND hwnd, std::int32_t layout_x,
                               std::int32_t layout_y,
                               std::int32_t layout_width,
                               std::int32_t layout_height) {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
  ReadChildClientFrame(hwnd, x, y, width, height);
  if (x == layout_x && y == layout_y && width == layout_width &&
      height == layout_height) {
    return;
  }
  if (SetWindowPos(hwnd, nullptr, layout_x, layout_y, layout_width,
                   layout_height, SWP_NOZORDER | SWP_NOACTIVATE) == 0) {
    DWORD const err = GetLastError();
    FatalWin32("SetWindowPos Ui list", err);
  }
}

}  // namespace

LRESULT CALLBACK WinDesktopWindowPresenter::WndProc(HWND hwnd, UINT msg,
                                                  WPARAM wparam,
                                                  LPARAM lparam) {
  if (msg == WM_NCCREATE) {
    return DefWindowProcW(hwnd, msg, wparam, lparam);
  }
  auto* presenter = DesktopFromHwnd(hwnd);
  if (presenter == nullptr) {
    return DefWindowProcW(hwnd, msg, wparam, lparam);
  }
  // Query only grants consent: Windows can subsequently cancel the session.
  if (msg == WM_QUERYENDSESSION) return TRUE;
  if (msg == WM_ENDSESSION) {
    if (wparam) {
      auto* host = static_cast<WinPresentationHost*>(presenter->presentation_host);
      if (host && host->on_end_session) host->on_end_session(host->opaque);
    }
    return 0;
  }
  if (msg == kValidateLayoutChildren) {
    presenter->layout_pending_ = false;
    if (!presenter->NativeMeasurementsReady()) FatalWin32("Missing required native layout control", ERROR_INVALID_DATA);
    presenter->ApplyPendingLayout();
    return 0;
  }
  if (msg == WM_CONTEXTMENU && presenter->ShowPresentationContextMenu(
      static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam)))) return 0;
  if (msg == WM_SIZE) {
    if ((wparam == SIZE_MAXIMIZED || wparam == SIZE_RESTORED) &&
        presenter->native_maximized_.has_value() && !presenter->fullscreen_ &&
        !presenter->changing_fullscreen_ &&
        !presenter->applying_local_placement_ &&
        !presenter->applying_native_frame_ && !presenter->applying_settings_) {
      bool const maximized = wparam == SIZE_MAXIMIZED;
      if (presenter->native_maximized_ != maximized) {
        presenter->native_maximized_ = maximized;
        presenter->ObserveMaximized(maximized);
      }
    }
    presenter->RefreshLayout();
    if (wparam == SIZE_RESTORED && !presenter->applying_native_frame_ &&
        !presenter->applying_settings_) presenter->ApplyLocalPlacement();
  }
  if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
    MSG key{hwnd, msg, wparam, lparam};
    if (presenter->HandlePresentationShortcut(key)) return 0;
  }
  if (msg == kWinPresentationSettingsChanged) {
    // A queued notification may outlive a closed HWND. Its environment token
    // prevents a recycled window handle from consuming that stale callback.
    if (presenter->environment_ && presenter->environment_->AcceptsNotification(wparam))
      presenter->RefreshPresentationSettings();
    return 0;
  }
  if (msg == WM_SETTINGCHANGE || msg == WM_THEMECHANGED || msg == WM_SYSCOLORCHANGE ||
      (msg == WM_DWMCOMPOSITIONCHANGED && presenter->backdrop_ != WinWindowBackdrop::kSolid) ||
      msg == WM_DISPLAYCHANGE || msg == WM_DEVICECHANGE || msg == WM_POWERBROADCAST) {
    presenter->RefreshPresentationSettings();
    return DefWindowProcW(hwnd, msg, wparam, lparam);
  }
  if (msg == 0x02E0) {  // WM_DPICHANGED, optional on Windows newer than Win7.
    auto const* rect = reinterpret_cast<RECT const*>(lparam);
    if (presenter->fullscreen_) presenter->RefreshFullscreenBounds();
    else if (rect != nullptr && !presenter->applying_local_placement_ &&
        !SetWindowPos(hwnd, nullptr, rect->left, rect->top,
            rect->right - rect->left, rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE))
      FatalWin32("SetWindowPos WM_DPICHANGED", GetLastError());
    presenter->RefreshPresentationSettings();
    return 0;
  }
  if (msg == WM_VSCROLL || msg == WM_HSCROLL) {
    presenter->ScrollContent(msg == WM_VSCROLL ? SB_VERT : SB_HORZ, wparam);
    return 0;
  }
  if (msg == WM_MOUSEWHEEL) {
    presenter->wheel_delta_ += GET_WHEEL_DELTA_WPARAM(wparam);
    int const steps = presenter->wheel_delta_ / WHEEL_DELTA;
    presenter->wheel_delta_ %= WHEEL_DELTA;
    UINT lines = 3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    UINT const amount = lines == WHEEL_PAGESCROLL ? 1 : lines;
    UINT const command = lines == WHEEL_PAGESCROLL
        ? (steps > 0 ? SB_PAGEUP : SB_PAGEDOWN)
        : (steps > 0 ? SB_LINEUP : SB_LINEDOWN);
    for (int step = 0; step < std::abs(steps); ++step)
      for (UINT line = 0; line < amount; ++line)
        presenter->ScrollContent(SB_VERT, MAKEWPARAM(command, 0));
    return 0;
  }
  if (msg == WM_ERASEBKGND && presenter->environment_) {
    RECT rect{}; GetClientRect(hwnd, &rect);
    auto brush = presenter->HasPresentationBackdrop()
        ? static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))
        : presenter->environment_->background_brush();
    FillRect(reinterpret_cast<HDC>(wparam), &rect, brush);
    return 1;
  }
  if ((msg == WM_CTLCOLORLISTBOX || msg == WM_CTLCOLORSTATIC || msg == WM_CTLCOLOREDIT) && presenter->environment_) {
    HDC const dc = reinterpret_cast<HDC>(wparam);
    SetTextColor(dc, presenter->environment_->foreground());
    SetBkColor(dc, presenter->environment_->background());
    return reinterpret_cast<LRESULT>(presenter->environment_->background_brush());
  }
  if (msg == WM_DRAWITEM && presenter->PaintOwnerButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lparam))) return TRUE;
  if (msg == WM_COMMAND && (HIWORD(wparam) == BN_SETFOCUS || HIWORD(wparam) == LBN_SETFOCUS)) presenter->EnsureFocusedControlVisible();
  if (msg == WM_ACTIVATE && LOWORD(wparam) != WA_INACTIVE) {
    presenter->NotifyActivatedFromUi();
  }
  if (msg == WM_COMMAND) {
    HWND const child = reinterpret_cast<HWND>(lparam);
    if (child == presenter->fullscreen_action_ && child != nullptr &&
        LOWORD(wparam) == kFullscreenActionId && HIWORD(wparam) == BN_CLICKED) {
      presenter->ToggleFullscreenFromUi();
      return 0;
    }
    if (child == nullptr && presenter->OnCommand(
        static_cast<std::uint32_t>(LOWORD(wparam)),
        static_cast<std::uint16_t>(HIWORD(wparam)))) return 0;
    if (presenter->RouteChildCommand(static_cast<std::uint32_t>(LOWORD(wparam)),
                                     static_cast<std::uint16_t>(HIWORD(wparam)),
                                     child)) {
      return 0;
    }
  }
  if (msg == WM_ENTERSIZEMOVE) {
    presenter->interactive_move_active_ = true;
    if (presenter->environment_)
      presenter->interactive_start_window_ = presenter->environment_->WindowSnapshot(presenter->window.id());
  }
  if (msg == WM_EXITSIZEMOVE) {
    bool user_changed_frame = false;
    if (presenter->interactive_start_window_ && presenter->environment_) {
      auto const current = presenter->environment_->WindowSnapshot(presenter->window.id());
      auto const& start = *presenter->interactive_start_window_;
      user_changed_frame = current.monitor_key != start.monitor_key || current.frame_dip != start.frame_dip;
    }
    presenter->interactive_move_active_ = false;
    presenter->interactive_start_window_.reset();
    if (presenter->pending_requested_frame_) {
      auto const requested = *presenter->pending_requested_frame_;
      presenter->pending_requested_frame_.reset();
      presenter->ApplyRequestedNativeFrame(requested);
    } else if (!presenter->applying_native_frame_) {
      // End of a modal loop is not itself a move. A title-bar press or an Esc
      // cancellation on a fallback display must retain the absent preference.
      presenter->HandleNativeFrameChanged(user_changed_frame);
    }
    // A no-motion/cancel exit may produce no new observation/publication. Apply
    // any topology revision deferred by the modal loop now; a real user move
    // or explicit RequestFrame is protected by pending_user_placement_.
    presenter->ApplyLocalPlacement();
    if (presenter->FitsPresentationContent()) presenter->RefreshLayout();
  }
  if (msg == WM_WINDOWPOSCHANGED && !presenter->applying_native_frame_ &&
      !presenter->applying_layout_ && !presenter->applying_settings_) {
    auto const* position = reinterpret_cast<WINDOWPOS const*>(lparam);
    // Windows emits FRAMECHANGED with both NOMOVE and NOSIZE when themes or
    // native scrollbars update. Recalculate its client layout via WM_SIZE, but
    // do not turn a nonclient appearance change into a model window-frame Event.
    bool const geometry_changed = position == nullptr ||
        (position->flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE);
    if (geometry_changed) {
      if (presenter->FitsPresentationContent() && !IsZoomed(hwnd) && !IsIconic(hwnd)) {
        if (position && !(position->flags & SWP_NOMOVE))
          presenter->content_fit_anchor_ = POINT{position->x, position->y};
        presenter->RefreshLayout();
      }
      if (!presenter->applying_local_placement_)
        presenter->ReportEnvironmentFromNative();
      if (presenter->interactive_move_active_) {
        presenter->TrackInteractiveNativeFrame();
      } else {
        presenter->HandleNativeFrameChanged(false);
      }
    }
  }
  if (msg == WM_CLOSE) {
    if (!presenter->applying_native_frame_) {
      presenter->HandleNativeFrameChanged();
    }
    presenter->RecordMaximizedMonitorOnClose();
    auto* host =
        static_cast<WinPresentationHost*>(presenter->presentation_host);
    host->on_desktop_window_user_close(host->opaque,
                                       presenter->window.operator->());
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

std::wstring WinDesktopWindowPresenter::ResolveTitleText() const {
  return Utf8ToWide(ResolvePresentedWindowTitle(locale->language_index()));
}

bool WinDesktopWindowPresenter::HandlePresentationShortcut(MSG const& message) {
  if (!HasFullscreenAction() ||
      (message.message != WM_KEYDOWN && message.message != WM_SYSKEYDOWN)) return false;
  // Unmodified F11 and fullscreen Escape belong to this native window. Leave
  // system/menu accelerators and editor keys with their ordinary recipients.
  if (GetKeyState(VK_MENU) < 0 || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0)
    return false;
  bool const repeated = (message.lParam & (static_cast<LPARAM>(1) << 30)) != 0;
  if (message.wParam == VK_F11) {
    if (!repeated) ToggleFullscreenFromUi();
    return true;
  }
  if (message.wParam == VK_ESCAPE && fullscreen_) {
    if (!repeated) ExitFullscreenFromUi();
    return true;
  }
  return false;
}

void WinDesktopWindowPresenter::SyncFullscreenAction() {
  if (fullscreen_action_) SetNativeWindowTextIfChanged(fullscreen_action_, ResolveFullscreenActionText());
}

void WinDesktopWindowPresenter::RefreshFullscreenBounds(bool frame_changed) {
  if (!hwnd_ || !fullscreen_ || changing_fullscreen_) return;
  HMONITOR monitor = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
  auto const* local = LocalDeviceState();
  if (auto const* placement = local->PlacementFor(window.id())) {
    auto const found = std::find_if(local->environment.monitors.begin(), local->environment.monitors.end(),
        [&](auto const& item) { return item.key == placement->resolved_monitor; });
    if (found != local->environment.monitors.end()) {
      auto const& work = found->work_area;
      RECT const target{work.x, work.y, work.x + work.width, work.y + work.height};
      monitor = MonitorFromRect(&target, MONITOR_DEFAULTTONEAREST);
    }
  }
  MONITORINFO info{sizeof(info)};
  if (!GetMonitorInfoW(monitor, &info)) FatalWin32("GetMonitorInfoW fullscreen", GetLastError());
  RECT current{};
  if (!GetWindowRect(hwnd_, &current)) FatalWin32("GetWindowRect fullscreen", GetLastError());
  auto const& bounds = info.rcMonitor;
  // SetWindowLongPtr does not recalculate the nonclient area. Fullscreen entry
  // must apply the changed styles even when its outer bounds already match.
  if (EqualRect(&current, &bounds) && !frame_changed) return;
  bool const prior = applying_native_frame_;
  applying_native_frame_ = true;
  if (!SetWindowPos(hwnd_, nullptr, bounds.left, bounds.top,
      bounds.right - bounds.left, bounds.bottom - bounds.top,
      SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED))
    FatalWin32("SetWindowPos fullscreen", GetLastError());
  applying_native_frame_ = prior;
  ReportEnvironmentFromNative();
}

void WinDesktopWindowPresenter::SetPresentationFullscreen(bool fullscreen) {
  if (!hwnd_ || fullscreen == fullscreen_) return;
  changing_fullscreen_ = true;
  bool const prior = applying_native_frame_;
  applying_native_frame_ = true;
  auto set_style = [&](int index, LONG_PTR style) {
    SetLastError(ERROR_SUCCESS);
    if (SetWindowLongPtrW(hwnd_, index, style) == 0 && GetLastError() != ERROR_SUCCESS)
      FatalWin32("SetWindowLongPtrW fullscreen style", GetLastError());
  };
  if (fullscreen) {
    windowed_placement_.length = sizeof(windowed_placement_);
    if (!GetWindowPlacement(hwnd_, &windowed_placement_))
      FatalWin32("GetWindowPlacement fullscreen", GetLastError());
    windowed_style_ = GetWindowLongPtrW(hwnd_, GWL_STYLE);
    windowed_ex_style_ = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    if (IsZoomed(hwnd_) || IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
    set_style(GWL_STYLE, (windowed_style_ & ~(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE | WS_MINIMIZE)) | WS_POPUP);
    set_style(GWL_EXSTYLE, windowed_ex_style_ & ~(WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE));
    fullscreen_ = true;
    changing_fullscreen_ = false;
    RefreshFullscreenBounds(true);
  } else {
    fullscreen_ = false;
    set_style(GWL_STYLE, windowed_style_ & ~(WS_MAXIMIZE | WS_MINIMIZE));
    set_style(GWL_EXSTYLE, windowed_ex_style_);
    WINDOWPLACEMENT restore = windowed_placement_;
    bool const maximized = restore.showCmd == SW_SHOWMAXIMIZED;
    restore.showCmd = SW_SHOWNORMAL;
    if (!SetWindowPlacement(hwnd_, &restore)) FatalWin32("SetWindowPlacement fullscreen restore", GetLastError());
    if (!SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED))
      FatalWin32("SetWindowPos fullscreen restore", GetLastError());
    // A topology change can publish a new normal placement while fullscreen.
    // Apply that before restoring maximization, leaving the saved frame intact
    // when its published placement has not changed.
    ApplyLocalPlacement();
    if (pending_requested_frame_) {
      auto const requested = *pending_requested_frame_;
      pending_requested_frame_.reset();
      ApplyRequestedNativeFrame(requested);
    }
    if (maximized) ShowWindow(hwnd_, SW_MAXIMIZE);
    else if (windowed_placement_.showCmd == SW_SHOWMINIMIZED) ShowWindow(hwnd_, SW_MINIMIZE);
    changing_fullscreen_ = false;
  }
  applying_native_frame_ = prior;
  SyncFullscreenAction();
  RefreshPresentationSettings();
}

void WinDesktopWindowPresenter::OnLoad() {
  EnsureWinProcessDpiAwareness();
  auto const desktop = desktop_window();
  HINSTANCE const instance = GetModuleHandleW(nullptr);
  WNDCLASSW wc{};
  wc.lpfnWndProc = &WinDesktopWindowPresenter::WndProc;
  wc.hInstance = instance;
  wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = kDesktopWindowClass;
  static ATOM const window_class = RegisterClassW(&wc);
  if (window_class == 0) {
    FatalWin32("RegisterClassW Ui desktop window", GetLastError());
  }

  int outer_w = 0;
  int outer_h = 0;
  HMENU const menu = CreatePresentationMenu();
  ClientSizeToOuter(desktop->restore_client_width(),
                    desktop->restore_client_height(), outer_w, outer_h, menu != nullptr);
  auto const title = ResolveTitleText();
  hwnd_ = CreateWindowExW(0, kDesktopWindowClass, title.c_str(),
                          WindowStyleForClientFrame() | WS_CLIPCHILDREN,
                          desktop->HasExplicitPosition() ? desktop->x() : CW_USEDEFAULT,
                          desktop->HasExplicitPosition() ? desktop->y() : CW_USEDEFAULT, outer_w, outer_h, nullptr, menu,
                          instance, nullptr);
  if (hwnd_ == nullptr) {
    FatalWin32("CreateWindowExW Ui desktop window", GetLastError());
  }
  SetUserData(hwnd_, this);
  if (HasFullscreenAction()) {
    fullscreen_action_ = CreateWindowExW(0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | BS_MULTILINE | BS_NOTIFY,
        0, 0, 1, 1, hwnd_, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFullscreenActionId)),
        instance, nullptr);
    if (!fullscreen_action_) FatalWin32("CreateWindowExW fullscreen action", GetLastError());
    native_children_.push_back({fullscreen_action_, kFullscreenActionId});
    SyncFullscreenAction();
  }
  ApplyLocalPlacement();
  if (!LocalDeviceState()->PlacementFor(window.id())) KeepInCurrentWorkArea();
  RefreshPresentationSettings();
  auto const saved = SavedMaximization();
  ShowWindow(hwnd_, saved.value_or(false) ? SW_SHOWMAXIMIZED : SW_SHOW);
  if (saved) {
    // STARTF_USESHOWWINDOW may override the first ShowWindow call.
    if (*saved && IsWindowVisible(hwnd_) && !IsIconic(hwnd_) &&
        !IsZoomed(hwnd_))
      ShowWindow(hwnd_, SW_MAXIMIZE);
    native_maximized_ = IsIconic(hwnd_) ? *saved : IsZoomed(hwnd_) != FALSE;
  }
  UpdateWindow(hwnd_);
  ReportEnvironmentFromNative();
}

WinDesktopWindowPresenter::ClientFrame
WinDesktopWindowPresenter::ReadMirrorClientFrame() const {
  ClientFrame frame{};
  auto const desktop = desktop_window();
  frame.x = desktop->x();
  frame.y = desktop->y();
  frame.client_width = desktop->restore_client_width();
  frame.client_height = desktop->restore_client_height();
  return frame;
}

bool WinDesktopWindowPresenter::FramesEqual(ClientFrame a, ClientFrame b) {
  return a.x == b.x && a.y == b.y && a.client_width == b.client_width &&
         a.client_height == b.client_height;
}

void WinDesktopWindowPresenter::TrackInteractiveNativeFrame() {
  HandleNativeFrameChanged(false);
}

WinDesktopWindowPresenter::ClientFrame
WinDesktopWindowPresenter::ReadNativeClientFrame() const {
  ClientFrame frame{};
  ReadModelFrameFromHwnd(hwnd_, frame.x, frame.y, frame.client_width,
                         frame.client_height);
  return frame;
}

void WinDesktopWindowPresenter::ApplyRequestedFrameFromMirror() {
  if (hwnd_ == nullptr) return;
  ClientFrame const mirror = ReadMirrorClientFrame();
  if (interactive_move_active_ || fullscreen_) {
    // Publication intent is consumed once. Retain its target across the native
    // modal drag, including later unrelated mirror publications.
    pending_requested_frame_ = mirror;
    return;
  }
  ApplyRequestedNativeFrame(mirror);
}

void WinDesktopWindowPresenter::ApplyRequestedNativeFrame(ClientFrame mirror) {
  pending_user_placement_.reset();
  ClientFrame const native = ReadNativeClientFrame();
  if (FramesEqual(mirror, native)) {
    // An explicit model request also adopts an already matching native frame.
    ReportEnvironmentFromNative(UiEnvironmentReason::kUserWindowChange);
    return;
  }
  applying_native_frame_ = true;
  int outer_w = 0;
  int outer_h = 0;
  ClientSizeToOuter(mirror.client_width, mirror.client_height, outer_w,
                    outer_h, GetMenu(hwnd_) != nullptr);
  if (!SetWindowPos(hwnd_, nullptr, mirror.x, mirror.y, outer_w, outer_h,
                    SWP_NOZORDER | SWP_NOACTIVATE)) {
    FatalWin32("SetWindowPos Ui desktop window", GetLastError());
  }
  applying_native_frame_ = false;
  ReportEnvironmentFromNative(UiEnvironmentReason::kUserWindowChange);
}

void WinDesktopWindowPresenter::HandleNativeFrameChanged(
    bool updates_restore_geometry) {
  if (applying_native_frame_ || applying_layout_ || applying_settings_ || changing_fullscreen_) {
    return;
  }
  if (hwnd_ == nullptr) return;
  ReportEnvironmentFromNative(updates_restore_geometry
      ? UiEnvironmentReason::kUserWindowChange : UiEnvironmentReason::kSystemNotification);
}

bool WinDesktopWindowPresenter::RouteChildCommand(std::uint32_t command_id,
                                                  std::uint16_t notification_code,
                                                  HWND child) {
  if (child == nullptr ||
      static_cast<std::uint32_t>(GetDlgCtrlID(child)) != command_id) {
    return false;
  }
  auto* child_presenter = PresenterFromChildHwnd(child);
  if (child_presenter == nullptr) {
    return false;
  }
  return child_presenter->OnCommand(command_id, notification_code);
}

void WinDesktopWindowPresenter::OnModelChanged() {
  ApplyLocalPlacement();
  auto const* local = LocalDeviceState();
  if (local->appearance != applied_appearance_) RefreshPresentationSettings();
  SyncFullscreenAction();
  RefreshLayout();
  SetNativeWindowTextIfChanged(hwnd_, ResolveTitleText());
}

void WinDesktopWindowPresenter::OnUnload() {
  layout_pending_ = false;
  native_maximized_.reset();
  SetLastError(0);
  LONG_PTR const previous = SetWindowLongPtrW(
      hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(nullptr));
  if (previous == 0 && GetLastError() != 0) {
    FatalWin32("SetWindowLongPtrW GWLP_USERDATA", GetLastError());
  }
  if (DestroyWindow(hwnd_) == 0) {
    FatalWin32("DestroyWindow Ui desktop window", GetLastError());
  }
  hwnd_ = nullptr;
  native_children_.clear();
  environment_.reset();
  last_reported_environment_.reset();
  last_reported_window_.reset();
  pending_user_placement_.reset();
  interactive_start_window_.reset();
  applied_placement_revision_ = 0;
  interactive_move_active_ = false;
  pending_requested_frame_.reset();
  fullscreen_ = false;
  changing_fullscreen_ = false;
  fullscreen_action_ = nullptr;
  content_fit_anchor_.reset();
  backdrop_active_ = false;
}

WinDesktopWindowPresenter* WinDesktopWindowPresenter::FromNativeWindow(HWND window) {
  wchar_t class_name[64]{};
  if (!GetClassNameW(window, class_name, 64) || wcscmp(class_name, kDesktopWindowClass) != 0) return nullptr;
  return DesktopFromHwnd(window);
}

double WinDesktopWindowPresenter::LayoutScale() const {
  return environment_ ? environment_->scale() : 1.0;
}
double WinDesktopWindowPresenter::TextScale() const {
  return environment_ ? environment_->text_scale() : 1.0;
}
bool WinDesktopWindowPresenter::HighContrast() const {
  return environment_ && environment_->high_contrast();
}
bool WinDesktopWindowPresenter::DarkTheme() const {
  return environment_ && environment_->dark();
}

COLORREF WinDesktopWindowPresenter::BackgroundColor() const {
  return environment_ ? environment_->background() : GetSysColor(COLOR_WINDOW);
}

COLORREF WinDesktopWindowPresenter::PresentationForeground() const {
  return environment_ ? environment_->foreground() : GetSysColor(COLOR_WINDOWTEXT);
}

void WinDesktopWindowPresenter::SetPresentationContentFit(double max_client_width_dip) {
  if (max_fit_client_width_dip_ == max_client_width_dip) return;
  max_fit_client_width_dip_ = max_client_width_dip;
  content_fit_anchor_.reset();
  for (auto const& child : native_children_) InvalidateRect(child.hwnd, nullptr, TRUE);
  RefreshLayout();
}

void WinDesktopWindowPresenter::SetPresentationBackdrop(WinWindowBackdrop backdrop) {
  if (backdrop_ == backdrop) return;
  backdrop_ = backdrop;
  ApplyPresentationBackdrop();
}

void WinDesktopWindowPresenter::SetPresentationTopmost(bool topmost) {
  if (!hwnd_ || ((GetWindowLongPtrW(hwnd_, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0) == topmost) return;
  if (!SetWindowPos(hwnd_, topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER))
    FatalWin32("SetWindowPos window topmost", GetLastError());
}

void WinDesktopWindowPresenter::ApplyPresentationBackdrop() {
  if (!hwnd_ || !environment_ || (backdrop_ == WinWindowBackdrop::kSolid && !backdrop_active_)) return;
  // DWMWA_SYSTEMBACKDROP_TYPE first appeared in Windows 11 build 22621.
  // Passing it to older DWM versions safely fails without a PE import.
  static WinBackdropApi const api;
  if (!api.set || !api.extend) return;
  constexpr DWORD kSystemBackdropType = 38;
  constexpr DWORD kNone = 1;
  constexpr DWORD kDesktopAcrylic = 3;
  bool active = false;
  // The DWM material follows the system palette. A window can override the
  // caption theme, but it cannot select an opposing tint for Desktop Acrylic.
  bool const palette_matches_system = DarkTheme() == environment_->snapshot().dark;
  if (backdrop_ == WinWindowBackdrop::kBlurred && !HighContrast() &&
      environment_->transparency_effects() && palette_matches_system) {
    MARGINS const full{-1, -1, -1, -1};
    active = SUCCEEDED(api.set(hwnd_, kSystemBackdropType, &kDesktopAcrylic, sizeof(kDesktopAcrylic))) &&
             SUCCEEDED(api.extend(hwnd_, &full));
  }
  if (!active) {
    api.set(hwnd_, kSystemBackdropType, &kNone, sizeof(kNone));
    MARGINS const none{};
    api.extend(hwnd_, &none);
  }
  if (backdrop_active_ != active) {
    backdrop_active_ = active;
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
  }
}

void WinDesktopWindowPresenter::ApplyChildAppearance(HWND child) {
  if (!environment_) return;
  if (reinterpret_cast<HFONT>(SendMessageW(child, WM_GETFONT, 0, 0)) != environment_->font())
    SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(environment_->font()), TRUE);
  wchar_t class_name[32]{};
  GetClassNameW(child, class_name, 32);
  if ((wcscmp(class_name, L"Edit") == 0 &&
       (GetWindowLongPtrW(child, GWL_STYLE) & ES_MULTILINE)) ||
      wcscmp(class_name, L"ListBox") == 0) {
    auto entry = std::find_if(native_children_.begin(), native_children_.end(),
        [child](auto const& item) { return item.hwnd == child; });
    bool const dark = environment_->dark();
    if (entry->applied_dark_theme != dark) {
      using SetTheme = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
      // Resolve once from System32. Optional themed-scrollbar support stays
      // compatible with Win7; a bare DLL-name search must never load app-local
      // code, and unrelated publications do not keep resetting native themes.
      struct ThemeApi {
        HMODULE module{LoadWinSystemModule(L"uxtheme.dll")};
        SetTheme set_theme{module ? reinterpret_cast<SetTheme>(GetProcAddress(module, "SetWindowTheme")) : nullptr};
        ~ThemeApi() { if (module) FreeLibrary(module); }
      };
      static ThemeApi const theme;
      if (theme.set_theme) theme.set_theme(child, dark ? L"DarkMode_Explorer" : nullptr, nullptr);
      entry->applied_dark_theme = dark;
    }
  }
  if (wcscmp(class_name, L"Button") == 0) {
    LONG_PTR const prior = GetWindowLongPtrW(child, GWL_STYLE);
    LONG_PTR const style = (prior & ~BS_TYPEMASK) |
        (environment_->dark() ? BS_OWNERDRAW : BS_PUSHBUTTON) | BS_MULTILINE | BS_NOTIFY | WS_TABSTOP;
    if (style != prior) {
      SetLastError(ERROR_SUCCESS);
      if (!SetWindowLongPtrW(child, GWL_STYLE, style) && GetLastError() != ERROR_SUCCESS)
        FatalWin32("SetWindowLongPtrW button appearance", GetLastError());
      if (!SetWindowPos(child, nullptr, 0, 0, 0, 0,
          SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED))
        FatalWin32("SetWindowPos button appearance", GetLastError());
    }
  }
  InvalidateRect(child, nullptr, TRUE);
}

void WinDesktopWindowPresenter::RefreshPresentationSettings() {
  if (hwnd_ == nullptr || applying_settings_) return;
  // Font rebinding, native appearance and scrollbar updates may synchronously
  // emit nonclient/frame messages. They are local presentation effects, not a
  // user request to persist a new window frame or publish a model viewport.
  applying_settings_ = true;
  if (!environment_) environment_ = std::make_shared<WinUiEnvironment>(hwnd_);
  auto const* local = LocalDeviceState();
  applied_appearance_ = local->appearance;
  environment_->Refresh(applied_appearance_);
  ApplyPresentationBackdrop();
  for (auto const& child : native_children_) ApplyChildAppearance(child.hwnd);
  applying_settings_ = false;
  RefreshLayout();
  InvalidateRect(hwnd_, nullptr, TRUE);
  ReportEnvironmentFromNative();
}

void WinDesktopWindowPresenter::ReportEnvironmentFromNative(UiEnvironmentReason window_reason) {
  auto const* local = LocalDeviceState();
  if (!environment_ || applying_local_placement_) return;
  auto const& current = environment_->snapshot();
  if (!last_reported_environment_ || *last_reported_environment_ != current) {
    auto const reason = last_reported_environment_ ? UiEnvironmentReason::kSystemNotification
                                                  : UiEnvironmentReason::kStartup;
    model_proxy->Invoke(local->obj_id, &UiDeviceState::ObserveEnvironment, current, reason);
    last_reported_environment_ = current;
  }
  if (IsIconic(hwnd_)) return;
  // Fullscreen/maximized still report actual monitor/DPI/frame facts, but never
  // request to replace the saved normal-window preference.
  if (IsPresentationFullscreen() || IsZoomed(hwnd_)) {
    if (!last_reported_window_ && !local->PlacementFor(window.id())) return;
    window_reason = UiEnvironmentReason::kSystemNotification;
  }
  auto const window_environment = environment_->WindowSnapshot(window.id());
  if (window_reason == UiEnvironmentReason::kUserWindowChange)
    pending_user_placement_ = window_environment;
  if (!last_reported_window_ || *last_reported_window_ != window_environment ||
      window_reason == UiEnvironmentReason::kUserWindowChange) {
    auto const reason = last_reported_window_ ? window_reason : UiEnvironmentReason::kStartup;
    model_proxy->Invoke(local->obj_id, &UiDeviceState::ObserveWindow, window_environment, reason);
    last_reported_window_ = window_environment;
  }
}

void WinDesktopWindowPresenter::RecordMaximizedMonitorOnClose() {
  if (!native_maximized_.value_or(false) || fullscreen_ || !environment_)
    return;
  auto* local = LocalDeviceState();
  auto* placement = local->PlacementFor(window.id());
  if (!pending_user_placement_ && !placement) return;
  auto const& previous = pending_user_placement_
                             ? pending_user_placement_->monitor_key
                             : placement->preferred_monitor;
  auto observed = environment_->WindowSnapshot(window.id());
  if (previous == observed.monitor_key) return;
  // Win+Shift+Arrow can move a zoomed HWND without a normal-size drag.
  // A fallback after unplugging the preferred monitor must keep its preference.
  WinUiEnvironment live{nullptr};
  auto const& displays = live.snapshot().monitors;
  if (std::none_of(displays.begin(), displays.end(), [&](auto const& display) {
        return display.key == previous;
      }))
    return;
  observed.frame_dip = pending_user_placement_
                           ? pending_user_placement_->frame_dip
                           : placement->frame_dip;
  model_proxy->Invoke(local->obj_id, &UiDeviceState::ObserveWindow,
                      std::move(observed),
                      UiEnvironmentReason::kUserWindowChange);
}

void WinDesktopWindowPresenter::ApplyLocalPlacement() {
  auto const* local = LocalDeviceState();
  if (!hwnd_ || applying_local_placement_) return;
  if (IsPresentationFullscreen()) {
    RefreshFullscreenBounds();
    return;
  }
  // A queued topology publication must not move an HWND inside the native
  // modal drag, or overwrite its final preference before the model acknowledges
  // that user input. Do not consume the revision while it is deferred.
  if (interactive_move_active_ || IsIconic(hwnd_)) return;
  auto const* placement = local->PlacementFor(window.id());
  if (pending_user_placement_) {
    if (!placement || placement->preferred_monitor != pending_user_placement_->monitor_key ||
        placement->frame_dip != pending_user_placement_->frame_dip) return;
    pending_user_placement_.reset();
  }
  if (!placement || placement->revision == applied_placement_revision_) return;
  if (applied_placement_revision_ == 0 && placement->revision == 1 && last_reported_window_ &&
      placement->resolved_monitor == last_reported_window_->monitor_key &&
      placement->frame_dip == last_reported_window_->frame_dip) {
    // The first preference for this newly created window was just observed
    // from native UI; do not replay its older queued geometry over a live drag.
    applied_placement_revision_ = placement->revision;
    return;
  }
  auto monitor = std::find_if(local->environment.monitors.begin(), local->environment.monitors.end(),
      [&](auto const& item) { return item.key == placement->resolved_monitor; });
  // A temporarily headless environment has no placement to apply yet.
  if (monitor == local->environment.monitors.end()) return;
  auto const& work = monitor->work_area;
  UINT const previous_dpi = GetWinWindowDpi(hwnd_);
  applying_local_placement_ = true;
  bool const prior_native = applying_native_frame_;
  applying_native_frame_ = true;
  bool const maximized = IsZoomed(hwnd_) != FALSE;
  // Move the normal restore frame using the same preferred DIPs, then retain
  // the native show state on the selected display. SetWindowPos alone on a
  // zoomed HWND can leave its maximize bounds on the old display.
  if (maximized) ShowWindow(hwnd_, SW_RESTORE);
  if (!environment_ || environment_->WindowSnapshot(window.id()).monitor_key != monitor->key) {
    // Fit the staging frame entirely inside the selected monitor before asking
    // the HWND for its DPI. A large source frame must not retain another monitor.
    if (!SetWindowPos(hwnd_, nullptr, work.x, work.y,
        std::max(1, std::min(64, work.width)), std::max(1, std::min(64, work.height)),
        SWP_NOZORDER | SWP_NOACTIVATE))
      FatalWin32("SetWindowPos resolved monitor", GetLastError());
  }
  auto const dpi = GetWinWindowDpi(hwnd_);
  auto const& dip = placement->frame_dip;
  int const width = std::clamp(MulDiv(dip.width, dpi, 96), 1, std::max(1, work.width));
  int const height = std::clamp(MulDiv(dip.height, dpi, 96), 1, std::max(1, work.height));
  int const x = work.x + std::clamp(MulDiv(dip.x, dpi, 96), 0, std::max(0, work.width - width));
  int const y = work.y + std::clamp(MulDiv(dip.y, dpi, 96), 0, std::max(0, work.height - height));
  RECT current{}; GetWindowRect(hwnd_, &current);
  if (current.left != x || current.top != y || current.right - current.left != width ||
      current.bottom - current.top != height) {
    if (!SetWindowPos(hwnd_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE))
      FatalWin32("SetWindowPos local placement", GetLastError());
  }
  applied_placement_revision_ = placement->revision;
  if (FitsPresentationContent()) content_fit_anchor_ = POINT{x, y};
  if (maximized) ShowWindow(hwnd_, SW_MAXIMIZE);
  applying_native_frame_ = prior_native;
  applying_local_placement_ = false;
  if (environment_) {
    if (previous_dpi != GetWinWindowDpi(hwnd_)) RefreshPresentationSettings();
    else ReportEnvironmentFromNative();
  }
}

void WinDesktopWindowPresenter::KeepInCurrentWorkArea() {
  if (hwnd_ == nullptr || IsIconic(hwnd_) || IsZoomed(hwnd_)) return;
  MONITORINFO info{sizeof(info)};
  if (!GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &info))
    FatalWin32("GetMonitorInfoW work area", GetLastError());
  RECT bounds{};
  if (!GetWindowRect(hwnd_, &bounds)) FatalWin32("GetWindowRect work area", GetLastError());
  auto const& work = info.rcWork;
  LONG const width = std::min(bounds.right - bounds.left, work.right - work.left);
  LONG const height = std::min(bounds.bottom - bounds.top, work.bottom - work.top);
  LONG const x = std::clamp(bounds.left, work.left, work.right - width);
  LONG const y = std::clamp(bounds.top, work.top, work.bottom - height);
  if (x != bounds.left || y != bounds.top || width != bounds.right - bounds.left ||
      height != bounds.bottom - bounds.top) {
    if (!SetWindowPos(hwnd_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE))
      FatalWin32("SetWindowPos work area", GetLastError());
  }
}

void WinDesktopWindowPresenter::RegisterChildControl(HWND child, std::uint32_t control_id) {
  native_children_.push_back({child, control_id});
  ApplyChildAppearance(child);
  RefreshLayout();
}
void WinDesktopWindowPresenter::UnregisterChildControl(HWND child) {
  std::erase_if(native_children_, [child](auto const& item) { return item.hwnd == child; });
}

bool WinDesktopWindowPresenter::NativeMeasurementsReady() const {
  UiLayoutNode const* root = LayoutRoot();
  auto ready = [&](auto&& self, UiLayoutNode const& node) -> bool {
    if (node.flow == UiLayoutFlow::kLeaf) {
      return std::any_of(native_children_.begin(), native_children_.end(), [&](auto const& child) {
        return child.control_id == node.control_id;
      });
    }
    return std::all_of(node.children.begin(), node.children.end(), [&](auto const& child) {
      return self(self, child);
    });
  };
  return ready(ready, *root);
}

UiConstraintLayoutResult WinDesktopWindowPresenter::ComputeLocalLayout(int fit_max_width_px) const {
  UiLayoutNode const* const root = LayoutRoot();
  if (hwnd_ == nullptr) return {};
  double const scale = LayoutScale();
  RECT client{};
  if (!GetClientRect(hwnd_, &client)) FatalWin32("GetClientRect local layout", GetLastError());
  HDC const dc = GetDC(hwnd_);
  if (!dc) FatalWin32("GetDC control measurements", GetLastError());
  HGDIOBJ const previous = SelectObject(dc, environment_->font());
  bool const wrap_label = FitsPresentationContent() || HasPresentationBackdrop();
  std::vector<UiLayoutMeasurement> measurements;
  for (auto const& child : native_children_) {
    wchar_t class_name[32]{}; GetClassNameW(child.hwnd, class_name, 32);
    bool const button = wcscmp(class_name, L"Button") == 0;
    if (!button) {
      bool const label=wcscmp(class_name,L"Static")==0;
      auto const font = label ? reinterpret_cast<HFONT>(SendMessageW(child.hwnd, WM_GETFONT, 0, 0)) : nullptr;
      auto const previous_font = font ? SelectObject(dc, font) : nullptr;
      TEXTMETRICW metrics{}; GetTextMetricsW(dc, &metrics);
      auto const line=(metrics.tmHeight+metrics.tmExternalLeading)/scale;
      bool const edit=wcscmp(class_name,L"Edit")==0;
      bool const multiline=edit&&(GetWindowLongPtrW(child.hwnd,GWL_STYLE)&ES_MULTILINE);
      bool const list=wcscmp(class_name,L"ListBox")==0;
      double preferred_width=0;
      double minimum_width=0;
      if(label){
        int const length=GetWindowTextLengthW(child.hwnd);std::wstring text(length+1,L'\0');GetWindowTextW(child.hwnd,text.data(),length+1);
        RECT bounds{};DrawTextW(dc,text.c_str(),length,&bounds,DT_CALCRECT|DT_SINGLELINE|DT_NOPREFIX);
        preferred_width=(bounds.right-bounds.left)/scale;
        if (wrap_label) {
          minimum_width = metrics.tmMaxCharWidth / scale;
        } else {
          std::size_t begin=0;
          while(begin<static_cast<std::size_t>(length)){
            auto end=text.find_first_of(L" \t\r\n",begin);if(end==std::wstring::npos||end>static_cast<std::size_t>(length))end=length;
            SIZE word{};GetTextExtentPoint32W(dc,text.data()+begin,static_cast<int>(end-begin),&word);minimum_width=std::max(minimum_width,word.cx/scale);begin=end+1;
          }
        }
      }
      measurements.push_back({child.control_id,label?minimum_width:metrics.tmAveCharWidth/scale*4,
          line*(multiline||list?3:1)+8,preferred_width,line+8});
      if (previous_font) SelectObject(dc, previous_font);
      continue;
    }
    int const length = GetWindowTextLengthW(child.hwnd);
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    GetWindowTextW(child.hwnd, text.data(), length + 1); text.resize(length);
    RECT full{};
    DrawTextW(dc, text.c_str(), length, &full, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    double longest_word = 0;
    std::size_t begin = 0;
    while (begin < text.size()) {
      auto end = text.find_first_of(L" \t\r\n", begin);
      if (end == std::wstring::npos) end = text.size();
      SIZE word{};
      GetTextExtentPoint32W(dc, text.data() + begin, static_cast<int>(end - begin), &word);
      longest_word = std::max(longest_word, static_cast<double>(word.cx));
      begin = end + 1;
    }
    measurements.push_back({child.control_id,
        longest_word / scale + 24, (full.bottom - full.top) / scale + 12,
        (full.right - full.left) / scale + 24, (full.bottom - full.top) / scale + 12});
  }
  // The caption-adjacent action is a fixed native toolbar. Its description is
  // supplied by the application and both toolbar/content use the one portable
  // solver. Scroll only content, keeping fullscreen exit reachable at any size.
  UiConstraintLayoutResult toolbar;
  double toolbar_height = 0;
  double width = client.right / scale;
  if (fit_max_width_px > 0) {
    double const max_width = fit_max_width_px / scale;
    auto const intrinsic = ComputeUiConstraintLayout(*root, max_width, 0, measurements);
    if (!intrinsic.valid) FatalWin32(intrinsic.error.c_str(), ERROR_INVALID_DATA);
    // Round the chosen viewport once, before measuring wrapped native text.
    width = std::min(static_cast<double>(fit_max_width_px),
                     std::ceil(intrinsic.preferred_width * scale)) / scale;
  }
  if (fullscreen_action_) {
    auto remeasure_toolbar = [&](std::uint32_t id, double width) {
      auto measured = *std::find_if(measurements.begin(), measurements.end(),
          [id](auto const& value) { return value.control_id == id; });
      int const length = GetWindowTextLengthW(fullscreen_action_);
      std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
      GetWindowTextW(fullscreen_action_, text.data(), length + 1);
      RECT wrapped{0, 0, std::max(1, static_cast<int>(std::floor((width - 24) * scale))), 0};
      DrawTextW(dc, text.c_str(), length, &wrapped, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
      measured.min_height = std::max(measured.min_height, (wrapped.bottom - wrapped.top) / scale + 12);
      measured.preferred_height = std::max(measured.preferred_height, measured.min_height);
      return measured;
    };
    toolbar = ComputeUiConstraintLayout(*FullscreenActionLayout(), width, 0, measurements,
        remeasure_toolbar);
    if (!toolbar.valid) FatalWin32(toolbar.error.c_str(), ERROR_INVALID_DATA);
    toolbar_height = toolbar.content_height;
  }
  auto solve_content = [&] {
    return ComputeUiConstraintLayout(*root, width,
        fit_max_width_px > 0 ? 0 : std::max(0.0, client.bottom / scale - toolbar_height), measurements);
  };
  auto result = solve_content();
  // Width-dependent text wrapping is measured with the actual native font.
  // Monotonic height refinement avoids oscillation between alternative layouts.
  for (int pass = 0; pass < 3; ++pass) {
    bool changed = false;
    for (auto& measured : measurements) {
      auto rect = std::find_if(result.controls.begin(), result.controls.end(), [&](auto const& item) {
        return item.control_id == measured.control_id;
      });
      auto child = std::find_if(native_children_.begin(), native_children_.end(), [&](auto const& item) {
        return item.control_id == measured.control_id;
      });
      if (rect == result.controls.end() || child == native_children_.end()) continue;
      wchar_t class_name[32]{}; GetClassNameW(child->hwnd, class_name, 32);
      bool const button=wcscmp(class_name,L"Button")==0;
      bool const label=wcscmp(class_name,L"Static")==0;
      if(!button&&!label)continue;
      double const horizontal_padding=button?24:0;
      double const vertical_padding=button?12:8;
      int const length = GetWindowTextLengthW(child->hwnd);
      std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
      GetWindowTextW(child->hwnd, text.data(), length + 1);
      RECT text_rect{0, 0, std::max(1, static_cast<int>(std::floor((rect->width - horizontal_padding) * scale))), 0};
      auto const font = label && wrap_label
          ? reinterpret_cast<HFONT>(SendMessageW(child->hwnd, WM_GETFONT, 0, 0)) : nullptr;
      auto const prior = font ? SelectObject(dc, font) : nullptr;
      UINT const format = label && wrap_label
          ? kWinWrappedLabelDrawFlags : DT_WORDBREAK | DT_NOPREFIX;
      DrawTextW(dc, text.c_str(), length, &text_rect, DT_CALCRECT | format);
      if (prior) SelectObject(dc, prior);
      double const height = (text_rect.bottom - text_rect.top) / scale + vertical_padding;
      if (height > measured.min_height + 0.01) {
        measured.min_height = height;
        measured.preferred_height = std::max(measured.preferred_height, height);
        changed = true;
      }
    }
    if (!changed) break;
    result = solve_content();
  }
  SelectObject(dc, previous); ReleaseDC(hwnd_, dc);
  if (!result.valid) FatalWin32(result.error.c_str(), ERROR_INVALID_DATA);
  for (auto& rect : result.controls) rect.y += toolbar_height;
  result.content_height += toolbar_height;
  result.controls.insert(result.controls.end(), toolbar.controls.begin(), toolbar.controls.end());
  return result;
}

void WinDesktopWindowPresenter::FitContentToWorkArea() {
  if (!FitsPresentationContent() || interactive_move_active_ || fullscreen_ ||
      changing_fullscreen_ || IsZoomed(hwnd_) || IsIconic(hwnd_)) return;
  MONITORINFO monitor{sizeof(monitor)};
  if (!GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &monitor))
    FatalWin32("GetMonitorInfoW content fitting", GetLastError());
  RECT frame{};
  if (!GetWindowRect(hwnd_, &frame)) FatalWin32("GetWindowRect content fitting", GetLastError());
  if (!content_fit_anchor_) content_fit_anchor_ = POINT{frame.left, frame.top};
  auto const& work = monitor.rcWork;
  LONG const max_width = work.right - work.left;
  LONG const max_height = work.bottom - work.top;
  if (max_width <= 0 || max_height <= 0) return;
  auto const nonclient = NonclientSize(hwnd_);
  double const scale = LayoutScale();
  int const client_cap = static_cast<int>(std::clamp(
      std::floor(max_fit_client_width_dip_ * scale), 1.0,
      static_cast<double>(std::max(1L, max_width - nonclient.cx))));
  auto const layout = ComputeLocalLayout(client_cap);
  LONG const width = std::min(max_width, nonclient.cx + std::min<LONG>(client_cap,
      static_cast<LONG>(std::ceil(layout.content_width * scale))));
  LONG const height = std::min(max_height, nonclient.cy + static_cast<LONG>(
      std::min(static_cast<double>(max_height), std::ceil(layout.content_height * scale))));
  LONG const x = std::clamp(content_fit_anchor_->x, work.left, work.right - width);
  LONG const y = std::clamp(content_fit_anchor_->y, work.top, work.bottom - height);
  if (x == frame.left && y == frame.top && width == frame.right - frame.left &&
      height == frame.bottom - frame.top) return;
  if (!SetWindowPos(hwnd_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE))
    FatalWin32("SetWindowPos content fitting", GetLastError());
}

UiControlLayout WinDesktopWindowPresenter::ResolveChildLayout(UiControlLayout requested) const {
  if (environment_ == nullptr || !NativeMeasurementsReady()) {
    // Siblings are created synchronously before their first complete layout.
    // Use a provisional native box, never serialized measured rectangles.
    return {0, 0, 1, 1, requested.control_id};
  }
  auto const result = ComputeLocalLayout();
  auto const found = std::find_if(result.controls.begin(), result.controls.end(), [&](auto const& rect) {
    return rect.control_id == requested.control_id;
  });
  if (found == result.controls.end()) FatalWin32("Missing required child in layout", ERROR_INVALID_DATA);
  double const scale = LayoutScale();
  int const left = static_cast<int>(std::lround(found->x * scale));
  int const top = static_cast<int>(std::lround(found->y * scale));
  int const right = static_cast<int>(std::lround((found->x + found->width) * scale));
  int const bottom = static_cast<int>(std::lround((found->y + found->height) * scale));
  bool const toolbar = requested.control_id == kFullscreenActionId && fullscreen_action_;
  return {left - (toolbar ? 0 : scroll_x_), top - (toolbar ? 0 : scroll_y_), std::max(1, right - left),
          std::max(1, bottom - top), requested.control_id};
}

void WinDesktopWindowPresenter::RefreshLayout() {
  if (applying_layout_ || !environment_ || layout_pending_) return;
  // A publication updates sibling presenters sequentially. Measure and place
  // the complete native set after every sibling has applied its visibility.
  layout_pending_ = true;
  if (!PostMessageW(hwnd_, kValidateLayoutChildren, 0, 0))
    FatalWin32("PostMessageW layout readiness", GetLastError());
}

void WinDesktopWindowPresenter::ApplyPendingLayout() {
  if (applying_layout_ || !environment_) return;
  applying_layout_ = true;
  bool const fits_content = FitsPresentationContent();
  FitContentToWorkArea();
  // The native drag owns the temporary frame. A DPI change can update the
  // fonts before that frame is fitted, so keep the last scrollbar ranges until
  // WM_EXITSIZEMOVE schedules the fit and scrollbar reconciliation together.
  bool const defer_scrollbars = fits_content && interactive_move_active_;
  for (int pass = 0; !defer_scrollbars && pass < 2; ++pass) {
    auto const result = ComputeLocalLayout();
    RECT client{}; GetClientRect(hwnd_, &client);
    SCROLLINFO horizontal{sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS};
    int const content_width = fits_content && !result.overflow_x ? client.right :
        static_cast<int>(std::ceil(result.content_width * LayoutScale()));
    horizontal.nMax = std::max(0, content_width - 1);
    horizontal.nPage = static_cast<UINT>(client.right); horizontal.nPos = scroll_x_;
    ApplyScrollInfoIfChanged(hwnd_, SB_HORZ, horizontal);
    SCROLLINFO vertical{sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS};
    int const content_height = fits_content && !result.overflow_y ? client.bottom :
        static_cast<int>(std::ceil(result.content_height * LayoutScale()));
    vertical.nMax = std::max(0, content_height - 1);
    vertical.nPage = static_cast<UINT>(client.bottom); vertical.nPos = scroll_y_;
    ApplyScrollInfoIfChanged(hwnd_, SB_VERT, vertical);
    scroll_x_ = GetScrollPos(hwnd_, SB_HORZ); scroll_y_ = GetScrollPos(hwnd_, SB_VERT);
  }
  // The final scrollbar update may itself alter the native client viewport.
  auto const result = ComputeLocalLayout();
  for (auto const& child : native_children_) {
    if((GetWindowLongPtrW(child.hwnd,GWL_STYLE)&WS_VISIBLE)==0)continue;
    auto const found = std::find_if(result.controls.begin(), result.controls.end(), [&](auto const& rect) {
      return rect.control_id == child.control_id;
    });
    if (found == result.controls.end()) FatalWin32("Missing required child in layout", ERROR_INVALID_DATA);
    double const scale = LayoutScale();
    int const left = static_cast<int>(std::lround(found->x * scale));
    int const top = static_cast<int>(std::lround(found->y * scale));
    int const right = static_cast<int>(std::lround((found->x + found->width) * scale));
    int const bottom = static_cast<int>(std::lround((found->y + found->height) * scale));
    bool const toolbar = child.hwnd == fullscreen_action_;
    SetNativeChildFrameIfChanged(child.hwnd, left - (toolbar ? 0 : scroll_x_), top - (toolbar ? 0 : scroll_y_),
                                std::max(1, right - left), std::max(1, bottom - top));
  }
  if (fullscreen_action_ && GetTopWindow(hwnd_) != fullscreen_action_ &&
      !SetWindowPos(fullscreen_action_, HWND_TOP, 0, 0, 0, 0,
      SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE))
    FatalWin32("SetWindowPos fixed fullscreen action", GetLastError());
  applying_layout_ = false;
}
void WinDesktopWindowPresenter::ScrollContent(int bar, WPARAM command) {
  SCROLLINFO info{sizeof(info), SIF_ALL}; GetScrollInfo(hwnd_, bar, &info);
  int position = info.nPos;
  switch (LOWORD(command)) {
    case SB_LINEUP: position -= static_cast<int>(24 * LayoutScale()); break;
    case SB_LINEDOWN: position += static_cast<int>(24 * LayoutScale()); break;
    case SB_PAGEUP: position -= static_cast<int>(info.nPage); break;
    case SB_PAGEDOWN: position += static_cast<int>(info.nPage); break;
    case SB_THUMBTRACK: case SB_THUMBPOSITION: position = info.nTrackPos; break;
    case SB_TOP: position = info.nMin; break;
    case SB_BOTTOM: position = info.nMax; break;
    default: return;
  }
  SetScrollPos(hwnd_, bar, position, TRUE);
  if (bar == SB_VERT) scroll_y_ = GetScrollPos(hwnd_, bar); else scroll_x_ = GetScrollPos(hwnd_, bar);
  RefreshLayout();
}
void WinDesktopWindowPresenter::EnsureFocusedControlVisible() {
  HWND const focused = GetFocus();
  if (!focused || focused == fullscreen_action_ || GetParent(focused) != hwnd_) return;
  int x, y, width, height; ReadChildClientFrame(focused, x, y, width, height);
  RECT client{}; GetClientRect(hwnd_, &client);
  int content_top = 0;
  if (fullscreen_action_) {
    int action_x, action_y, action_width, action_height;
    ReadChildClientFrame(fullscreen_action_, action_x, action_y, action_width, action_height);
    content_top = action_y + action_height;
  }
  // The fixed action covers the top of the scrolled content. Oversized
  // controls keep their leading edge visible instead of bottom-aligning it
  // behind that action when the remaining viewport is smaller than the control.
  if (y < content_top || height > client.bottom - content_top)
    scroll_y_ += y - content_top;
  else if (y + height > client.bottom) scroll_y_ += y + height - client.bottom;
  if (x < 0) scroll_x_ += x;
  else if (x + width > client.right) scroll_x_ += x + width - client.right;
  RefreshLayout();
}
bool WinDesktopWindowPresenter::PaintOwnerButton(DRAWITEMSTRUCT const& item) {
  if (!environment_ || !environment_->dark() || item.CtlType != ODT_BUTTON) return false;
  bool const disabled = (item.itemState & ODS_DISABLED) != 0;
  COLORREF background = environment_->control_background();
  if (item.itemState & ODS_SELECTED) background = RGB(65, 65, 65);
  HBRUSH brush = CreateSolidBrush(background);
  FillRect(item.hDC, &item.rcItem, brush); DeleteObject(brush);
  brush = CreateSolidBrush(environment_->border()); FrameRect(item.hDC, &item.rcItem, brush); DeleteObject(brush);
  SetBkMode(item.hDC, TRANSPARENT);
  SetTextColor(item.hDC, disabled ? environment_->disabled_foreground() : environment_->foreground());
  HGDIOBJ const previous = SelectObject(item.hDC, environment_->font());
  int const length = GetWindowTextLengthW(item.hwndItem);
  std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
  GetWindowTextW(item.hwndItem, text.data(), length + 1);
  RECT content = item.rcItem; InflateRect(&content, -static_cast<int>(12 * LayoutScale()), -static_cast<int>(6 * LayoutScale()));
  RECT measured = content;
  DrawTextW(item.hDC, text.c_str(), length, &measured, DT_CALCRECT | DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
  content.top += std::max(0L, (content.bottom - content.top - measured.bottom + measured.top) / 2);
  DrawTextW(item.hDC, text.c_str(), length, &content, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
  SelectObject(item.hDC, previous);
  if ((item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT)) {
    RECT focus = item.rcItem; InflateRect(&focus, -3, -3); DrawFocusRect(item.hDC, &focus);
  }
  return true;
}

WinDesktopWindowPresenter* WinListContainerPresenter::Desktop() const {
  return static_cast<WinDesktopWindowPresenter*>(window_presenter.operator->());
}

void WinListContainerPresenter::OnLoad() {
  auto* desktop = Desktop();
  hwnd_ = CreateWindowExW(
      WS_EX_CLIENTEDGE, L"LISTBOX", L"",
      // The common solver owns the exact outer rectangle. Default integral
      // item sizing silently rounds this height and defeats native equality.
      WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
      layout_x, layout_y, layout_width, layout_height, desktop->hwnd(),
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(control_id)),
      GetModuleHandleW(nullptr), nullptr);
  if (hwnd_ == nullptr) {
    FatalWin32("CreateWindowExW Ui list", GetLastError());
  }
  EnableWindow(hwnd_, TRUE);
  SetUserData(hwnd_, this);
  if (PresentationScrollAnchor() && !SetWindowSubclass(hwnd_, ListSubclassProc, 1,
                         reinterpret_cast<DWORD_PTR>(this))) {
    FatalWin32("SetWindowSubclass Ui list", GetLastError());
  }
  desktop->RegisterChildControl(hwnd_, control_id);
  SyncFromMirror();
}

LRESULT CALLBACK WinListContainerPresenter::ListSubclassProc(
    HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR subclass_id,
    DWORD_PTR context) {
  auto& self = *reinterpret_cast<WinListContainerPresenter*>(context);
  if (message == WM_NCDESTROY)
    RemoveWindowSubclass(hwnd, ListSubclassProc, subclass_id);
  LRESULT const result = DefSubclassProc(hwnd, message, wparam, lparam);
  if (self.syncing_scroll_ || message == WM_NCDESTROY) return result;
  if (message == WM_SIZE) {
    self.RestoreInitialScroll();
    self.RememberNativeScroll();
  }
  // Observe after the native control processes input, including keyboard
  // selection/autofocus and its captured mouse-drag autoscroll timer.
  if (message == WM_VSCROLL || message == WM_MOUSEWHEEL ||
      message == WM_KEYDOWN || message == WM_LBUTTONDOWN ||
      message == WM_LBUTTONUP || message == WM_LBUTTONDBLCLK ||
      (message == WM_MOUSEMOVE && (wparam & MK_LBUTTON)) ||
      (message == WM_TIMER && GetCapture() == hwnd))
    self.ObserveNativeScroll();
  return result;
}

void WinListContainerPresenter::RestoreInitialScroll() {
  if (restored_scroll_ || native_row_ids_.empty()) return;
  RECT client{};
  if (!GetClientRect(hwnd_, &client) || client.bottom <= client.top) return;
  auto const anchor = PresentationScrollAnchor();
  restored_scroll_ = true;
  if (!anchor) return;
  auto const found = std::find(native_row_ids_.begin(), native_row_ids_.end(),
                               anchor->row_id);
  if (!anchor->row_id.is_valid() || found != native_row_ids_.end()) {
    auto const index = found == native_row_ids_.end()
        ? 0 : std::distance(native_row_ids_.begin(), found);
    if (SendMessageW(hwnd_, LB_SETTOPINDEX, static_cast<WPARAM>(index), 0) == LB_ERR)
      FatalWin32("LB_SETTOPINDEX Ui list initial", ERROR_INVALID_DATA);
  }
  // An imported USER may not contain the LOCAL referent. Native fallback
  // stays presentation-only until the next genuine user scroll.
  RememberNativeScroll();
}

void WinListContainerPresenter::RememberNativeScroll() {
  if (!PresentationScrollAnchor()) return;
  LRESULT const top = SendMessageW(hwnd_, LB_GETTOPINDEX, 0, 0);
  if (top >= 0 && top < static_cast<LRESULT>(native_row_ids_.size()))
    last_native_scroll_ = UiListScrollAnchor{native_row_ids_[top], 0};
}

void WinListContainerPresenter::ObserveNativeScroll() {
  if (!restored_scroll_ || !PresentationScrollAnchor()) return;
  LRESULT const top = SendMessageW(hwnd_, LB_GETTOPINDEX, 0, 0);
  if (top < 0 || top >= static_cast<LRESULT>(native_row_ids_.size())) return;
  UiListScrollAnchor const anchor{native_row_ids_[top], 0};
  if (last_native_scroll_ == anchor) return;
  last_native_scroll_ = anchor;
  SubmitListScrollFromUi(anchor);
}

bool WinListContainerPresenter::OnCommand(std::uint32_t command_id,
                                          std::uint16_t notification_code) {
  (void)command_id;
  return HandleListNotification(notification_code);
}

bool WinListContainerPresenter::HandleListNotification(
    std::uint16_t notification_code) {
  if (notify_list_selection_change &&
      notification_code == kLbnSelchange) {
    LRESULT const sel = SendMessageW(hwnd_, LB_GETCURSEL, 0, 0);
    if (sel == LB_ERR) {
      return true;
    }
    SubmitListRowSelectionChangedFromUi(static_cast<std::size_t>(sel));
    return true;
  }
  if (notification_code != kLbnDblclk) {
    return false;
  }
  LRESULT const sel = SendMessageW(hwnd_, LB_GETCURSEL, 0, 0);
  if (sel == LB_ERR) {
    return true;
  }
  SubmitListRowActivatedFromUi(static_cast<std::size_t>(sel));
  return true;
}

namespace {

std::vector<std::wstring> ReadListBoxStrings(HWND hwnd) {
  LRESULT const count = SendMessageW(hwnd, LB_GETCOUNT, 0, 0);
  if (count == LB_ERR) {
    FatalWin32("LB_GETCOUNT Ui list", ERROR_INVALID_DATA);
  }
  std::vector<std::wstring> out;
  out.reserve(static_cast<std::size_t>(count));
  for (LRESULT i = 0; i < count; ++i) {
    LRESULT const len = SendMessageW(hwnd, LB_GETTEXTLEN, static_cast<WPARAM>(i),
                                     0);
    if (len == LB_ERR) {
      FatalWin32("LB_GETTEXTLEN Ui list", ERROR_INVALID_DATA);
    }
    std::wstring text(static_cast<std::size_t>(len) + 1, L'\0');
    if (SendMessageW(hwnd, LB_GETTEXT, static_cast<WPARAM>(i),
                     reinterpret_cast<LPARAM>(text.data())) == LB_ERR) {
      FatalWin32("LB_GETTEXT Ui list", ERROR_INVALID_DATA);
    }
    text.resize(static_cast<std::size_t>(len));
    out.push_back(std::move(text));
  }
  return out;
}

void ApplyPublishedListSelection(HWND hwnd, bool notify_list_selection_change,
                                 ui::UiListContainer const* container,
                                 std::size_t row_count) {
  if (!notify_list_selection_change) {
    return;
  }
  std::int32_t const desired = container->PresentationSelectionIndex();
  LRESULT const current_sel = SendMessageW(hwnd, LB_GETCURSEL, 0, 0);
  if (desired >= 0 && desired < static_cast<std::int32_t>(row_count)) {
    if (current_sel != desired) {
      if (SendMessageW(hwnd, LB_SETCURSEL, static_cast<WPARAM>(desired), 0) == LB_ERR) {
        FatalWin32("LB_SETCURSEL Ui list", ERROR_INVALID_DATA);
      }
    }
    return;
  }
  if (desired == -1 && current_sel != LB_ERR) {
    // Clearing the selection returns LB_ERR even on success.
    SendMessageW(hwnd, LB_SETCURSEL, static_cast<WPARAM>(-1), 0);
  }
}

void RestoreListSelection(HWND hwnd, LRESULT selection) {
  if (SendMessageW(hwnd, LB_SETCURSEL, static_cast<WPARAM>(selection), 0) == LB_ERR) {
    FatalWin32("LB_SETCURSEL Ui list restore", ERROR_INVALID_DATA);
  }
}

void RestoreListTop(HWND hwnd, LRESULT previous_top, std::size_t row_count) {
  if (previous_top < 0 || row_count == 0) return;
  auto const top = std::min(previous_top, static_cast<LRESULT>(row_count - 1));
  if (SendMessageW(hwnd, LB_GETTOPINDEX, 0, 0) == top) return;
  if (SendMessageW(hwnd, LB_SETTOPINDEX, static_cast<WPARAM>(top), 0) == LB_ERR) {
    FatalWin32("LB_SETTOPINDEX Ui list", ERROR_INVALID_DATA);
  }
}

}  // namespace

std::string WinListContainerPresenter::ResolveAccessibleName(int language_index) const {
  return window_presenter->ResolvePresentedWindowTitle(language_index);
}

void WinListContainerPresenter::SyncFromMirror() {
  syncing_scroll_ = true;
  LRESULT const previous_top = SendMessageW(hwnd_, LB_GETTOPINDEX, 0, 0);
  std::optional<ae::ObjId> previous_row;
  if (previous_top >= 0 && previous_top < static_cast<LRESULT>(native_row_ids_.size()))
    previous_row = native_row_ids_[previous_top];
  std::vector<ae::ObjId> desired_ids;
  for (auto const& row : container->rows) desired_ids.push_back(row.id());
  bool preserve_native_top = native_row_ids_ != desired_ids;
  auto const apply_layout = [this] {
    ui::UiControlLayout const layout = window_presenter->ResolveChildLayout(
        {layout_x, layout_y, layout_width, layout_height, control_id});
    ApplyListLayoutFromMirror(hwnd_, layout.x, layout.y, layout.width, layout.height);
    Desktop()->RefreshLayout();
  };
  auto const finish = [&] {
    native_row_ids_ = std::move(desired_ids);
    if (restored_scroll_ && preserve_native_top) {
      auto const found = previous_row
          ? std::find(native_row_ids_.begin(), native_row_ids_.end(), *previous_row)
          : native_row_ids_.end();
      LRESULT const top = found == native_row_ids_.end() ? previous_top
          : std::distance(native_row_ids_.begin(), found);
      RestoreListTop(hwnd_, top, native_row_ids_.size());
    }
    apply_layout();
    RestoreInitialScroll();
    RememberNativeScroll();
    syncing_scroll_ = false;
  };
  int const language_index = window_presenter->locale->language_index();
  auto const accessible_title = ResolveAccessibleName(language_index);
  if (accessible_title.empty()) {
    accessible_name_.Clear(hwnd_);
  } else {
    accessible_name_.Set(hwnd_, accessible_title);
  }
  std::vector<std::string> const labels =
      ResolveListRowPrimaryTexts(language_index);
  std::vector<std::wstring> desired;
  desired.reserve(labels.size());
  for (std::string const& label : labels) {
    desired.push_back(Utf8ToWide(label));
  }

  std::vector<std::wstring> const current = ReadListBoxStrings(hwnd_);
  preserve_native_top = preserve_native_top || current != desired;
  if (current == desired) {
    ApplyPublishedListSelection(hwnd_, notify_list_selection_change,
                                container.operator->(), desired.size());
    finish();
    return;
  }

  LRESULT const previous_sel = SendMessageW(hwnd_, LB_GETCURSEL, 0, 0);

  if (current.size() == desired.size()) {
    for (std::size_t i = 0; i < desired.size(); ++i) {
      if (current[i] == desired[i]) {
        continue;
      }
      if (SendMessageW(hwnd_, LB_DELETESTRING, static_cast<WPARAM>(i), 0) == LB_ERR) {
        FatalWin32("LB_DELETESTRING Ui list", ERROR_INVALID_DATA);
      }
      if (SendMessageW(hwnd_, LB_INSERTSTRING, static_cast<WPARAM>(i),
                       reinterpret_cast<LPARAM>(desired[i].c_str())) < 0) {
        FatalWin32("LB_INSERTSTRING Ui list", ERROR_NOT_ENOUGH_MEMORY);
      }
    }
    if (notify_list_selection_change) {
      ApplyPublishedListSelection(hwnd_, notify_list_selection_change,
                                  container.operator->(), desired.size());
    } else if (previous_sel != LB_ERR && previous_sel >= 0 &&
               previous_sel < static_cast<LRESULT>(desired.size())) {
      RestoreListSelection(hwnd_, previous_sel);
    }
    finish();
    return;
  }

  SendMessageW(hwnd_, LB_RESETCONTENT, 0, 0);
  for (auto const& text : desired) {
    if (SendMessageW(hwnd_, LB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(text.c_str())) < 0) {
      FatalWin32("LB_ADDSTRING Ui list", ERROR_NOT_ENOUGH_MEMORY);
    }
  }
  if (notify_list_selection_change) {
    ApplyPublishedListSelection(hwnd_, notify_list_selection_change,
                                container.operator->(), desired.size());
  } else if (previous_sel != LB_ERR && previous_sel >= 0 &&
             previous_sel < static_cast<LRESULT>(desired.size())) {
    RestoreListSelection(hwnd_, previous_sel);
  }
  finish();
}

void WinListContainerPresenter::OnModelChanged() { SyncFromMirror(); }

void WinListContainerPresenter::OnUnload() {
  Desktop()->UnregisterChildControl(hwnd_);
  accessible_name_.Clear(hwnd_);
  SetUserData(hwnd_, nullptr);
  RemoveWindowSubclass(hwnd_, ListSubclassProc, 1);
  if (DestroyWindow(hwnd_) == 0) {
    FatalWin32("DestroyWindow Ui list", GetLastError());
  }
  hwnd_ = nullptr;
  native_row_ids_.clear();
  restored_scroll_ = false;
  last_native_scroll_.reset();
}

WinDesktopWindowPresenter* WinDropDownPresenter::Desktop() const {
  return static_cast<WinDesktopWindowPresenter*>(window_presenter.operator->());
}

void WinDropDownPresenter::OnLoad() {
  auto* desktop = Desktop();
  hwnd_ = CreateWindowExW(
      0, L"COMBOBOX", nullptr,
      WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
      layout_x, layout_y, layout_width, layout_height, desktop->hwnd(),
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(control_id)),
      GetModuleHandleW(nullptr), nullptr);
  if (!hwnd_) FatalWin32("CreateWindowExW Ui dropdown", GetLastError());
  SetUserData(hwnd_, this);
  desktop->RegisterChildControl(hwnd_, control_id);
  OnModelChanged();
}

void WinDropDownPresenter::OnModelChanged() {
  // The native popup owns its provisional highlight until it closes.
  if (dropdown_open_ || SendMessageW(hwnd_, CB_GETDROPPEDSTATE, 0, 0)) return;

  auto labels = ResolveListRowPrimaryTexts(window_presenter->locale->language_index());
  if (labels != displayed_labels_) {
    SendMessageW(hwnd_, CB_RESETCONTENT, 0, 0);
    for (auto const& label : labels) {
      auto const text = Utf8ToWide(label);
      if (SendMessageW(hwnd_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str())) < 0)
        FatalWin32("CB_ADDSTRING Ui dropdown", ERROR_NOT_ENOUGH_MEMORY);
    }
    displayed_labels_ = std::move(labels);
    displayed_model_selection_ = -1;
    Desktop()->RefreshLayout();
  }

  auto const selection = container->PresentationSelectionIndex();
  if (selection != displayed_model_selection_) {
    if (SendMessageW(hwnd_, CB_GETCURSEL, 0, 0) != selection &&
        SendMessageW(hwnd_, CB_SETCURSEL, selection, 0) == CB_ERR && selection != -1)
      FatalWin32("CB_SETCURSEL Ui dropdown", ERROR_INVALID_DATA);
    displayed_model_selection_ = selection;
    submitted_selection_.reset();
  }
}

bool WinDropDownPresenter::OnCommand(std::uint32_t, std::uint16_t notification) {
  if (notification == CBN_DROPDOWN) {
    dropdown_open_ = true;
    dropdown_cancelled_ = false;
    return true;
  }
  if (notification == CBN_SELENDCANCEL) {
    dropdown_cancelled_ = true;
    return true;
  }
  if (notification == CBN_CLOSEUP) {
    dropdown_open_ = false;
    if (dropdown_cancelled_) {
      // Restore from the authoritative mirror even when its selection did not
      // change during the preview. Clock publications must not commit it.
      auto const selection = container->PresentationSelectionIndex();
      if (SendMessageW(hwnd_, CB_SETCURSEL, selection, 0) == CB_ERR && selection != -1)
        FatalWin32("CB_SETCURSEL cancelled Ui dropdown", ERROR_INVALID_DATA);
      dropdown_cancelled_ = false;
    }
    OnModelChanged();
    return true;
  }
  if (!notify_list_selection_change ||
      (notification != CBN_SELCHANGE && notification != CBN_SELENDOK)) return false;
  if (notification == CBN_SELCHANGE &&
      (dropdown_open_ || SendMessageW(hwnd_, CB_GETDROPPEDSTATE, 0, 0))) return true;
  auto const selection = SendMessageW(hwnd_, CB_GETCURSEL, 0, 0);
  // Windows may report SELCHANGE after SELENDOK/CLOSEUP. Submit once, while
  // preserving immediate closed-combo arrow/Home/End selection commands.
  if (selection != CB_ERR && submitted_selection_ != selection) {
    submitted_selection_ = static_cast<std::int32_t>(selection);
    SubmitListRowSelectionChangedFromUi(static_cast<std::size_t>(selection));
  }
  return true;
}

void WinDropDownPresenter::OnUnload() {
  Desktop()->UnregisterChildControl(hwnd_);
  SetUserData(hwnd_, nullptr);
  if (!DestroyWindow(hwnd_)) FatalWin32("DestroyWindow Ui dropdown", GetLastError());
  hwnd_ = nullptr;
  displayed_labels_.clear();
  displayed_model_selection_ = -1;
  submitted_selection_.reset();
  dropdown_open_ = false;
  dropdown_cancelled_ = false;
}

}  // namespace apptraverse::ui::windows
