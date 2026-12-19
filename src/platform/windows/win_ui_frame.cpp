#include "apptraverse/platform/windows/win_ui_frame.h"
#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/platform/windows/win32_fatal.h"

#include <algorithm>
#include <string_view>
#include <uxtheme.h>

namespace apptraverse::ui::windows {
namespace {

struct CompositedTextApi {
  HMODULE module{LoadWinSystemModule(L"uxtheme.dll")};
  decltype(&OpenThemeData) open{module ? reinterpret_cast<decltype(open)>(GetProcAddress(module, "OpenThemeData")) : nullptr};
  decltype(&DrawThemeTextEx) draw{module ? reinterpret_cast<decltype(draw)>(GetProcAddress(module, "DrawThemeTextEx")) : nullptr};
  decltype(&CloseThemeData) close{module ? reinterpret_cast<decltype(close)>(GetProcAddress(module, "CloseThemeData")) : nullptr};

  ~CompositedTextApi() { if (module) FreeLibrary(module); }
};

}  // namespace

bool TryDrawWinCompositedText(HWND window, HDC dc, RECT bounds,
                              std::wstring_view text, UINT format, COLORREF color) {
  static CompositedTextApi const api;
  if (!api.open || !api.draw || !api.close) return false;
  int const width = bounds.right - bounds.left;
  int const height = bounds.bottom - bounds.top;
  if (width <= 0 || height <= 0) return true;
  auto const theme = api.open(window, L"Static");
  if (!theme) return false;

  // DTT_COMPOSITED requires a top-down 32-bit bitmap. Transparent pixels keep
  // zero alpha while black text pixels carry the glyph's real coverage.
  HDC const buffer = CreateCompatibleDC(dc);
  BITMAPINFO bitmap{};
  bitmap.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB};
  void* pixels = nullptr;
  HBITMAP const image = buffer ? CreateDIBSection(buffer, &bitmap, DIB_RGB_COLORS,
                                                  &pixels, nullptr, 0) : nullptr;
  bool drawn = false;
  if (image) {
    auto const prior_image = SelectObject(buffer, image);
    auto const prior_font = SelectObject(buffer, GetCurrentObject(dc, OBJ_FONT));
    std::fill_n(static_cast<DWORD*>(pixels), static_cast<std::size_t>(width) * height, 0);
    RECT run{0, 0, width, height};
    DTTOPTS options{sizeof(options)};
    options.dwFlags = DTT_COMPOSITED | DTT_TEXTCOLOR;
    options.crText = color;
    drawn = (text.empty() || SUCCEEDED(api.draw(theme, buffer, 0, 0,
        text.data(), static_cast<int>(text.size()), format, &run, &options))) &&
        BitBlt(dc, bounds.left, bounds.top, width, height, buffer, 0, 0, SRCCOPY);
    if (prior_font) SelectObject(buffer, prior_font);
    if (prior_image) SelectObject(buffer, prior_image);
    DeleteObject(image);
  }
  if (buffer) DeleteDC(buffer);
  api.close(theme);
  return drawn;
}

bool SetNativeWindowTextIfChanged(HWND hwnd, std::wstring const& text) {
  SetLastError(ERROR_SUCCESS);
  int const length = GetWindowTextLengthW(hwnd);
  if (length == 0 && GetLastError() != ERROR_SUCCESS)
    FatalWin32("GetWindowTextLengthW native projection", GetLastError());
  std::wstring current(static_cast<std::size_t>(length) + 1, L'\0');
  int const copied = GetWindowTextW(hwnd, current.data(), length + 1);
  if (copied == 0 && length != 0)
    FatalWin32("GetWindowTextW native projection", GetLastError());
  current.resize(copied);
  if (current == text) return false;
  if (!SetWindowTextW(hwnd, text.c_str()))
    FatalWin32("SetWindowTextW native projection", GetLastError());
  return true;
}

void SetNativeControlStateIfChanged(HWND hwnd, bool enabled, bool visible) {
  if ((IsWindowEnabled(hwnd) != FALSE) != enabled) EnableWindow(hwnd, enabled);
  bool const currently_visible = (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_VISIBLE) != 0;
  if (currently_visible != visible) ShowWindow(hwnd, visible ? SW_SHOW : SW_HIDE);
}

bool SetNativeChildFrameIfChanged(HWND hwnd, int x, int y, int width, int height) {
  int native_x, native_y, native_width, native_height;
  ReadChildClientFrame(hwnd, native_x, native_y, native_width, native_height);
  // Win32 interprets a combo box's positioning height as the height with
  // its list open. The constraint solver measures only the closed control.
  wchar_t class_name[16]{};
  GetClassNameW(hwnd, class_name, 16);
  bool height_matches = native_height == height;
  if (std::wstring_view{class_name} == L"ComboBox" &&
      (GetWindowLongPtrW(hwnd, GWL_STYLE) & 3) != CBS_SIMPLE) {
    auto const row = SendMessageW(hwnd, CB_GETITEMHEIGHT, 0, 0);
    if (row > 0) {
      auto const count = std::clamp<LRESULT>(SendMessageW(hwnd, CB_GETCOUNT, 0, 0), 1, 8);
      height = std::max(height, native_height) + static_cast<int>(row * count) +
               2 * GetSystemMetrics(SM_CYEDGE);
      RECT dropped{};
      height_matches = SendMessageW(hwnd, CB_GETDROPPEDCONTROLRECT, 0,
                                    reinterpret_cast<LPARAM>(&dropped)) &&
                       dropped.bottom - dropped.top >= height;
      // The themed control normalizes the popup extent. Reapplying a
      // height-only projection while it owns capture dismisses the list.
      // Defer that extent adjustment until close when its anchor is stable.
      if (SendMessageW(hwnd, CB_GETDROPPEDSTATE, 0, 0)) height_matches = true;
    }
  }
  if (native_x == x && native_y == y && native_width == width && height_matches)
    return false;
  if (!SetWindowPos(hwnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE))
    FatalWin32("SetWindowPos native child projection", GetLastError());
  return true;
}

void ReadChildClientFrame(HWND hwnd, int& x, int& y, int& width, int& height) {
  RECT rect{};
  if (GetWindowRect(hwnd, &rect) == 0) {
    FatalWin32("GetWindowRect child layout", GetLastError());
  }
  width = rect.right - rect.left;
  height = rect.bottom - rect.top;
  POINT origin{rect.left, rect.top};
  SetLastError(0);
  if (MapWindowPoints(HWND_DESKTOP, GetParent(hwnd), &origin, 1) == 0 &&
      GetLastError() != ERROR_SUCCESS) {
    FatalWin32("MapWindowPoints child layout", GetLastError());
  }
  x = origin.x;
  y = origin.y;
}

DWORD WindowStyleForClientFrame() { return WS_OVERLAPPEDWINDOW; }

void ClientSizeToOuter(int client_width, int client_height, int& outer_width,
                       int& outer_height, bool has_menu) {
  RECT rect{0, 0, client_width, client_height};
  if (!AdjustWindowRectEx(&rect, WindowStyleForClientFrame(), has_menu, 0)) {
    FatalWin32("AdjustWindowRectEx client layout", GetLastError());
  }
  outer_width = rect.right - rect.left;
  outer_height = rect.bottom - rect.top;
}

void ReadModelFrameFromHwnd(HWND hwnd, int& x, int& y, int& client_width,
                            int& client_height) {
  RECT frame{};
  RECT client{};
  if (!GetWindowRect(hwnd, &frame)) {
    FatalWin32("GetWindowRect model frame", GetLastError());
  }
  if (!GetClientRect(hwnd, &client)) {
    FatalWin32("GetClientRect model frame", GetLastError());
  }
  x = frame.left;
  y = frame.top;
  client_width = client.right - client.left;
  client_height = client.bottom - client.top;
}

}  // namespace apptraverse::ui::windows
