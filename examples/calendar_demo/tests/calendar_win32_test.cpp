#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <array>
#include <cstdio>
#include <string>
#include <string_view>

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
    arguments += L"\" --demo";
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

BOOL CALLBACK FindWindows(HWND window, LPARAM parameter) {
  auto& app = *reinterpret_cast<AppWindows*>(parameter);
  DWORD owner{};
  GetWindowThreadProcessId(window, &owner);
  if (owner != app.process) return TRUE;
  std::array<wchar_t, 64> caption{};
  GetWindowTextW(window, caption.data(), static_cast<int>(caption.size()));
  if (std::wstring_view{caption.data()} == L"Google Calendar" && GetDlgItem(window, 105)) {
    app.main = window;
  } else if (std::wstring_view{caption.data()} == L"Next meeting" && GetDlgItem(window, 106)) {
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

bool RowCount(HWND parent, unsigned expected) {
  DWORD_PTR count{};
  return Send(GetDlgItem(parent, 105), LB_GETCOUNT, 0, 0, count) && count == expected;
}

bool VerifyWidget(HWND widget) {
  std::array<wchar_t, 128> text{};
  DWORD_PTR length{};
  return Send(GetDlgItem(widget, 107), WM_GETTEXT, text.size(),
              reinterpret_cast<LPARAM>(text.data()), length) &&
         std::wstring_view{text.data()}.find(L"Team sync") != std::wstring_view::npos;
}

int Fail(char const* reason) {
  std::fprintf(stderr, "%s\n", reason);
  return 1;
}

bool WaitForDemo(ChildProcess const& child, AppWindows& app) {
  return child.Wait([&] {
    EnumWindows(FindWindows, reinterpret_cast<LPARAM>(&app));
    return app.main && app.widget && RowCount(app.main, 3) && VerifyWidget(app.widget);
  });
}

struct DeviceProfile {
  std::wstring path;
  ~DeviceProfile() {
    if (path.empty()) return;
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

int VerifyDeviceRestore(wchar_t const* executable) {
  DeviceProfile profile;
  if (!profile.Create()) return Fail("Could not create an isolated LOCAL profile");
  RECT moved{};
  {
    ChildProcess child;
    if (!child.Start(executable, profile.path)) return Fail("Could not launch LOCAL producer");
    AppWindows app{child.info.dwProcessId};
    RECT before{};
    DWORD_PTR result{};
    if (!WaitForDemo(child, app) || !GetWindowRect(app.main, &before) ||
        !Send(app.main, WM_ENTERSIZEMOVE, 0, 0, result) ||
        !SetWindowPos(app.main, nullptr, before.left + 64, before.top + 48, 0, 0,
                      SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ||
        !Send(app.main, WM_EXITSIZEMOVE, 0, 0, result) || !GetWindowRect(app.main, &moved) ||
        (moved.left == before.left && moved.top == before.top) || !child.Stop(app.main)) {
      return Fail("Could not move and save the calendar window");
    }
  }
  if (GetFileAttributesW((profile.path + L"\\local\\user.bin").c_str()) == INVALID_FILE_ATTRIBUTES ||
      GetFileAttributesW((profile.path + L"\\user.bin").c_str()) != INVALID_FILE_ATTRIBUTES) {
    return Fail("Expected a device-local file and no portable file");
  }
  ChildProcess child;
  if (!child.Start(executable, profile.path)) return Fail("Could not launch LOCAL consumer");
  AppWindows app{child.info.dwProcessId};
  if (!WaitForDemo(child, app) || !child.Wait([&] {
        RECT current{};
        return GetWindowRect(app.main, &current) && current.left == moved.left && current.top == moved.top;
      }) || !child.Stop(app.main)) {
    return Fail("Load-only calendar did not restore its saved window placement");
  }
  return 0;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  SetProcessDPIAware();
  if (argc == 3 && std::wstring_view{argv[2]} == L"--local-restore") {
    return VerifyDeviceRestore(argv[1]);
  }
  ChildProcess child;
  if (argc != 2 || !child.Start(argv[1])) return Fail("Could not launch calendar demo");

  AppWindows app{child.info.dwProcessId};
  if (!WaitForDemo(child, app)) {
    return Fail("Calendar and widget did not show the demo events");
  }

  if (!Click(app.main, 104) || !child.Wait([&] { return RowCount(app.main, 0); }) ||
      !Click(app.main, 102) || !child.Wait([&] { return RowCount(app.main, 3); })) {
    return Fail("Native disconnect/connect did not replace the event list");
  }

  if (!PostMessageW(app.widget, WM_CLOSE, 0, 0) ||
      !child.Wait([&] { return !IsWindowVisible(app.widget); })) {
    return Fail("Closing the widget did not hide it");
  }
  if (!PostMessageW(app.main, WM_CLOSE, 0, 0) ||
      !child.Wait([&] { return !IsWindowVisible(app.main); })) {
    return Fail("Closing the calendar did not hide it to the notification area");
  }

  if (!child.Stop(app.main)) {
    return Fail("Calendar did not stop after window host shutdown");
  }
  return 0;
}
