#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "files.h"

namespace {

using namespace std::chrono_literals;
namespace app = apptraverse::example::termemo;
namespace fs = std::filesystem;

enum Control : int {
  kRefresh = 6102,
  kSave = 6106,
  kUseLocal = 6111,
  kSearch = 6121,
  kList = 6122,
  kTitle = 6123,
  kCommand = 6124
};

void Require(bool condition, char const* message) {
  if (!condition) throw std::runtime_error(message);
}

template <typename Predicate>
void WaitFor(Predicate ready, char const* stage) {
  auto const until = std::chrono::steady_clock::now() + 14s;
  do {
    if (ready()) return;
    std::this_thread::sleep_for(40ms);
  } while (std::chrono::steady_clock::now() < until);
  throw std::runtime_error(stage);
}

LRESULT Send(HWND window, UINT message, WPARAM wparam = 0, LPARAM lparam = 0) {
  DWORD_PTR result{};
  if (!window || !SendMessageTimeoutW(window, message, wparam, lparam,
                                      SMTO_ABORTIFHUNG | SMTO_BLOCK, 500, &result)) {
    return -1;
  }
  return static_cast<LRESULT>(result);
}

std::wstring ControlText(HWND window) {
  wchar_t value[2048]{};
  if (Send(window, WM_GETTEXT, std::size(value),
           reinterpret_cast<LPARAM>(value)) < 0) return {};
  return value;
}

std::wstring RowText(HWND list, LRESULT index) {
  if (index < 0) return {};
  LRESULT const length = Send(list, LB_GETTEXTLEN, static_cast<WPARAM>(index));
  if (length < 0 || length > 4096) return {};
  std::wstring value(static_cast<std::size_t>(length) + 1, L'\0');
  if (Send(list, LB_GETTEXT, static_cast<WPARAM>(index),
           reinterpret_cast<LPARAM>(value.data())) < 0) return {};
  value.resize(static_cast<std::size_t>(length));
  return value;
}

void ChangeText(HWND control, wchar_t const* text) {
  Require(control && IsWindowEnabled(control), "edit control is available");
  Send(control, EM_SETSEL, 0, -1);
  Send(control, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(text));
  Require(ControlText(control) == text, "replace text through the native edit control");
}

void Click(HWND control) {
  Require(control && IsWindowEnabled(control), "button is available");
  Require(PostMessageW(control, BM_CLICK, 0, 0) != FALSE, "click native button");
}

HWND FindWindowFor(DWORD process) {
  struct Search { DWORD process; HWND result; } search{process, nullptr};
  EnumWindows([](HWND window, LPARAM context) -> BOOL {
    auto& match = *reinterpret_cast<Search*>(context);
    DWORD pid{};
    GetWindowThreadProcessId(window, &pid);
    if (pid != match.process || !IsWindowVisible(window)) return TRUE;
    if (!GetDlgItem(window, kList) || !GetDlgItem(window, kCommand)) return TRUE;
    match.result = window;
    return FALSE;
  }, reinterpret_cast<LPARAM>(&search));
  return search.result;
}

class Instance {
 public:
  explicit Instance(fs::path const& exe) {
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION info{};
    auto command = std::wstring{L"\""} + exe.native() + L"\"";
    Require(CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE,
                            0, nullptr, nullptr, &startup, &info) != FALSE,
            "launch MinSizeRel with no application arguments");
    process_ = info.hProcess;
    pid_ = info.dwProcessId;
    CloseHandle(info.hThread);
    try {
      WaitFor([&] {
        if (WaitForSingleObject(process_, 0) == WAIT_OBJECT_0) {
          DWORD exit{};
          GetExitCodeProcess(process_, &exit);
          throw std::runtime_error("Termemo exited during launch, exit " +
                                   std::to_string(exit));
        }
        window = FindWindowFor(pid_);
        return window != nullptr;
      }, "wait for the actual Termemo native controls");
    } catch (...) {
      Cleanup();
      throw;
    }
    std::cout << "Process " << pid_ << " mounted the native controls.\n";
  }

  Instance(Instance const&) = delete;
  Instance& operator=(Instance const&) = delete;

  ~Instance() { Cleanup(); }
  HWND window = nullptr;
  DWORD Pid() const { return pid_; }

  HWND ControlWindow(int id) const { return GetDlgItem(window, id); }

  void Close() {
    Require(PostMessageW(window, WM_CLOSE, 0, 0) != FALSE, "request native close");
    Require(WaitForSingleObject(process_, 15000) == WAIT_OBJECT_0,
            "wait for normal application shutdown");
    DWORD exit{};
    Require(GetExitCodeProcess(process_, &exit) && exit == 0,
            "normal application exit must return zero");
    window = nullptr;
  }

 private:
  void Cleanup() noexcept {
    if (!process_) return;
    if (window && IsWindow(window)) PostMessageW(window, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(process_, 1500) == WAIT_TIMEOUT) {
      TerminateProcess(process_, 1);
      WaitForSingleObject(process_, 1500);
    }
    CloseHandle(std::exchange(process_, nullptr));
  }

  HANDLE process_ = nullptr;
  DWORD pid_{};
};

RECT Bounds(HWND hwnd) {
  RECT value{};
  Require(GetWindowRect(hwnd, &value) != FALSE, "read actual window geometry");
  return value;
}

bool SameFrame(RECT const& expected, RECT const& actual) {
  // A physical pixel may not have an exact representation in the stored DIP
  // frame at fractional DPI. One pixel covers the round trip at this scale.
  return std::abs(expected.left - actual.left) <= 1 &&
         std::abs(expected.top - actual.top) <= 1 &&
         std::abs(expected.right - actual.right) <= 1 &&
         std::abs(expected.bottom - actual.bottom) <= 1;
}

fs::path StandardDataFolder(REFKNOWNFOLDERID id) {
  PWSTR path = nullptr;
  HRESULT const status = SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &path);
  fs::path const result = path ? fs::path{path} : fs::path{};
  CoTaskMemFree(path);
  Require(SUCCEEDED(status) && !result.empty(), "resolve a standard Windows profile folder");
  return result;
}

std::string Title(unsigned row) {
  return "QA item " + std::to_string(1000 + row);
}

void SeedWorkspace(fs::path const& workspace) {
  Require(fs::is_directory(workspace), "native local workspace was created");
  for (unsigned i = 0; i < 56; ++i) {
    auto const created = app::CreateCommand(workspace, "", Title(i),
                                            "echo fixture-" + std::to_string(i),
                                            i == 37);
    if (!created) throw std::runtime_error(created.error);
  }
}

void Test(fs::path const& executable) {
  auto const user = StandardDataFolder(FOLDERID_RoamingAppData) / "AppTraverse" / "TermemoS0";
  auto const local = StandardDataFolder(FOLDERID_LocalAppData) / "AppTraverse" / "TermemoS0" / "local";
  Require(!fs::exists(user) && !fs::exists(local.parent_path()),
          "standard Termemo profile already exists. Acceptance requires a fresh profile.");

  auto const workspace = local / "workspace";
  auto const file_fixture = local / "native-acceptance.txt";
  fs::create_directories(local);
  {
    std::ofstream marker{file_fixture};
    marker << "Created by the AppTraverse Termemo native acceptance.\n";
    Require(static_cast<bool>(marker), "record acceptance-owned profile");
  }
  auto const expected_title = L"QA item 1037";
  auto const expected_edit = L"echo recovered draft\r\necho second line";
  std::wstring selected_row;
  std::wstring top_row;
  RECT old_bounds{};
  DWORD first_pid{};

  {
    Instance first{executable};
    first_pid = first.Pid();
    Click(first.ControlWindow(kUseLocal));
    WaitFor([&] { return fs::is_directory(workspace); }, "create the native local workspace");
    SeedWorkspace(workspace);
    Click(first.ControlWindow(kRefresh));
    HWND const list = first.ControlWindow(kList);
    WaitFor([&] { return Send(list, LB_GETCOUNT) == 56; },
            "mount all 56 commands after a native refresh");
    ChangeText(first.ControlWindow(kSearch), L"QA item");

    RECT work_area{};
    Require(SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0) != FALSE,
            "read desktop work area");
    int const width = static_cast<int>((std::min)(1050L, work_area.right - work_area.left - 60));
    int const height = static_cast<int>((std::min)(720L, work_area.bottom - work_area.top - 60));
    Send(first.window, WM_ENTERSIZEMOVE);
    Require(SetWindowPos(first.window, nullptr, work_area.left + 31, work_area.top + 29,
                         width, height, SWP_NOZORDER | SWP_NOACTIVATE) != FALSE,
            "move and resize the real application window");
    Send(first.window, WM_EXITSIZEMOVE);

    LRESULT selected = -1;
    for (LRESULT i = 0; i < 56; ++i) {
      if (RowText(list, i).find(expected_title) != std::wstring::npos) {
        selected = i;
        break;
      }
    }
    Require(selected >= 0, "find the target row by its native text");
    selected_row = RowText(list, selected);
    Require(Send(list, LB_SETCURSEL, static_cast<WPARAM>(selected)) == selected,
            "select the native list item");
    Send(first.window, WM_COMMAND, MAKEWPARAM(kList, LBN_SELCHANGE),
         reinterpret_cast<LPARAM>(list));
    WaitFor([&] { return ControlText(first.ControlWindow(kTitle)) == expected_title; },
            "model published the selected native command");
    ChangeText(first.ControlWindow(kCommand), expected_edit);
    WaitFor([&] { return IsWindowEnabled(first.ControlWindow(kSave)) != FALSE; },
            "model received the draft from the edit control");

    Send(list, WM_VSCROLL, SB_TOP);
    for (unsigned i = 0; i < 30; ++i) Send(list, WM_VSCROLL, SB_LINEDOWN);
    auto const top = Send(list, LB_GETTOPINDEX);
    Require(top > 0 && top < 56, "scroll the actual Win32 ListBox off the first row");
    top_row = RowText(list, top);
    Require(!top_row.empty(), "read the scrolled anchor row");
    old_bounds = Bounds(first.window);
    first.Close();
  }

  auto const on_disk = app::ReadWorkspace(workspace);
  Require(static_cast<bool>(on_disk) && on_disk.value->commands.size() == 56,
          "external Markdown files are intact after the normal exit");
  bool validated_source = false;
  for (auto const& command : on_disk.value->commands) {
    if (command.title == Title(37)) {
      Require(command.text == "echo fixture-37", "draft must leave the source file intact");
      validated_source = true;
    }
  }
  Require(validated_source, "find the selected source in Markdown after exit");

  DWORD second_pid{};
  {
    Instance second{executable};
    Require(second.Pid() != first_pid, "verify a different process after restart");
    HWND const list = second.ControlWindow(kList);
    WaitFor([&] {
      return ControlText(second.ControlWindow(kTitle)) == expected_title &&
             ControlText(second.ControlWindow(kCommand)) == expected_edit &&
             ControlText(second.ControlWindow(kSearch)) == L"QA item";
    }, "cold restart restored workspace, selected command, search and unsaved draft");
    WaitFor([&] {
      return RowText(list, Send(list, LB_GETCURSEL)) == selected_row &&
             RowText(list, Send(list, LB_GETTOPINDEX)) == top_row;
    }, "cold restart restored native list selection and scroll anchor");
    auto const restored_bounds = Bounds(second.window);
    std::cout << "Cold window bounds " << restored_bounds.left << ','
              << restored_bounds.top << ' ' << restored_bounds.right << ','
              << restored_bounds.bottom << " (expected " << old_bounds.left
              << ',' << old_bounds.top << ' ' << old_bounds.right << ','
              << old_bounds.bottom << ").\n";
    Require(SameFrame(old_bounds, restored_bounds),
            "cold restart restored the native window geometry");
    second_pid = second.Pid();
    Send(second.window, WM_SYSCOMMAND, SC_MAXIMIZE);
    WaitFor([&] { return IsZoomed(second.window) != FALSE; }, "maximize the native window");
    second.Close();
  }

  {
    Instance third{executable};
    Require(third.Pid() != first_pid && third.Pid() != second_pid,
            "maximized restart also uses a new process");
    WaitFor([&] { return IsZoomed(third.window) != FALSE; },
            "cold restart restored native maximization");
    Send(third.window, WM_SYSCOMMAND, SC_RESTORE);
    WaitFor([&] { return IsZoomed(third.window) == FALSE; }, "restore the normal native window");
    auto const restored_bounds = Bounds(third.window);
    Require(SameFrame(old_bounds, restored_bounds),
            "restoring from maximized recovered the saved normal bounds");
    third.Close();
  }

  std::wcout << L"PASS real MinSizeRel restart: workspace, search, selected row "
             << selected_row << L", top row " << top_row
             << L", draft, unchanged Markdown, maximization and window geometry "
             << old_bounds.left << L',' << old_bounds.top << L' '
             << old_bounds.right - old_bounds.left << L'x'
             << old_bounds.bottom - old_bounds.top << L".\n";
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  if (argc != 2) {
    std::cerr << "Usage: termemo_windows_acceptance <MinSizeRel executable>\n";
    return 2;
  }
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  try {
    Test(fs::absolute(argv[1]));
    return 0;
  } catch (std::exception const& error) {
    std::cerr << "FAIL " << error.what() << '\n';
    return 1;
  }
}
