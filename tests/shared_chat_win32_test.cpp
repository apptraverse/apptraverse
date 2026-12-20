#ifndef NOMINMAX
#  define NOMINMAX
#endif
#include <oleacc.h>
#include <windows.h>
#include "apptraverse/platform/windows/win_ui_environment.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../examples/shared_node_chat/chat_controls.h"

// Explicit, network-dependent acceptance test. It controls only the three
// processes that it launches, through the controls' native command
// notifications.
namespace {
using namespace apptraverse::chat;
using namespace std::chrono_literals;

struct Process;
Process* running_processes{};
std::size_t process_count{};
std::filesystem::path profiles;
[[noreturn]] void Fail(char const* message);

void Require(bool condition, char const* message) {
  if (!condition) {
    Fail(message);
  }
}

LRESULT Call(HWND hwnd, UINT message, WPARAM wparam = 0, LPARAM lparam = 0) {
  DWORD_PTR result{};
  Require(
      hwnd && SendMessageTimeoutW(hwnd, message, wparam, lparam,
                                  SMTO_ABORTIFHUNG | SMTO_BLOCK, 2000, &result),
      "Native control did not respond");
  return static_cast<LRESULT>(result);
}

HWND Control(HWND window, int id) {
  auto control = GetDlgItem(window, id);
  Require(control != nullptr, "Expected chat control is missing");
  return control;
}

void Click(HWND window, int id) {
  auto const control = Control(window, id);
  Require(IsWindowEnabled(control), "Requested button is disabled");
  // Cross-process BM_CLICK can be ignored by inactive windows. Dispatch the
  // button's ordinary BN_CLICKED notification to its actual parent instead.
  Call(window, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED),
       reinterpret_cast<LPARAM>(control));
}

std::wstring Text(HWND control) {
  auto const size = Call(control, WM_GETTEXTLENGTH);
  Require(size >= 0 && size < 16 * 1024 * 1024, "Invalid native text length");
  std::wstring text(static_cast<std::size_t>(size) + 1, L'\0');
  auto const copied = Call(control, WM_GETTEXT, text.size(),
                           reinterpret_cast<LPARAM>(text.data()));
  Require(copied >= 0, "Could not read native text");
  text.resize(static_cast<std::size_t>(copied));
  return text;
}

void SetText(HWND control, std::wstring const& value) {
  Require(Call(control, WM_SETTEXT, 0,
               reinterpret_cast<LPARAM>(value.c_str())) != 0,
          "Could not set native text");
}

std::vector<std::wstring> People(HWND window) {
  auto const control = Control(window, kParticipantsControl);
  auto const count = Call(control, LB_GETCOUNT);
  Require(count >= 0 && count < 100, "Invalid participant count");
  std::vector<std::wstring> rows;
  for (LRESULT index = 0; index < count; ++index) {
    auto const size = Call(control, LB_GETTEXTLEN, index);
    Require(size >= 0 && size < 4096, "Invalid participant text length");
    std::wstring row(static_cast<std::size_t>(size) + 1, L'\0');
    auto const copied =
        Call(control, LB_GETTEXT, index, reinterpret_cast<LPARAM>(row.data()));
    Require(copied >= 0, "Could not read participant text");
    row.resize(static_cast<std::size_t>(copied));
    rows.push_back(std::move(row));
  }
  return rows;
}

struct Process {
  HANDLE handle{};
  DWORD pid{};
  HWND window{};
  std::wstring name;
  std::filesystem::path profile;
  std::wstring host_id, appearance_args;

  Process() = default;
  Process(Process const&) = delete;
  Process& operator=(Process const&) = delete;
  ~Process() { Stop(false); }

  void Crash() {
    Require(handle && TerminateProcess(handle, 97),
            "Could not kill owned chat process");
    Require(WaitForSingleObject(handle, 5000) == WAIT_OBJECT_0,
            "Killed chat process did not exit");
    CloseHandle(handle);
    handle = nullptr;
    window = nullptr;
  }

  void Start(std::filesystem::path const& exe) {
    Require(handle == nullptr, "Process already running");
    std::error_code error;
    std::filesystem::create_directories(profile, error);
    Require(!error, "Could not create participant profile directory");
    // The same participant profile must survive the later cold launches in
    // this scenario. Ordinary Debug startup explicitly creates a fresh UI.
    auto command = L"\"" + exe.wstring() + L"\" --load-only --profile \"" +
                   profile.wstring() + L"\" --name \"" + name + L"\"";
    command += L" " + appearance_args;
    command += name == L"Host" ? L" --host" : L" --client";
    if (!host_id.empty()) command += L" \"" + host_id + L"\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    SECURITY_ATTRIBUTES attributes{sizeof(attributes), nullptr, TRUE};
    auto const log_path =
        profile / (L"process-" + std::to_wstring(GetTickCount64()) + L".log");
    HANDLE log =
        CreateFileW(log_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                    &attributes, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    Require(log != INVALID_HANDLE_VALUE, "Could not open owned process log");
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = startup.hStdError = log;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process{};
    auto const created =
        CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, 0,
                       nullptr, exe.parent_path().c_str(), &startup, &process);
    CloseHandle(log);
    Require(created != FALSE, "Could not launch shared_node_chat");
    CloseHandle(process.hThread);
    handle = process.hProcess;
    pid = process.dwProcessId;
  }

  HWND Window() {
    DWORD code{};
    Require(handle && GetExitCodeProcess(handle, &code) && code == STILL_ACTIVE,
            "Chat process exited unexpectedly");
    if (window && IsWindow(window)) {
      return window;
    }
    struct Search {
      DWORD pid;
      HWND found{};
    } search{pid};
    EnumWindows(
        [](HWND candidate, LPARAM parameter) -> BOOL {
          auto& search = *reinterpret_cast<Search*>(parameter);
          DWORD candidate_pid{};
          GetWindowThreadProcessId(candidate, &candidate_pid);
          wchar_t type[128]{};
          if (candidate_pid == search.pid &&
              GetClassNameW(candidate, type, 128) &&
              std::wstring{type} == kWindowClass) {
            search.found = candidate;
            return FALSE;
          }
          return TRUE;
        },
        reinterpret_cast<LPARAM>(&search));
    window = search.found;
    return window;
  }

  void Stop(bool strict) {
    if (!handle) {
      return;
    }
    DWORD code{};
    GetExitCodeProcess(handle, &code);
    if (code == STILL_ACTIVE && window && IsWindow(window)) {
      PostMessageW(window, WM_CLOSE, 0, 0);
    }
    bool const stopped =
        WaitForSingleObject(handle, strict ? 15000 : 3000) == WAIT_OBJECT_0;
    if (!stopped) {
      TerminateProcess(handle, 1);  // Only a process created by this test.
      WaitForSingleObject(handle, 3000);
    }
    GetExitCodeProcess(handle, &code);
    CloseHandle(handle);
    handle = nullptr;
    window = nullptr;
    if (strict) {
      Require(stopped,
              "Closing the chat did not stop its model thread promptly");
      if (code != 0) {
        std::wcerr << name << L" exit code: " << code << L" (0x" << std::hex
                   << code << std::dec << L")\n";
      }
      Require(code == 0, "Chat process reported a failure on exit");
    }
  }
};

[[noreturn]] void Fail(char const* message) {
  std::cerr << "FAIL: " << message << std::endl;
  std::wcerr << L"Profiles: " << profiles.wstring() << std::endl;
  for (std::size_t index = 0; index < process_count; ++index) {
    auto& process = running_processes[index];
    if (process.window && IsWindow(process.window)) {
      wchar_t status[1024]{};
      DWORD_PTR copied{};
      auto control = GetDlgItem(process.window, kStatusControl);
      if (control &&
          SendMessageTimeoutW(control, WM_GETTEXT, 1024,
                              reinterpret_cast<LPARAM>(status),
                              SMTO_ABORTIFHUNG | SMTO_BLOCK, 1000, &copied)) {
        std::wcerr << process.name << L": " << status << std::endl;
      }
    }
    process.Stop(false);
  }
  std::exit(1);
}

template <class Predicate>
void Wait(char const* stage, Predicate predicate) {
  std::cout << stage << std::endl;
  auto const deadline = std::chrono::steady_clock::now() + 180s;
  while (!predicate()) {
    Require(std::chrono::steady_clock::now() < deadline, stage);
    std::this_thread::sleep_for(100ms);
  }
}

bool Ready(Process& process) {
  auto window = process.Window();
  // EnumWindows may see the HWND while WM_CREATE is still constructing its
  // children. Missing controls are a real startup state until readiness.
  auto host = window ? GetDlgItem(window, kHostControl) : nullptr;
  return host && IsWindowEnabled(host);
}

void Send(Process& process, std::wstring const& message) {
  auto const window = process.Window();
  Require(IsWindowEnabled(Control(window, kInputControl)) != FALSE,
          "Chat input is disabled after joining");
  SetText(Control(window, kInputControl), message);
  Click(window, kSendControl);
}

std::size_t Occurrences(std::wstring const& log, std::wstring const& message) {
  std::size_t count = 0, position = 0;
  while ((position = log.find(message, position)) != std::wstring::npos) {
    ++count;
    position += message.size();
  }
  return count;
}

bool ContainsMessages(Process& process,
                      std::vector<std::wstring> const& messages) {
  auto const window = process.Window();
  if (!window) {
    return false;
  }
  auto const log = Text(Control(window, kMessagesControl));
  for (auto const& message : messages) {
    auto const count = Occurrences(log, message);
    Require(count <= 1, "A shared message appeared more than once");
    if (count != 1) {
      return false;
    }
  }
  return true;
}

bool ParticipantNames(Process& process) {
  auto rows = People(process.Window());
  for (auto& row : rows) {
    auto const status = row.rfind(L" [");
    if (status != std::wstring::npos) {
      row.resize(status);
    }
  }
  std::sort(rows.begin(), rows.end());
  return rows == std::vector<std::wstring>{L"Alice", L"Bob", L"Host"};
}

COLORREF ClientBackground(HWND window) {
  auto dc = GetDC(window);
  auto memory = CreateCompatibleDC(dc);
  auto bitmap = CreateCompatibleBitmap(dc, 8, 8);
  auto previous = SelectObject(memory, bitmap);
  bool printed = PrintWindow(window, memory, PW_CLIENTONLY) != FALSE;
  auto color = GetPixel(memory, 4, 4);
  SelectObject(memory, previous);
  DeleteObject(bitmap);
  DeleteDC(memory);
  ReleaseDC(window, dc);
  Require(printed && color != CLR_INVALID,
          "Could not sample rendered window background");
  return color;
}

std::wstring AccessibleName(HWND hwnd) {
  IAccessible* object{};
  Require(
      SUCCEEDED(AccessibleObjectFromWindow(hwnd, OBJID_CLIENT, IID_IAccessible,
                                           reinterpret_cast<void**>(&object))),
      "Cannot open native accessibility object");
  VARIANT child{};
  child.vt = VT_I4;
  child.lVal = CHILDID_SELF;
  BSTR name{};
  auto result = object->get_accName(child, &name);
  std::wstring value =
      name ? std::wstring{name, SysStringLen(name)} : std::wstring{};
  SysFreeString(name);
  object->Release();
  Require(SUCCEEDED(result), "Cannot read accessible control name");
  return value;
}

std::wstring Argument(int argc, wchar_t** argv, wchar_t const* option) {
  for (int index = 1; index + 1 < argc; ++index) {
    if (argv[index] == std::wstring{option}) {
      return argv[index + 1];
    }
  }
  return {};
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
  namespace ui = apptraverse::ui;
  ui::windows::EnsureWinProcessDpiAwareness();
  Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)),
          "Initialize accessibility");
  std::array<Process, 3> peers;
  running_processes = peers.data();
  process_count = peers.size();
  auto const exe_argument = Argument(argc, argv, L"--exe");
  Require(!exe_argument.empty(),
          "Usage: shared_chat_win32_test --exe <shared_node_chat.exe> "
          "[--profiles <directory>]");
  std::error_code error;
  auto const exe =
      std::filesystem::absolute(exe_argument, error).lexically_normal();
  Require(!error && std::filesystem::is_regular_file(exe, error),
          "Chat executable does not exist");
  auto const base_argument = Argument(argc, argv, L"--profiles");
  auto const base = base_argument.empty()
                        ? std::filesystem::path{L".artifacts/shared-chat-win32"}
                        : std::filesystem::path{base_argument};
  auto const absolute_base = std::filesystem::absolute(base, error);
  Require(!error, "Could not resolve test profile directory");
  profiles = absolute_base / (L"run-" + std::to_wstring(GetCurrentProcessId()) +
                              L"-" + std::to_wstring(GetTickCount64()));
  std::array<std::wstring, 3> const names{L"Host", L"Alice", L"Bob"};
  for (std::size_t index = 0; index < peers.size(); ++index) {
    peers[index].name = names[index];
    peers[index].profile = profiles / names[index];
  }
  peers[0].appearance_args = L"--lang en --theme light";
  peers[1].appearance_args = L"--lang system --theme dark";
  peers[2].appearance_args = L"--lang ru --theme soft-dark";
  peers[0].Start(exe);
  std::wstring invite;
  Wait("Automatically creating a host room", [&] {
    auto const window = peers[0].Window();
    if (!window || !GetDlgItem(window, kInputControl) ||
        !IsWindowEnabled(Control(window, kInputControl)))
      return false;
    invite = Text(Control(window, kUidControl));
    Require(IsWindowVisible(Control(window, kUidControl)) &&
                !IsWindowVisible(Control(window, kInviteControl)),
            "Host must show only its Aether ID field");
    return invite.size() == 36 && invite.find(L'/') == std::wstring::npos;
  });
  Click(peers[0].Window(), kHostControl);
  Wait("Copying the published host Aether ID", [&] {
    if (!OpenClipboard(nullptr)) return false;
    auto clipboard = GetClipboardData(CF_UNICODETEXT);
    auto* copied =
        clipboard ? static_cast<wchar_t*>(GlobalLock(clipboard)) : nullptr;
    bool copied_id = copied && std::wstring{copied} == invite;
    if (copied) GlobalUnlock(clipboard);
    CloseClipboard();
    return copied_id;
  });
  peers[1].host_id = invite;
  for (std::size_t index = 1; index < peers.size(); ++index) {
    peers[index].Start(exe);
  }
  Wait("Waiting for the Aether client API",
       [&] { return Ready(peers[1]) && Ready(peers[2]); });
  for (std::size_t index = 1; index < peers.size(); ++index) {
    auto const window = peers[index].Window();
    Require(!IsWindowVisible(Control(window, kUidControl)) &&
                IsWindowVisible(Control(window, kInviteControl)),
            "Client must show only the host Aether ID field");
    if (index == 1) continue;  // --client UID joins without clicking.
    SetText(Control(window, kInviteControl), invite);
    Click(window, kJoinControl);
  }
  Wait("Joining three participants", [&] {
    for (auto& peer : peers) {
      auto const window = peer.Window();
      if (!ParticipantNames(peer) ||
          !IsWindowEnabled(Control(window, kInputControl))) {
        return false;
      }
    }
    return true;
  });
  ui::windows::WinUiEnvironment baseline{nullptr};
  std::array<ui::UiAppearancePreferences, 3> themes{
      {{ui::UiThemeMode::kLight, false},
       {ui::UiThemeMode::kDark, false},
       {ui::UiThemeMode::kDark, true}}};
  bool const system_russian =
      PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN;
  for (unsigned i = 0; i < peers.size(); ++i) {
    bool const ru = i == 2 || (i == 1 && system_russian);
    HWND hwnd = peers[i].Window();
    Require(!GetMenu(hwnd) && Text(Control(hwnd, kSendControl)) ==
                                  (ru ? L"Отправить" : L"Send"),
            "Unexpected native menu or button language");
    Require(AccessibleName(Control(hwnd, kInputControl)) ==
                    (ru ? L"Сообщение" : L"Message") &&
                AccessibleName(Control(hwnd, kParticipantsControl)) ==
                    (ru ? L"Участники" : L"Participants"),
            "Editable field or participant list has the wrong accessible name");
    baseline.Refresh(themes[i]);
    Call(hwnd, WM_SETTINGCHANGE);
    Require(ClientBackground(hwnd) == baseline.background(),
            "Wrong native client palette after settings change");
  }
  auto const prefix = L"gui-" + std::to_wstring(GetCurrentProcessId());
  std::vector<std::wstring> messages{
      prefix + L"-host",
      prefix + L"-alice-\u041f\u0440\u0438\u0432\u0435\u0442",
      prefix + L"-bob-\u4f60\u597d"};
  for (std::size_t index = 0; index < peers.size(); ++index) {
    Send(peers[index], messages[index]);
  }
  Wait("Delivering messages from all three windows", [&] {
    for (auto& peer : peers) {
      if (!ContainsMessages(peer, messages)) {
        return false;
      }
    }
    return true;
  });
  auto const bob_uid = Text(Control(peers[2].Window(), kUidControl));
  peers[2].Crash();
  messages.push_back(prefix + L"-while-bob-offline");
  Send(peers[1], messages.back());
  Wait("Keeping the room usable while a participant is offline", [&] {
    return ContainsMessages(peers[0], messages) &&
           ContainsMessages(peers[1], messages);
  });
  peers[2].host_id =
      invite;  // RAM room state is admitted again by the live host.
  peers[2].Start(exe);
  Wait("Restoring SDK identity and rejoining the live room", [&] {
    auto const window = peers[2].Window();
    return window && GetDlgItem(window,kInputControl) && GetDlgItem(window,kUidControl) && IsWindowEnabled(Control(window, kInputControl)) &&
           Text(Control(window, kUidControl)) == bob_uid;
  });
  Wait("Synchronizing the message sent while Bob was offline", [&] {
    return ParticipantNames(peers[2]) && ContainsMessages(peers[2], messages) &&
           IsWindowEnabled(Control(peers[2].Window(), kInputControl));
  });
  messages.push_back(prefix + L"-after-bob-restart");
  Send(peers[2], messages.back());
  Wait("Delivering from the restored participant", [&] {
    for (auto& peer : peers) {
      if (!ContainsMessages(peer, messages)) {
        return false;
      }
    }
    return true;
  });

  auto const bob_window = peers[2].Window();
  Require(SetWindowPos(bob_window, nullptr, 48, 72, 700, 520, SWP_NOZORDER) !=
              FALSE,
          "Could not resize generic chat window");
  Wait("Laying out native controls with the common constraint solver", [&] {
    RECT client{}, input{}, send{}, status{};
    Require(GetClientRect(bob_window, &client) != FALSE,
            "Cannot measure chat client");
    for (auto entry :
         {std::pair{kInputControl, &input}, std::pair{kSendControl, &send},
          std::pair{kStatusControl, &status}}) {
      Require(GetWindowRect(Control(bob_window, entry.first), entry.second) !=
                  FALSE,
              "Cannot measure native control");
      MapWindowPoints(nullptr, bob_window,
                      reinterpret_cast<POINT*>(entry.second), 2);
    }
    return input.right <= send.left && input.bottom <= status.top &&
           send.bottom <= status.top && status.bottom <= client.bottom;
  });
  auto const monitors = baseline.snapshot().monitors;
  Require(!monitors.empty(), "No desktop monitor");
  auto secondary = std::find_if(monitors.begin(), monitors.end(),
                                [](auto const& m) { return !m.primary; });
  auto const& work =
      (secondary == monitors.end() ? monitors.front() : *secondary).work_area;
  std::cout << "Testing placement on a desktop with " << monitors.size()
            << " monitor(s)" << std::endl;
  Call(bob_window, WM_ENTERSIZEMOVE);
  Require(SetWindowPos(bob_window, nullptr, work.x + 26, work.y + 34,
                       std::min(710, work.width - 32),
                       std::min(525, work.height - 40), SWP_NOZORDER) != FALSE,
          "Could not choose restored chat frame");
  Call(bob_window, WM_EXITSIZEMOVE);
  auto saved_monitor = MonitorFromWindow(bob_window, MONITOR_DEFAULTTONULL);
  RECT saved_frame{};
  Require(GetWindowRect(bob_window, &saved_frame) != FALSE,
          "Cannot read restored frame");
  // WindowCatalog persists integer DIPs. At 200% a 947-pixel width
  // round-trips to 948 pixels while retaining the same logical size.
  auto dpi = ui::windows::GetWinWindowDpi(bob_window);
  auto round_trip = [dpi](int pixels) {
    return MulDiv(MulDiv(pixels, 96, dpi), dpi, 96);
  };
  RECT expected_frame{};
  expected_frame.left = work.x + round_trip(saved_frame.left - work.x);
  expected_frame.top = work.y + round_trip(saved_frame.top - work.y);
  expected_frame.right =
      expected_frame.left + round_trip(saved_frame.right - saved_frame.left);
  expected_frame.bottom =
      expected_frame.top + round_trip(saved_frame.bottom - saved_frame.top);
  std::wstring const saved_draft =
      L"unsent-\u041f\u0440\u0438\u0432\u0435\u0442";
  SetText(Control(bob_window, kInputControl), saved_draft);
  Call(bob_window, WM_SYSCOMMAND, SC_MAXIMIZE);
  Require(IsZoomed(bob_window), "Chat did not maximize");
  Call(bob_window, WM_SYSCOMMAND, SC_MINIMIZE);
  Require(IsIconic(bob_window), "Chat did not minimize from maximized");
  for (auto& peer : peers) {
    peer.Stop(true);
  }

  // A fresh process restores only the native LOCAL placement and SDK identity.
  // Conversation, author name and draft are session RAM under the current
  // policy.
  peers[2].name = L"Changed startup default";
  peers[2].host_id.clear();
  peers[2].appearance_args.clear();
  peers[2].Start(exe);
  Wait("Restoring maximized on the saved monitor", [&] {
    HWND hwnd = peers[2].Window();
    return hwnd && GetDlgItem(hwnd, kStatusControl) && IsZoomed(hwnd) &&
           MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL) == saved_monitor;
  });
  auto relaunched = peers[2].Window();
  baseline.Refresh();
  Require(ClientBackground(relaunched) == baseline.background() &&
              Text(Control(relaunched, kSendControl)) ==
                  (system_russian ? L"Отправить" : L"Send"),
          "System appearance or language did not replace the previous launch "
          "options");
  Call(relaunched, WM_SYSCOMMAND, SC_RESTORE);
  Wait("Restoring LOCAL frame with fresh RAM chat state", [&] {
    auto window = peers[2].Window();
    if (!window || !GetDlgItem(window, kInputControl)) return false;
    RECT frame{};
    Require(GetWindowRect(window, &frame) != FALSE,
            "Cannot measure cold frame");
    return EqualRect(&frame, &expected_frame) &&
           Text(Control(window, kInputControl)).empty() &&
           Text(Control(window, kMessagesControl)).empty() &&
           Text(window).find(L"Changed startup default") != std::wstring::npos;
  });
  peers[2].Stop(true);
  peers[2].Start(exe);
  Wait("Remembering the return to normal mode", [&] {
    HWND hwnd = peers[2].Window();
    RECT frame{};
    return hwnd && GetDlgItem(hwnd, kStatusControl) && !IsZoomed(hwnd) &&
           GetWindowRect(hwnd, &frame) && EqualRect(&frame, &expected_frame);
  });
  if (secondary != monitors.end()) {
    // A zoomed window can move between monitors without entering a drag loop.
    auto primary = std::find_if(monitors.begin(), monitors.end(),
                                [](auto const& m) { return m.primary; });
    auto const area = primary->work_area;
    HWND hwnd = peers[2].Window();
    Call(hwnd, WM_SYSCOMMAND, SC_MAXIMIZE);
    Require(SetWindowPos(hwnd, nullptr, area.x, area.y, area.width, area.height,
                         SWP_NOZORDER) &&
                IsZoomed(hwnd),
            "Could not move maximized window");
    auto moved_to = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL);
    Require(moved_to && moved_to != saved_monitor,
            "Maximized window stayed on the first monitor");
    peers[2].Stop(true);
    peers[2].Start(exe);
    Wait("Restoring a window moved while maximized", [&] {
      HWND fresh = peers[2].Window();
      return fresh && GetDlgItem(fresh, kStatusControl) && IsZoomed(fresh) &&
             MonitorFromWindow(fresh, MONITOR_DEFAULTTONULL) == moved_to;
    });
  }
  peers[2].Stop(true);
  for (auto const& peer : peers) {
    Require(!std::filesystem::exists(peer.profile / L"user.bin"),
            "Chat wrote a business USER file");
    Require(!std::filesystem::exists(peer.profile / L"transport" / L"user.bin"),
            "Chat transport wrote replication USER");
    Require(std::filesystem::exists(peer.profile / L"local" / L"user.bin"),
            "Chat did not persist device-local UI state");
    Require(!std::filesystem::exists(peer.profile / L"root.id"),
            "Chat wrote an application-root sidecar");
  }
  std::cout
      << "PASS: generic native controls, CLI host/client, Copy, event-driven "
         "Unicode three peers, RAM rejoin, LOCAL restore, clean shutdown"
      << std::endl;
  CoUninitialize();
  return 0;
}
