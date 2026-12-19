#include "apptraverse/platform/windows/win_application_loading_window.h"

#include <utility>

#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_ui_environment.h"

namespace apptraverse {
namespace windows {

WinApplicationLoadingWindow::WinApplicationLoadingWindow(
    wchar_t const* class_name, wchar_t const* title, wchar_t const* message,
    int x, int y, int width, int height)
    : class_name_{class_name}, paint_text_{message} {
  ui::windows::EnsureWinProcessDpiAwareness();
  instance_ = GetModuleHandleW(nullptr);

  WNDCLASSW wc{};
  wc.lpfnWndProc = &WinApplicationLoadingWindow::WndProc;
  wc.hInstance = instance_;
  wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = class_name_.c_str();
  if (RegisterClassW(&wc) == 0) {
    FatalWin32("RegisterClassW WinApplicationLoadingWindow", GetLastError());
  }

  hwnd_ = CreateWindowExW(0, class_name_.c_str(), title,
                            WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, x, y,
                            width, height, nullptr, nullptr, instance_, this);
  if (hwnd_ == nullptr) {
    FatalWin32("CreateWindowExW WinApplicationLoadingWindow", GetLastError());
  }
}

WinApplicationLoadingWindow::~WinApplicationLoadingWindow() {
  Close();
  if (instance_ != nullptr) {
    if (UnregisterClassW(class_name_.c_str(), instance_) == 0) {
      FatalWin32("UnregisterClassW WinApplicationLoadingWindow", GetLastError());
    }
  }
}

void WinApplicationLoadingWindow::Close() {
  if (hwnd_ == nullptr) {
    return;
  }
  if (DestroyWindow(hwnd_) == 0) {
    FatalWin32("DestroyWindow WinApplicationLoadingWindow", GetLastError());
  }
  hwnd_ = nullptr;
}

void WinApplicationLoadingWindow::SetText(std::wstring title,
                                         std::wstring message) {
  paint_text_ = std::move(message);
  if (SetWindowTextW(hwnd_, title.c_str()) == 0) {
    FatalWin32("SetWindowTextW loading window", GetLastError());
  }
  if (RedrawWindow(hwnd_, nullptr, nullptr,
                   RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW) == 0) {
    FatalWin32("RedrawWindow loading window", GetLastError());
  }
}

bool WinApplicationLoadingWindow::is_open() const { return hwnd_ != nullptr; }

void WinApplicationLoadingWindow::SetEndSessionCallback(std::function<void()> callback) {
  on_end_session_ = std::move(callback);
}

HWND WinApplicationLoadingWindow::hwnd() const { return hwnd_; }

LRESULT CALLBACK WinApplicationLoadingWindow::WndProc(HWND hwnd, UINT msg,
                                                      WPARAM wparam,
                                                      LPARAM lparam) {
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
    SetLastError(ERROR_SUCCESS);
    if (SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                         reinterpret_cast<LONG_PTR>(cs->lpCreateParams)) == 0 &&
        GetLastError() != ERROR_SUCCESS) {
      FatalWin32("SetWindowLongPtrW loading window", GetLastError());
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
  }
  auto* self = reinterpret_cast<WinApplicationLoadingWindow*>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self == nullptr) {
    return DefWindowProcW(hwnd, msg, wparam, lparam);
  }
  return self->Handle(hwnd, msg, wparam, lparam);
}

LRESULT WinApplicationLoadingWindow::Handle(HWND hwnd, UINT msg, WPARAM wparam,
                                            LPARAM lparam) {
  if (msg == WM_QUERYENDSESSION) return TRUE;
  if (msg == WM_ENDSESSION) {
    if (wparam && on_end_session_) on_end_session_();
    return 0;
  }
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd, &ps);
    if (hdc == nullptr) {
      FatalWin32("BeginPaint loading window", GetLastError());
    }
    RECT client{};
    if (!GetClientRect(hwnd, &client)) {
      FatalWin32("GetClientRect loading window", GetLastError());
    }
    DrawTextW(hdc, paint_text_.c_str(), -1, &client,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    EndPaint(hwnd, &ps);
    return 0;
  }
  if (msg == WM_CLOSE) {
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace windows
}  // namespace apptraverse
