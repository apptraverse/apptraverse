#pragma once

#include <windows.h>

#include <span>
#include <string_view>

namespace apptraverse::ui::windows {

struct WinTrayMenuItem {
  UINT action;
  wchar_t const* label;
  bool checked{false};
  bool enabled{true};
};

// Owns an icon attached to a caller's HWND. Remove the icon before the HWND is
// destroyed. The caller routes actions to its model or application lifecycle.
class WinNotificationArea {
 public:
  bool Install(HWND owner, UINT identifier, UINT callback, HICON icon, std::wstring_view tip);
  void Remove();
  bool available() const { return installed_; }

  bool Notify(std::wstring_view title, std::wstring_view message) const;
  bool SetTooltip(std::wstring_view text) const;
  UINT ShowMenu(std::span<WinTrayMenuItem const> items, POINT origin) const;

 private:
  HWND owner_{};
  UINT identifier_{};
  bool installed_{};
};

}  // namespace apptraverse::ui::windows
