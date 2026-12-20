#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <oleacc.h>
#include <shellapi.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include "calendar_fixture_events.h"

namespace {

struct ChildProcess {
  PROCESS_INFORMATION info{};

  ~ChildProcess() {
    if (!info.hProcess) return;
    if (WaitForSingleObject(info.hProcess, 0) == WAIT_TIMEOUT) {
      TerminateProcess(info.hProcess, 1);
      WaitForSingleObject(info.hProcess, 3000);
    }
    CloseHandle(info.hThread);
    CloseHandle(info.hProcess);
  }

  bool Start(wchar_t const* executable, std::wstring_view profile = {}) {
    std::wstring arguments = L"\"";
    arguments += executable;
    arguments += L"\"";
    if (!profile.empty()) {
      arguments += L" --state-dir \"";
      arguments += profile;
      arguments += L'"';
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    return CreateProcessW(executable, arguments.data(), nullptr, nullptr, FALSE, 0,
                          nullptr, nullptr, &startup, &info) != FALSE;
  }

  template <class Predicate>
  bool Wait(Predicate ready) const {
    auto const deadline = GetTickCount64() + 5000;
    do {
      if (ready()) return true;
      if (WaitForSingleObject(info.hProcess, 25) != WAIT_TIMEOUT) return false;
    } while (GetTickCount64() < deadline);
    return false;
  }

  bool Stop(HWND main) const {
    auto const thread = GetWindowThreadProcessId(main, nullptr);
    DWORD result{};
    return PostThreadMessageW(thread, WM_QUIT, 0, 0) &&
           WaitForSingleObject(info.hProcess, 5000) == WAIT_OBJECT_0 &&
           GetExitCodeProcess(info.hProcess, &result) && result == 0;
  }
};

struct AppWindows {
  DWORD process;
  HWND main{};
  HWND widget{};
};

struct AlternateDisplay {
  HMONITOR current;
  HMONITOR other{};
  RECT work{};
};

BOOL CALLBACK FindAlternateDisplay(HMONITOR monitor, HDC, RECT*, LPARAM parameter) {
  auto& result = *reinterpret_cast<AlternateDisplay*>(parameter);
  MONITORINFO info{sizeof(info)};
  if (monitor == result.current || !GetMonitorInfoW(monitor, &info)) return TRUE;
  result.other = monitor;
  result.work = info.rcWork;
  return FALSE;
}

BOOL CALLBACK FindWindows(HWND window, LPARAM parameter) {
  auto& app = *reinterpret_cast<AppWindows*>(parameter);
  DWORD owner{};
  GetWindowThreadProcessId(window, &owner);
  if (owner != app.process) return TRUE;
  if (GetDlgItem(window, 105)) {
    app.main = window;
  } else if (GetDlgItem(window, 106)) {
    app.widget = window;
  }
  return !app.main || !app.widget;
}

bool Send(HWND window, UINT message, WPARAM value, LPARAM parameter, DWORD_PTR& result) {
  return window && SendMessageTimeoutW(window, message, value, parameter,
                                      SMTO_ABORTIFHUNG, 500, &result) != 0;
}

bool Click(HWND parent, unsigned control) {
  auto button = GetDlgItem(parent, control);
  DWORD_PTR result{};
  return button && IsWindowEnabled(button) &&
         Send(parent, WM_COMMAND, MAKEWPARAM(control, BN_CLICKED),
              reinterpret_cast<LPARAM>(button), result);
}

std::wstring AccessibleName(HWND control) {
  IAccessible* object{};
  if (!control || FAILED(AccessibleObjectFromWindow(control, OBJID_CLIENT,
      IID_IAccessible, reinterpret_cast<void**>(&object)))) return {};
  VARIANT self{};
  self.vt = VT_I4;
  self.lVal = CHILDID_SELF;
  BSTR name{};
  auto const status = object->get_accName(self, &name);
  std::wstring const value = SUCCEEDED(status) && name ? std::wstring{name, SysStringLen(name)} : std::wstring{};
  SysFreeString(name);
  object->Release();
  return value;
}

bool VerifyDropdownNames(ChildProcess const& child, HWND main) {
  if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return false;
  auto names_are = [&](std::array<wchar_t const*, 4> const& expected) {
    return child.Wait([&] {
      for (std::size_t i = 0; i < expected.size(); ++i) {
        if (AccessibleName(GetDlgItem(main, 108 + static_cast<int>(i))) != expected[i]) return false;
      }
      return true;
    });
  };
  auto select_language = [&](WPARAM row) {
    auto const combo = GetDlgItem(main, 108);
    DWORD_PTR result{};
    return Send(combo, CB_SETCURSEL, row, 0, result) && result == row &&
           Send(main, WM_COMMAND, MAKEWPARAM(108, CBN_SELENDOK), reinterpret_cast<LPARAM>(combo), result);
  };
  std::array<wchar_t const*, 4> const english{L"Language", L"Theme", L"Horizon", L"Events"};
  std::array<wchar_t const*, 4> const russian{L"Язык", L"Тема", L"Период", L"События"};
  bool const passed = names_are(english) && select_language(1) && names_are(russian) &&
                      select_language(0) && names_are(english);
  CoUninitialize();
  return passed;
}

bool RowCount(HWND parent, unsigned expected) {
  DWORD_PTR count{};
  return Send(GetDlgItem(parent, 105), LB_GETCOUNT, 0, 0, count) && count == expected;
}

bool VerifyWidget(HWND widget) {
  std::array<wchar_t, 512> text{};
  DWORD_PTR length{};
  return Send(GetDlgItem(widget, 107), WM_GETTEXT, text.size(),
              reinterpret_cast<LPARAM>(text.data()), length) &&
         std::wstring_view{text.data()}.find(L"Team sync") != std::wstring_view::npos &&
         std::wstring_view{text.data()}.ends_with(L"End of meeting title.");
}

int WidgetDpi(HWND widget) {
  // Test and fixture use the same per-monitor DPI context.
  using GetDpiForWindow = UINT(WINAPI*)(HWND);
  static auto const get_dpi = reinterpret_cast<GetDpiForWindow>(GetProcAddress(
      GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
  if (get_dpi) return static_cast<int>(get_dpi(widget));
  if (auto const dc = GetDC(widget)) {
    int const dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(widget, dc);
    return dpi;
  }
  return 96;
}

bool ReadFittedWidget(HWND widget, RECT& bounds, LONG& label_height) {
  RECT label{}, client{};
  MONITORINFO monitor{sizeof(monitor)};
  if (!GetWindowRect(widget, &bounds) || !GetWindowRect(GetDlgItem(widget, 107), &label) ||
      !GetClientRect(widget, &client) ||
      !GetMonitorInfoW(MonitorFromWindow(widget, MONITOR_DEFAULTTONEAREST), &monitor)) return false;
  int const dpi = WidgetDpi(widget);
  auto const& work = monitor.rcWork;
  label_height = label.bottom - label.top;
  return label_height > 0 && client.right <= MulDiv(420, dpi, 96) + 1 &&
         bounds.left >= work.left && bounds.top >= work.top && bounds.right <= work.right &&
         bounds.bottom <= work.bottom && label.left >= bounds.left && label.right <= bounds.right &&
         label.top >= bounds.top && label.bottom <= bounds.bottom;
}

bool VerifyWidgetDrag(ChildProcess const& child, HWND widget) {
  MONITORINFO origin{sizeof(origin)};
  AlternateDisplay alternate{MonitorFromWindow(widget, MONITOR_DEFAULTTONEAREST)};
  EnumDisplayMonitors(nullptr, nullptr, FindAlternateDisplay, reinterpret_cast<LPARAM>(&alternate));
  if (!alternate.other) {
    std::puts("Cross-monitor widget drag skipped: one display");
    return true;
  }
  if (!GetMonitorInfoW(alternate.current, &origin)) return false;
  auto const clock = GetDlgItem(widget, 106);
  auto const has_bars = [&] {
    return (GetWindowLongPtrW(widget, GWL_STYLE) & (WS_HSCROLL | WS_VSCROLL)) != 0;
  };
  auto drag = [&](HMONITOR target, RECT const& work) {
    DWORD_PTR result{};
    if (has_bars() || !Send(widget, WM_ENTERSIZEMOVE, 0, 0, result)) return false;
    RECT temporary{};
    bool appeared = false;
    bool const moved = SetWindowPos(widget, nullptr, work.left + 64, work.top + 48, 0, 0,
                                    SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) &&
        MonitorFromWindow(widget, MONITOR_DEFAULTTONEAREST) == target &&
        GetWindowRect(widget, &temporary);
    // Exercise layout with a provisional viewport too short for the long
    // meeting title, as can occur after Windows scales the frame mid-drag.
    auto const short_height = MulDiv(105, WidgetDpi(widget), 96);
    std::array<wchar_t, 16> before{}, now{};
    bool const stable = moved &&
        SetWindowPos(widget, nullptr, 0, 0, temporary.right - temporary.left, short_height,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) &&
        Send(clock, WM_GETTEXT, before.size(), reinterpret_cast<LPARAM>(before.data()), result) &&
        child.Wait([&] {
          appeared = appeared || has_bars();
          return Send(clock, WM_GETTEXT, now.size(), reinterpret_cast<LPARAM>(now.data()), result) &&
                 now != before;
        });
    bool const released = Send(widget, WM_EXITSIZEMOVE, 0, 0, result);
    return stable && released && !appeared && child.Wait([&] {
      RECT fitted{};
      LONG label_height{};
      return !has_bars() && ReadFittedWidget(widget, fitted, label_height) &&
             fitted.bottom - fitted.top > short_height &&
             MonitorFromWindow(widget, MONITOR_DEFAULTTONEAREST) == target;
    });
  };
  int const before = WidgetDpi(widget);
  if (!drag(alternate.other, alternate.work)) return false;
  int const across = WidgetDpi(widget);
  if (!drag(alternate.current, origin.rcWork)) return false;
  std::printf("Widget drag exercised %d -> %d -> %d DPI\n", before, across, WidgetDpi(widget));
  return WidgetDpi(widget) == before;
}

bool PositionWidgetInsideWorkArea(HWND widget, RECT& work) {
  MONITORINFO monitor{sizeof(monitor)};
  DWORD_PTR result{};
  if (!GetMonitorInfoW(MonitorFromWindow(widget, MONITOR_DEFAULTTONEAREST), &monitor)) return false;
  work = monitor.rcWork;
  return Send(widget, WM_ENTERSIZEMOVE, 0, 0, result) &&
         SetWindowPos(widget, nullptr, work.left + 24, work.top + 24, 0, 0,
                      SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) &&
         Send(widget, WM_EXITSIZEMOVE, 0, 0, result);
}

bool VerifyDropdown(ChildProcess const& child, AppWindows const& app, unsigned id) {
  auto const combo = GetDlgItem(app.main, id);
  DWORD_PTR result{}, item_height{}, count{}, selected{};
  POINT previous_cursor{};
  if (!GetCursorPos(&previous_cursor)) return false;
  struct RestoreCursor {
    POINT previous;
    ~RestoreCursor() { SetCursorPos(previous.x, previous.y); }
  } restore_cursor{previous_cursor};
  auto open_dropdown = [&] {
    auto const thread = GetWindowThreadProcessId(combo, nullptr);
    if (!AttachThreadInput(GetCurrentThreadId(), thread, TRUE)) return false;
    SetForegroundWindow(app.main);
    SetFocus(combo);
    bool const focused = GetFocus() == combo;
    AttachThreadInput(GetCurrentThreadId(), thread, FALSE);
    if (!focused || WaitForInputIdle(child.info.hProcess, 1000) != 0) return false;
    std::array<INPUT, 2> keys{};
    for (auto& key : keys) { key.type = INPUT_KEYBOARD; key.ki.wVk = VK_F4; }
    keys[1].ki.dwFlags = KEYEVENTF_KEYUP;
    if (SendInput(static_cast<UINT>(keys.size()), keys.data(), sizeof(INPUT)) != keys.size()) return false;
    if (WaitForInputIdle(child.info.hProcess, 1000) != 0) return false;
    return child.Wait([&] {
          DWORD_PTR dropped{};
          return Send(combo, CB_GETDROPPEDSTATE, 0, 0, dropped) && dropped;
        });
  };
  auto const started = GetTickCount64();
  auto fail_phase = [&](char const* phase) {
    DWORD_PTR current{}, dropped{};
    bool const current_read = Send(combo, CB_GETCURSEL, 0, 0, current);
    bool const dropped_read = Send(combo, CB_GETDROPPEDSTATE, 0, 0, dropped);
    DWORD exit_code{};
    bool const exit_read = GetExitCodeProcess(child.info.hProcess, &exit_code) != FALSE;
    std::fprintf(stderr,
        "Dropdown %u failed phase=%s after %llu ms, initial=%zu current=%zu (read=%d), "
        "dropped=%zu (read=%d), count=%zu height=%zu process_exit=%lu (read=%d)\n",
        id, phase, GetTickCount64() - started, selected, current, current_read,
        dropped, dropped_read, count, item_height, exit_code, exit_read);
    return false;
  };
  if (!Send(combo, CB_GETITEMHEIGHT, 0, 0, item_height) ||
      !Send(combo, CB_GETCOUNT, 0, 0, count) || count < 2 ||
      !Send(combo, CB_GETCURSEL, 0, 0, selected) || selected >= count ||
      !open_dropdown()) return fail_phase("open and read sizing");
  COMBOBOXINFO info{sizeof(info)};
  RECT popup{};
  if (!GetComboBoxInfo(combo, &info) || !IsWindowVisible(info.hwndList) ||
      !GetClientRect(info.hwndList, &popup) ||
      popup.bottom - popup.top < static_cast<LONG>(item_height * count)) return fail_phase("popup bounds");

  auto const hovered = (selected + 1) % count;
  auto place_pointer = [&](DWORD_PTR row) {
    RECT bounds{};
    if (!Send(info.hwndList, LB_GETITEMRECT, row, reinterpret_cast<LPARAM>(&bounds), result) ||
        result == static_cast<DWORD_PTR>(LB_ERR)) return false;
    POINT position{(bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2};
    auto const local = MAKELPARAM(position.x, position.y);
    return ClientToScreen(info.hwndList, &position) && SetCursorPos(position.x, position.y) &&
           Send(info.hwndList, WM_MOUSEMOVE, 0, local, result);
  };
  DWORD_PTR highlighted{};
  if (!place_pointer(hovered) ||
      !child.Wait([&] {
        return IsWindowVisible(info.hwndList) &&
               Send(info.hwndList, LB_GETCURSEL, 0, 0, highlighted) && highlighted == hovered;
      })) {
    std::fprintf(stderr, "Dropdown %u did not highlight row %zu on hover (got %zu)\n",
                 id, hovered, highlighted);
    return fail_phase("mouse hover");
  }

  auto const clock = GetDlgItem(app.widget, 106);
  std::array<wchar_t, 16> before{}, after{};
  if (!Send(clock, WM_GETTEXT, before.size(), reinterpret_cast<LPARAM>(before.data()), result) ||
      !child.Wait([&] {
        return Send(clock, WM_GETTEXT, after.size(), reinterpret_cast<LPARAM>(after.data()), result) &&
               before != after;
      })) return fail_phase("clock tick during hover");
  if (!Send(info.hwndList, LB_GETCURSEL, 0, 0, highlighted) || highlighted != hovered) {
    std::fprintf(stderr, "Dropdown %u reset its highlight after the clock tick\n", id);
    return fail_phase("hover after clock tick");
  }
  auto next_tick = [&] {
    if (!Send(clock, WM_GETTEXT, before.size(), reinterpret_cast<LPARAM>(before.data()), result)) return false;
    return child.Wait([&] {
      return Send(clock, WM_GETTEXT, after.size(), reinterpret_cast<LPARAM>(after.data()), result) &&
             before != after;
    });
  };
  auto selected_is = [&](DWORD_PTR expected) {
    return Send(combo, CB_GETCURSEL, 0, 0, result) && result == expected;
  };
  if (!Send(combo, WM_KEYDOWN, VK_ESCAPE, 0, result) ||
      IsWindowVisible(info.hwndList) || !selected_is(selected)) return fail_phase("hover Escape");

  // Unlike mouse hover, native arrow preview emits CBN_SELCHANGE. It must
  // survive unrelated publications, then disappear on Esc without a model Event.
  auto const target = selected + 1 < count ? selected + 1 : selected - 1;
  auto const direction = target > selected ? VK_DOWN : VK_UP;
  if (!open_dropdown() ||
      !Send(combo, WM_KEYDOWN, direction, 0, result) || !selected_is(target) ||
      !next_tick() || !selected_is(target) ||
      !Send(combo, WM_KEYDOWN, VK_ESCAPE, 0, result) ||
      IsWindowVisible(info.hwndList) || !next_tick() || !selected_is(selected)) return fail_phase("arrow preview and Escape");

  // Enter must commit the exact same preview, and a native mouse choice must
  // commit too. Wait for model publications after each to detect lost commands.
  if (!open_dropdown() ||
      !Send(combo, WM_KEYDOWN, direction, 0, result) || !selected_is(target) ||
      !Send(combo, WM_KEYDOWN, VK_RETURN, 0, result) ||
      IsWindowVisible(info.hwndList) || !next_tick() || !selected_is(target) ||
      !open_dropdown() ||
      !GetComboBoxInfo(combo, &info) || !GetClientRect(info.hwndList, &popup) ||
      !Send(combo, CB_GETITEMHEIGHT, 0, 0, item_height)) return fail_phase("Enter commit and mouse popup");
  if (!place_pointer(selected) ||
      !child.Wait([&] {
        return IsWindowVisible(info.hwndList) &&
               Send(info.hwndList, LB_GETCURSEL, 0, 0, highlighted) && highlighted == selected;
      }))
    return fail_phase("mouse positioning");
  // Native combo popups consult pointer/capture state while completing a
  // selection. Send real button input with the pointer over the measured row.
  std::array<INPUT, 2> buttons{};
  for (auto& button : buttons) button.type = INPUT_MOUSE;
  buttons[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
  buttons[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
  if (SendInput(static_cast<UINT>(buttons.size()), buttons.data(), sizeof(INPUT)) != buttons.size() ||
      !child.Wait([&] { return !IsWindowVisible(info.hwndList); }) ||
      !next_tick() || !selected_is(selected)) return fail_phase("mouse commit");

  // A clock publication can have been queued before the selection command.
  // Wait for the native projection to settle, then verify that another clock
  // publication preserves the committed choice before reversing direction.
  auto committed_selection = [&](DWORD_PTR expected) {
    return next_tick() && child.Wait([&] { return selected_is(expected); }) &&
           next_tick() && child.Wait([&] { return selected_is(expected); });
  };
  if (!Send(combo, WM_KEYDOWN, direction, 0, result) || !committed_selection(target))
    return fail_phase("closed arrow forward commit");
  if (!Send(combo, WM_KEYDOWN, direction == VK_DOWN ? VK_UP : VK_DOWN, 0, result) ||
      !committed_selection(selected))
    return fail_phase("closed arrow reverse commit");
  return true;
}

bool VerifyClock(ChildProcess const& child, HWND widget) {
  auto const clock = GetDlgItem(widget, 106);
  DWORD_PTR large{}, normal{};
  if (!Send(clock, WM_GETFONT, 0, 0, large) ||
      !Send(GetDlgItem(widget, 107), WM_GETFONT, 0, 0, normal) ||
      !large || large == normal) return false;
  bool colon = false, blank = false;
  return child.Wait([&] {
    wchar_t text[16]{};
    DWORD_PTR length{};
    if (Send(clock, WM_GETTEXT, 16, reinterpret_cast<LPARAM>(text), length) && length == 5) {
      colon = colon || text[2] == L':';
      blank = blank || text[2] == L'\u2008';
    }
    return colon && blank;
  });
}

int Fail(char const* reason) {
  std::fprintf(stderr, "%s\n", reason);
  return 1;
}

bool WaitForDemo(ChildProcess const& child, AppWindows& app) {
  // Initial Debug graph preparation can compete with compiler/linker work.
  // Give startup its own budget without extending ordinary action deadlines.
  constexpr ULONGLONG startup_budget_ms = 15000;
  auto const started = GetTickCount64();
  DWORD_PTR rows{static_cast<DWORD_PTR>(LB_ERR)};
  bool rows_read = false;
  bool widget_ready = false;
  do {
    app.main = nullptr;
    app.widget = nullptr;
    EnumWindows(FindWindows, reinterpret_cast<LPARAM>(&app));
    rows_read = Send(GetDlgItem(app.main, 105), LB_GETCOUNT, 0, 0, rows);
    widget_ready = app.widget && VerifyWidget(app.widget);
    if (app.main && app.widget && rows_read &&
        rows == apptraverse::example::calendar::kFixtureEventCount && widget_ready) return true;
    if (WaitForSingleObject(child.info.hProcess, 25) != WAIT_TIMEOUT) break;
  } while (GetTickCount64() - started < startup_budget_ms);

  auto const process_wait = WaitForSingleObject(child.info.hProcess, 0);
  DWORD exit_code{};
  bool const exit_read = GetExitCodeProcess(child.info.hProcess, &exit_code) != FALSE;
  char const* const process_state = process_wait == WAIT_OBJECT_0 ? "exited" :
      process_wait == WAIT_TIMEOUT ? "running" : "wait failed";
  std::fprintf(stderr,
      "Calendar startup failed after %llu ms: process=%s exit_code=%lu (read=%d), "
      "main=%p widget=%p rows=%lld/%zu (read=%d) widget_content_ready=%d\n",
      GetTickCount64() - started, process_state, exit_code, exit_read,
      static_cast<void*>(app.main), static_cast<void*>(app.widget),
      static_cast<long long>(rows), apptraverse::example::calendar::kFixtureEventCount,
      rows_read, widget_ready);
  return false;
}

struct DeviceProfile {
  std::wstring path;
  ~DeviceProfile() {
    if (path.empty()) return;
    DeleteFileW((path + L"\\user.bin").c_str());
    DeleteFileW((path + L"\\offline.marker").c_str());
    DeleteFileW((path + L"\\offline.marker.reorder").c_str());
    DeleteFileW((path + L"\\local\\user.bin").c_str());
    RemoveDirectoryW((path + L"\\local").c_str());
    RemoveDirectoryW(path.c_str());
  }

  bool Create() {
    std::array<wchar_t, MAX_PATH> directory{}, name{};
    auto const length = GetTempPathW(static_cast<DWORD>(directory.size()), directory.data());
    if (!length || length >= directory.size() ||
        !GetTempFileNameW(directory.data(), L"atc", 0, name.data())) return false;
    if (!DeleteFileW(name.data()) || !CreateDirectoryW(name.data(), nullptr)) return false;
    path = name.data();
    return true;
  }
};

bool ReadLocalFile(DeviceProfile const& profile, std::vector<BYTE>& bytes) {
  HANDLE const file = CreateFileW((profile.path + L"\\local\\user.bin").c_str(),
      GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  LARGE_INTEGER size{};
  bool ok = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= 32 * 1024 * 1024;
  if (ok) {
    bytes.resize(static_cast<std::size_t>(size.QuadPart));
    DWORD read{};
    ok = ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr) &&
         read == bytes.size();
  }
  CloseHandle(file);
  return ok;
}

bool EndFixtureSession(ChildProcess const& child, HWND target,
                       DeviceProfile const& profile, std::vector<BYTE>& saved) {
  DWORD owner{};
  GetWindowThreadProcessId(target, &owner);
  DWORD_PTR result{};
  // Never broadcast or use a system-session API: only this isolated child gets
  // the simulated lifecycle message. Inspect disk before waiting for its exit.
  if (owner != child.info.dwProcessId ||
      !SendMessageTimeoutW(target, WM_ENDSESSION, TRUE, ENDSESSION_LOGOFF,
                           SMTO_BLOCK | SMTO_ABORTIFHUNG, 5000, &result) ||
      !ReadLocalFile(profile, saved)) return false;
  DWORD exit{};
  return WaitForSingleObject(child.info.hProcess, 5000) == WAIT_OBJECT_0 &&
         GetExitCodeProcess(child.info.hProcess, &exit) && exit == 0;
}

int VerifyOfflineRestore(wchar_t const* executable) {
  DeviceProfile profile;
  if (!profile.Create()) return Fail("Could not create an isolated offline profile");
  auto const marker = profile.path + L"\\offline.marker";
  wchar_t* previous_value{};
  std::size_t previous_length{};
  if (_wdupenv_s(&previous_value, &previous_length,
                  L"APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE")) return Fail("Could not read fixture environment");
  struct RestoreEnvironment {
    wchar_t* value;
    ~RestoreEnvironment() {
      _wputenv_s(L"APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE", value ? value : L"");
      std::free(value);
    }
  } restore{previous_value};
  if (_wputenv_s(L"APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE", marker.c_str()))
    return Fail("Could not set fixture environment");
  {
    std::ofstream reorder{std::filesystem::path{marker + L".reorder"}};
    if (!(reorder << std::time(nullptr))) return Fail("Could not create the fixture's shared time marker");
  }
  auto status_contains = [](HWND main, std::wstring_view expected) {
    std::array<wchar_t, 1024> text{};
    DWORD_PTR length{};
    return Send(GetDlgItem(main, 101), WM_GETTEXT, text.size(),
                reinterpret_cast<LPARAM>(text.data()), length) &&
           std::wstring_view{text.data()}.find(expected) != std::wstring_view::npos;
  };
  constexpr unsigned old_top = 4;
  constexpr unsigned new_top = 3;
  auto read_rows = [](HWND main) {
    auto const list = GetDlgItem(main, 105);
    std::vector<std::wstring> rows;
    for (std::size_t i = 0; i < apptraverse::example::calendar::kFixtureEventCount; ++i) {
      std::array<wchar_t, 2048> row{};
      DWORD_PTR length{}, copied{};
      if (!Send(list, LB_GETTEXTLEN, i, 0, length) || length == 0 || length >= row.size() ||
          !Send(list, LB_GETTEXT, i, reinterpret_cast<LPARAM>(row.data()), copied) ||
          copied != length) return std::vector<std::wstring>{};
      rows.emplace_back(row.data(), length);
    }
    return rows;
  };
  DWORD_PTR top{static_cast<DWORD_PTR>(LB_ERR)};
  auto read_top = [&](HWND main) {
    return Send(GetDlgItem(main, 105), LB_GETTOPINDEX, 0, 0, top);
  };
  std::vector<std::wstring> initial_rows;
  {
    ChildProcess online;
    if (!online.Start(executable, profile.path)) return Fail("Could not start online USER producer");
    AppWindows app{online.info.dwProcessId};
    if (!WaitForDemo(online, app)) return Fail("Online producer did not receive fixture events");
    initial_rows = read_rows(app.main);
    if (initial_rows.empty() || initial_rows[new_top] != initial_rows[old_top])
      return Fail("Fixture did not present two identical adjacent meeting labels");
    DWORD_PTR result{};
    if (!Send(GetDlgItem(app.main, 105), LB_SETTOPINDEX, old_top, 0, result) ||
        !read_top(app.main) || top != old_top || !online.Stop(app.main))
      return Fail("Could not scroll the native list to index 4 and persist it");
  }
  WIN32_FILE_ATTRIBUTE_DATA file{};
  if (!GetFileAttributesExW((profile.path + L"\\user.bin").c_str(), GetFileExInfoStandard, &file) ||
      (file.nFileSizeHigh == 0 && file.nFileSizeLow == 0)) return Fail("Native USER file is missing");
  {
    std::ofstream offline{std::filesystem::path{marker}};
    if (!offline) return Fail("Could not create offline fixture marker");
  }
  ChildProcess offline;
  if (!offline.Start(executable, profile.path)) return Fail("Could not start offline USER consumer");
  AppWindows app{offline.info.dwProcessId};
  if (!WaitForDemo(offline, app) ||
      !offline.Wait([&] { return status_contains(app.main, L"Offline") &&
          status_contains(app.main, L"Last synced") && read_top(app.main) && top == old_top; }) ||
      read_rows(app.main) != initial_rows)
    return Fail("Offline startup did not restore the saved rows and native top index 4");
  if (!VerifyClock(offline, app.widget)) return Fail("Offline widget clock stopped");
  if (!DeleteFileW(marker.c_str()) || !Click(app.main, 103) ||
      !offline.Wait([&] { return status_contains(app.main, L"Google Calendar connected") &&
          read_top(app.main) && top == new_top; })) {
    std::fprintf(stderr, "Native top index after Refresh: %lld\n", static_cast<long long>(top));
    return Fail("Refresh did not move the native viewport back to index 3");
  }
  if (!RowCount(app.main, apptraverse::example::calendar::kFixtureEventCount) ||
      read_rows(app.main) != initial_rows)
    return Fail("Refresh changed the native row labels or their order");
  if (!offline.Stop(app.main)) return Fail("Could not exit recovered calendar");
  std::printf("Native offline restore and Refresh passed: LB_GETTOPINDEX 4 -> 3, identical row labels\n");
  return 0;
}

int VerifyDeviceRestore(wchar_t const* executable) {
  DeviceProfile profile;
  if (!profile.Create()) return Fail("Could not create an isolated LOCAL profile");
  RECT moved{}, widget_moved{};
  HMONITOR saved_main_monitor{}, saved_widget_monitor{};
  std::vector<BYTE> initial_save;
  auto same_frame = [](RECT const& first, RECT const& second) {
    // The storage uses integer DIPs, so converting back at non-integral scale
    // can legitimately round width or height by one physical pixel.
    return std::abs(first.left - second.left) <= 1 && std::abs(first.top - second.top) <= 1 &&
           std::abs(first.right - second.right) <= 1 && std::abs(first.bottom - second.bottom) <= 1;
  };
  auto same_position = [](RECT const& first, RECT const& second) {
    return std::abs(first.left - second.left) <= 1 && std::abs(first.top - second.top) <= 1;
  };
  auto choose = [](HWND main, unsigned id, unsigned row) {
    DWORD_PTR result{}, count{};
    auto const combo = GetDlgItem(main, id);
    if (!Send(combo, CB_GETCOUNT, 0, 0, count) || count < 2 || row >= count) return false;
    // Move next to the target without notifying, then use a native keyboard
    // selection so Windows emits the notification independent of popup geometry.
    auto const adjacent = row ? row - 1 : 1;
    return Send(combo, CB_SETCURSEL, adjacent, 0, result) && result == adjacent &&
           Send(combo, WM_KEYDOWN, row ? VK_DOWN : VK_UP, 0, result) &&
           Send(combo, CB_GETCURSEL, 0, 0, result) && result == row;
  };
  auto verify = [](AppWindows const& app, bool report = false) {
    wchar_t title[64]{};
    GetWindowTextW(app.main, title, 64);
    DWORD_PTR language{}, theme{}, horizon{}, period{}, scroll{};
    bool const read = Send(GetDlgItem(app.main, 108), CB_GETCURSEL, 0, 0, language) &&
                      Send(GetDlgItem(app.main, 109), CB_GETCURSEL, 0, 0, theme) &&
                      Send(GetDlgItem(app.main, 110), CB_GETCURSEL, 0, 0, horizon) &&
                      Send(GetDlgItem(app.main, 111), CB_GETCURSEL, 0, 0, period) &&
                      Send(GetDlgItem(app.main, 105), LB_GETTOPINDEX, 0, 0, scroll);
    bool const pinned = (GetWindowLongPtrW(app.widget, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    if (report) {
      std::fprintf(stderr, "read=%d language=%zu theme=%zu horizon=%zu period=%zu scroll=%zu pinned=%d\n",
                   read, language, theme, horizon, period, scroll, pinned);
    }
    return read && std::wstring_view{title} == L"Календарь Google" &&
           language == 1 && theme == 3 && horizon == 3 && period == 1 && scroll == 4 && pinned;
  };
  auto move = [](HWND window, int dx, int dy, RECT& target, bool resize) {
    RECT before{};
    DWORD_PTR result{};
    return GetWindowRect(window, &before) &&
           Send(window, WM_ENTERSIZEMOVE, 0, 0, result) &&
           SetWindowPos(window, nullptr, before.left + dx, before.top + dy,
                        before.right - before.left + 32, before.bottom - before.top + 24,
                        SWP_NOZORDER | SWP_NOACTIVATE | (resize ? 0 : SWP_NOSIZE)) &&
           Send(window, WM_EXITSIZEMOVE, 0, 0, result) && GetWindowRect(window, &target) &&
           (before.left != target.left || before.top != target.top);
  };
  {
    ChildProcess child;
    if (!child.Start(executable, profile.path)) return Fail("Could not launch LOCAL producer");
    AppWindows app{child.info.dwProcessId};
    DWORD_PTR result{};
    if (!WaitForDemo(child, app) || !move(app.main, 64, 48, moved, true)) {
      return Fail("Could not change the main window placement");
    }
    for (HWND const target : {app.main, app.widget}) {
      if (!Send(target, WM_QUERYENDSESSION, 0, ENDSESSION_LOGOFF, result) || result != TRUE ||
          !Send(target, WM_ENDSESSION, FALSE, ENDSESSION_LOGOFF, result) ||
          WaitForSingleObject(child.info.hProcess, 0) != WAIT_TIMEOUT ||
          GetFileAttributesW((profile.path + L"\\local\\user.bin").c_str()) != INVALID_FILE_ATTRIBUTES ||
          GetFileAttributesW((profile.path + L"\\user.bin").c_str()) != INVALID_FILE_ATTRIBUTES) {
        return Fail("A cancelled native session stopped or persisted the calendar");
      }
    }
    AlternateDisplay alternate{MonitorFromWindow(app.main, MONITOR_DEFAULTTONEAREST)};
    EnumDisplayMonitors(nullptr, nullptr, FindAlternateDisplay, reinterpret_cast<LPARAM>(&alternate));
    RECT widget_start{};
    GetWindowRect(app.widget, &widget_start);
    auto const dx = alternate.other ? alternate.work.left + 64 - widget_start.left : -40;
    auto const dy = alternate.other ? alternate.work.top + 48 - widget_start.top : 30;
    if (!move(app.widget, dx, dy, widget_moved, false) ||
        (alternate.other && MonitorFromWindow(app.widget, MONITOR_DEFAULTTONEAREST) != alternate.other)) {
      return Fail("Could not change the widget placement");
    }
    if (!choose(app.main, 108, 1) || !child.Wait([&] {
          wchar_t title[64]{};
          GetWindowTextW(app.main, title, 64);
          return std::wstring_view{title} == L"Календарь Google";
        })) {
      return Fail("Could not select the language from its native dropdown");
    }
    // Wait for the theme publication to reach the native controls.
    auto const horizon_combo = GetDlgItem(app.main, 110);
    DWORD_PTR old_font{};
    if (!Send(horizon_combo, WM_GETFONT, 0, 0, old_font) || !choose(app.main, 109, 3) ||
        !child.Wait([&] {
          return Send(horizon_combo, WM_GETFONT, 0, 0, result) && result != old_font;
        })) {
      return Fail("Could not apply the theme selected in its native dropdown");
    }
    if (!choose(app.main, 110, 3)) {
      return Fail("Could not select the horizon from its native dropdown");
    }
    if (!choose(app.main, 111, 0) || !child.Wait([&] {
          return Send(GetDlgItem(app.main, 105), LB_GETCOUNT, 0, 0, result) &&
                 result > 0 && result < apptraverse::example::calendar::kFixtureEventCount &&
                 VerifyWidget(app.widget);
        })) {
      return Fail("The main period did not filter events independently of the widget");
    }
    if (!choose(app.main, 111, 1) || !child.Wait([&] {
          return RowCount(app.main, apptraverse::example::calendar::kFixtureEventCount);
        })) {
      return Fail("Could not extend the main calendar period before setting scroll");
    }
    if (!Send(GetDlgItem(app.main, 105), LB_SETTOPINDEX, 4, 0, result) ||
        !Send(app.main, WM_COMMAND, 5, 0, result) ||
        !child.Wait([&]{ return verify(app); })) {
      verify(app, true);
      return Fail("Could not update and save calendar settings and both windows");
    }
    saved_main_monitor = MonitorFromWindow(app.main, MONITOR_DEFAULTTONEAREST);
    saved_widget_monitor = MonitorFromWindow(app.widget, MONITOR_DEFAULTTONEAREST);
    for (unsigned const id : {108u, 109u, 110u, 111u}) {
      auto const combo = GetDlgItem(app.main, id);
      DWORD_PTR selection{}, count{};
      if (!Send(combo, CB_GETCURSEL, 0, 0, selection) ||
          !Send(combo, CB_GETCOUNT, 0, 0, count) || count < 2 ||
          !Send(combo, CB_SHOWDROPDOWN, TRUE, 0, result) ||
          !Send(combo, WM_KEYDOWN, selection + 1 < count ? VK_DOWN : VK_UP, 0, result) ||
          !Send(combo, WM_KEYDOWN, VK_ESCAPE, 0, result)) {
        return Fail("Could not cancel native setting previews before persistence");
      }
    }
    // Do not wait for a publication after this accepted native placement Event.
    // End-session must drain it and persist before SendMessage returns.
    if (!move(app.main, 16, 12, moved, false) ||
        !EndFixtureSession(child, app.main, profile, initial_save)) {
      return Fail("Main-window end-session did not synchronously save pending LOCAL state");
    }
  }
  std::printf("Distinct monitors exercised: %s\n", saved_main_monitor != saved_widget_monitor ? "yes" : "no");
  for (auto const* suffix : {L"\\local\\user.bin", L"\\user.bin"}) {
    WIN32_FILE_ATTRIBUTE_DATA file{};
    if (!GetFileAttributesExW((profile.path + suffix).c_str(), GetFileExInfoStandard, &file) ||
        (file.nFileSizeHigh == 0 && file.nFileSizeLow == 0))
      return Fail("Expected separate nonempty native USER and LOCAL files");
  }
  ChildProcess child;
  if (!child.Start(executable, profile.path)) return Fail("Could not launch LOCAL consumer");
  AppWindows app{child.info.dwProcessId};
  if (!WaitForDemo(child, app) || !child.Wait([&] {
        RECT current{}, widget{};
        LONG label_height{};
        return verify(app) && GetWindowRect(app.main, &current) && same_frame(current, moved) &&
               ReadFittedWidget(app.widget, widget, label_height) && same_position(widget, widget_moved) &&
               MonitorFromWindow(app.main, MONITOR_DEFAULTTONEAREST) == saved_main_monitor &&
               MonitorFromWindow(app.widget, MONITOR_DEFAULTTONEAREST) == saved_widget_monitor;
      })) {
    RECT current{}, widget{};
    GetWindowRect(app.main, &current);
    GetWindowRect(app.widget, &widget);
    std::fprintf(stderr, "settings=%d main=%ld,%ld,%ld,%ld expected=%ld,%ld,%ld,%ld "
        "widget=%ld,%ld,%ld,%ld expected=%ld,%ld,%ld,%ld\n", verify(app),
        current.left, current.top, current.right, current.bottom,
        moved.left, moved.top, moved.right, moved.bottom,
        widget.left, widget.top, widget.right, widget.bottom,
        widget_moved.left, widget_moved.top, widget_moved.right, widget_moved.bottom);
    return Fail("Load-only calendar did not restore its saved window placement");
  }
  DWORD_PTR result{};
  std::vector<BYTE> widget_save;
  if (!Send(app.main, WM_SYSCOMMAND, SC_MAXIMIZE, 0, result) ||
      !Send(app.main, WM_COMMAND, 2, 0, result) ||
      !child.Wait([&] { return IsZoomed(app.main) && !IsWindowVisible(app.widget); }) ||
      !EndFixtureSession(child, app.widget, profile, widget_save) || widget_save == initial_save) {
    return Fail("Widget end-session did not synchronously save changed LOCAL state");
  }
  ChildProcess reopened;
  if (!reopened.Start(executable, profile.path)) return Fail("Could not reopen window state");
  AppWindows restored{reopened.info.dwProcessId};
  if (!WaitForDemo(reopened, restored) ||
      !reopened.Wait([&] { return IsZoomed(restored.main) && !IsWindowVisible(restored.widget); }) ||
      !Send(restored.main, WM_COMMAND, 5, 0, result) ||
      !reopened.Wait([&] { return !(GetWindowLongPtrW(restored.widget, GWL_EXSTYLE) & WS_EX_TOPMOST); }) ||
      !Send(restored.main, WM_COMMAND, 5, 0, result) ||
      !reopened.Wait([&] { return IsWindowVisible(restored.widget) &&
          (GetWindowLongPtrW(restored.widget, GWL_EXSTYLE) & WS_EX_TOPMOST); }) ||
      !reopened.Stop(restored.main)) {
    return Fail("Could not restore maximized/hidden state or unpin the widget");
  }
  return 0;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  if (_wputenv_s(L"APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE", L""))
    return Fail("Could not select synthetic Calendar fixtures");
  using SetDpiContext = BOOL(WINAPI*)(HANDLE);
  auto const set_dpi = reinterpret_cast<SetDpiContext>(GetProcAddress(
      GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"));
  if (!set_dpi || !set_dpi(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)))) SetProcessDPIAware();
  if (argc == 3 && std::wstring_view{argv[2]} == L"--local-restore") {
    return VerifyDeviceRestore(argv[1]);
  }
  if (argc == 3 && std::wstring_view{argv[2]} == L"--offline-restore") {
    return VerifyOfflineRestore(argv[1]);
  }
  ChildProcess child;
  if (argc != 2 || !child.Start(argv[1])) return Fail("Could not launch calendar demo");

  AppWindows app{child.info.dwProcessId};
  if (!WaitForDemo(child, app)) {
    return Fail("Calendar and widget did not show the demo events");
  }
  if (!VerifyDropdownNames(child, app.main)) {
    return Fail("Calendar settings dropdown accessible names did not follow EN, RU, EN");
  }
  if (!VerifyDropdown(child, app, 108) || !VerifyDropdown(child, app, 109) ||
      !VerifyDropdown(child, app, 110) || !VerifyDropdown(child, app, 111)) {
    return Fail("Calendar settings dropdown did not preserve the hover and cancel behavior");
  }
  if (!VerifyClock(child, app.widget)) return Fail("Widget clock did not enlarge and blink");
  if (!VerifyWidgetDrag(child, app.widget)) {
    return Fail("Widget scrollbars appeared during or after a cross-monitor drag");
  }

  RECT expanded{}, compact{};
  RECT work{};
  LONG wrapped_height{}, compact_height{};
  if (!PositionWidgetInsideWorkArea(app.widget, work) || !child.Wait([&] {
        return ReadFittedWidget(app.widget, expanded, wrapped_height) &&
               expanded.left == work.left + 24 && expanded.top == work.top + 24;
      }) ||
      !Click(app.main, 104) || !child.Wait([&] {
        return RowCount(app.main, 0) && ReadFittedWidget(app.widget, compact, compact_height) &&
               compact_height * 2 < wrapped_height;
      }) || compact.left != expanded.left || compact.top != expanded.top ||
      compact.bottom >= expanded.bottom ||
      !Click(app.main, 102) || !child.Wait([&] {
        RECT restored{};
        LONG label_height{};
        return RowCount(app.main, apptraverse::example::calendar::kFixtureEventCount) &&
               VerifyWidget(app.widget) && ReadFittedWidget(app.widget, restored, label_height) &&
               EqualRect(&restored, &expanded) && label_height == wrapped_height;
      })) {
    return Fail("Widget did not wrap its full meeting title, shrink, and refit at its original position");
  }

  if (!PostMessageW(app.main, WM_CLOSE, 0, 0) ||
      !child.Wait([&] { return !IsWindowVisible(app.main); })) {
    return Fail("Closing the calendar did not hide it to the notification area");
  }
  DWORD_PTR result{};
  if (!Send(app.widget, WM_LBUTTONDBLCLK, 0, 0, result) || IsWindowVisible(app.main) ||
      !PostMessageW(app.main, WM_APP + 62, 0, NIN_SELECT) ||
      !child.Wait([&] { return IsWindowVisible(app.main); })) {
    return Fail("Only the tray command should reopen the calendar");
  }
  if (!PostMessageW(app.widget, WM_CLOSE, 0, 0) ||
      !child.Wait([&] { return !IsWindowVisible(app.widget); })) {
    return Fail("Closing the widget did not hide it");
  }

  if (!child.Stop(app.main)) {
    return Fail("Calendar did not stop after window host shutdown");
  }
  return 0;
}
