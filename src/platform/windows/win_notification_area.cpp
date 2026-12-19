#include "apptraverse/platform/windows/win_notification_area.h"

#include <shellapi.h>

#include <algorithm>

namespace apptraverse::ui::windows {
namespace {

NOTIFYICONDATAW IconData(HWND owner, UINT identifier) {
  NOTIFYICONDATAW data{};
  data.cbSize = sizeof(data);
  data.hWnd = owner;
  data.uID = identifier;
  return data;
}

template <std::size_t size>
void CopyText(wchar_t (&destination)[size], std::wstring_view source) {
  auto const count = std::min(source.size(), size - 1);
  std::copy_n(source.begin(), count, destination);
  destination[count] = L'\0';
}

}  // namespace

bool WinNotificationArea::Install(HWND owner, UINT identifier, UINT callback, HICON icon,
                                  std::wstring_view tip) {
  owner_ = owner;
  identifier_ = identifier;
  auto data = IconData(owner_, identifier_);
  data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
  data.hIcon = icon;
  data.uCallbackMessage = callback;
  CopyText(data.szTip, tip);
  installed_ = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
  if (installed_) {
    data.uVersion = NOTIFYICON_VERSION_4;
    if (!Shell_NotifyIconW(NIM_SETVERSION, &data)) {
      Shell_NotifyIconW(NIM_DELETE, &data);
      installed_ = false;
    }
  }
  return installed_;
}

void WinNotificationArea::Remove() {
  if (installed_) {
    auto data = IconData(owner_, identifier_);
    Shell_NotifyIconW(NIM_DELETE, &data);
    installed_ = false;
  }
  owner_ = nullptr;
}

bool WinNotificationArea::Notify(std::wstring_view title, std::wstring_view message) const {
  if (!installed_) return false;
  auto data = IconData(owner_, identifier_);
  data.uFlags = NIF_INFO;
  data.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
  CopyText(data.szInfoTitle, title);
  CopyText(data.szInfo, message);
  return Shell_NotifyIconW(NIM_MODIFY, &data) != FALSE;
}

bool WinNotificationArea::SetTooltip(std::wstring_view text) const {
  if (!installed_) return false;
  auto data = IconData(owner_, identifier_);
  data.uFlags = NIF_TIP | NIF_SHOWTIP;
  CopyText(data.szTip, text);
  return Shell_NotifyIconW(NIM_MODIFY, &data) != FALSE;
}

UINT WinNotificationArea::ShowMenu(std::span<WinTrayMenuItem const> items, POINT origin) const {
  auto const menu = CreatePopupMenu();
  if (!menu) return 0;
  for (auto const& item : items) {
    auto const flags = item.label ? MF_STRING | (item.checked ? MF_CHECKED : MF_UNCHECKED) |
                                      (item.enabled ? MF_ENABLED : MF_GRAYED)
                                  : MF_SEPARATOR;
    if (!AppendMenuW(menu, flags, item.action, item.label)) {
      DestroyMenu(menu);
      return 0;
    }
  }
  SetForegroundWindow(owner_);
  auto const choice = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD,
                                     origin.x, origin.y, 0, owner_, nullptr);
  DestroyMenu(menu);
  PostMessageW(owner_, WM_NULL, 0, 0);
  return static_cast<UINT>(choice);
}

}  // namespace apptraverse::ui::windows
