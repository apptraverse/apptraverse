#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_application_host.h"
#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include "apptraverse/single_file_user_storage.h"
#include "common/calendar_model.h"

#ifdef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
#include "calendar_app_graph.h"
#else
#include "embedded_calendar_supply.h"
#endif

namespace apptraverse::example::calendar {
namespace {

constexpr UINT kTrayMessage = WM_APP + 62;
constexpr UINT_PTR kClockTimer = 17;
constexpr UINT_PTR kShellSubclass = 1;

enum TrayAction : unsigned { kShowCalendar = 1, kToggleWidget, kRefreshCalendar, kExit };

HWND WindowHandle(ui::UiDesktopWindow const& window) {
  return static_cast<HWND>(window.presenter->NativeChildParentHandle());
}

bool IsMeetingUrl(std::string const& url) {
  constexpr std::string_view scheme = "https://";
  return url.size() > scheme.size() && url.size() <= 4096 &&
         std::equal(scheme.begin(), scheme.end(), url.begin(), [](char expected, char actual) {
           if (actual >= 'A' && actual <= 'Z') actual = static_cast<char>(actual + ('a' - 'A'));
           return expected == actual;
         }) &&
         std::none_of(url.begin(), url.end(), [](unsigned char c) {
           return c <= ' ' || c == 127;
         });
}

class CalendarShell {
 public:
  explicit CalendarShell(ApplicationModelRuntime& runtime) : runtime_{runtime} {}

  void Attach(CalendarApplication const& app) {
    main_ = WindowHandle(*app.main_window);
    widget_ = WindowHandle(*app.widget_window);
    taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");
    if (!SetWindowSubclass(main_, Subclass, kShellSubclass,
                           reinterpret_cast<DWORD_PTR>(this))) {
      FatalWin32("SetWindowSubclass Calendar shell", GetLastError());
    }
    ShowWindow(main_, SW_SHOW);
    SetForegroundWindow(main_);
    AddTrayIcon();
    ArmClock();
  }

  void OnClose(ae::ObjId window_id, CalendarApplication const& app) {
    if (window_id == app.widget_window.id()) {
      RequestWindowAction(CalendarWindowAction::HideWidget);
    } else if (has_icon_) {
      RequestWindowAction(CalendarWindowAction::HideCalendar);
    } else {
      runtime_.RequestStop();
    }
  }

  void ApplyVisibility(CalendarWindowVisibility visibility) {
    if (visibility.main != published_visibility_.main) {
      ShowWindow(main_, visibility.main ? SW_RESTORE : SW_HIDE);
      if (visibility.main) SetForegroundWindow(main_);
    }
    if (visibility.widget != published_visibility_.widget) {
      ShowWindow(widget_, visibility.widget ? SW_SHOWNOACTIVATE : SW_HIDE);
    }
    published_visibility_ = visibility;
  }

  void PresentReminder(CalendarApplication const& app) {
    if (app.status == CalendarStatus::Disconnected || app.status == CalendarStatus::Reconnect ||
        app.status == CalendarStatus::AuthorizationFailed) {
      active_reminder_url_.clear();
      return;
    }
    if (app.reminder_id.empty() || app.reminder_id == displayed_reminder_) return;
    displayed_reminder_ = app.reminder_id;
    active_reminder_url_ = app.reminder_url;
    if (!has_icon_) return;
    auto data = NotificationData();
    data.uFlags = NIF_INFO;
    data.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
    CopyText(data.szInfoTitle, L"Upcoming meeting");
    CopyText(data.szInfo, ui::windows::Utf8ToWide(app.reminder_title));
    Shell_NotifyIconW(NIM_MODIFY, &data);
  }

 private:
  template <std::size_t size>
  static void CopyText(wchar_t (&destination)[size], std::wstring_view source) {
    std::copy_n(source.begin(), std::min(source.size(), size - 1), destination);
  }

  NOTIFYICONDATAW NotificationData() const {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = main_;
    data.uID = 1;
    return data;
  }

  void AddTrayIcon() {
    auto data = NotificationData();
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    data.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    data.uCallbackMessage = kTrayMessage;
    CopyText(data.szTip, L"Google Calendar");
    has_icon_ = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
    if (has_icon_) {
      data.uVersion = NOTIFYICON_VERSION_4;
      Shell_NotifyIconW(NIM_SETVERSION, &data);
    } else if (!published_visibility_.main) {
      RequestWindowAction(CalendarWindowAction::ShowCalendar);
    }
  }

  void ArmClock() const {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    auto const milliseconds = (60u - now.wSecond) * 1000u - now.wMilliseconds;
    if (SetTimer(main_, kClockTimer, milliseconds, nullptr) == 0) {
      FatalWin32("SetTimer Calendar clock", GetLastError());
    }
  }

  void Tick() {
    proxy_.Invoke(kCalendarRootId, &CalendarApplication::AdvanceClock);
    ArmClock();
  }

  void Refresh() {
    proxy_.Invoke(kCalendarRootId, &CalendarApplication::Submit, CalendarCommand::Refresh);
  }

  void ShowCalendar() {
    if (published_visibility_.main) {
      ShowWindow(main_, SW_RESTORE);
      SetForegroundWindow(main_);
    }
    RequestWindowAction(CalendarWindowAction::ShowCalendar);
  }

  void RequestWindowAction(CalendarWindowAction action) {
    proxy_.Invoke(kCalendarRootId, &CalendarApplication::RequestWindowAction, action);
  }

  void OpenTrayMenu() {
    auto menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, kShowCalendar, L"Open calendar");
    AppendMenuW(menu, MF_STRING, kToggleWidget,
                published_visibility_.widget ? L"Hide widget" : L"Show widget");
    AppendMenuW(menu, MF_STRING, kRefreshCalendar, L"Refresh events");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kExit, L"Exit");
    POINT cursor{};
    GetCursorPos(&cursor);
    SetForegroundWindow(main_);
    auto const choice = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD,
                                       cursor.x, cursor.y, 0, main_, nullptr);
    DestroyMenu(menu);
    PostMessageW(main_, WM_NULL, 0, 0);
    switch (choice) {
      case kShowCalendar: ShowCalendar(); break;
      case kToggleWidget: RequestWindowAction(CalendarWindowAction::ToggleWidget); break;
      case kRefreshCalendar: Refresh(); break;
      case kExit: runtime_.RequestStop(); break;
    }
  }

  LRESULT OnMessage(HWND window, UINT message, WPARAM word, LPARAM parameter) {
    if (taskbar_created_ && message == taskbar_created_) AddTrayIcon();
    if (message == WM_NCDESTROY) {
      KillTimer(window, kClockTimer);
      if (has_icon_) {
        auto data = NotificationData();
        Shell_NotifyIconW(NIM_DELETE, &data);
      }
      RemoveWindowSubclass(window, Subclass, kShellSubclass);
      has_icon_ = false;
      main_ = nullptr;
    } else if (message == WM_TIMER && word == kClockTimer) {
      Tick();
      return 0;
    } else if (message == WM_TIMECHANGE ||
               (message == WM_POWERBROADCAST && word == PBT_APMRESUMEAUTOMATIC)) {
      Tick();
      Refresh();
    } else if (message == kTrayMessage) {
      switch (LOWORD(parameter)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
        case WM_LBUTTONUP: ShowCalendar(); break;
        case WM_CONTEXTMENU:
        case WM_RBUTTONUP: OpenTrayMenu(); break;
        case NIN_BALLOONUSERCLICK:
          if (IsMeetingUrl(active_reminder_url_)) {
            auto url = ui::windows::Utf8ToWide(active_reminder_url_);
            ShellExecuteW(window, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
          } else {
            ShowCalendar();
          }
          break;
      }
      return 0;
    }
    return DefSubclassProc(window, message, word, parameter);
  }

  static LRESULT CALLBACK Subclass(HWND window, UINT message, WPARAM word,
                                   LPARAM parameter, UINT_PTR, DWORD_PTR data) {
    return reinterpret_cast<CalendarShell*>(data)->OnMessage(window, message, word, parameter);
  }

  ApplicationModelRuntime& runtime_;
  ModelObjectProxy proxy_{[this](auto work) { runtime_.Post(std::move(work)); }};
  HWND main_{};
  HWND widget_{};
  UINT taskbar_created_{};
  bool has_icon_{};
  CalendarWindowVisibility published_visibility_;
  std::string displayed_reminder_;
  std::string active_reminder_url_;
};

#ifndef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
std::filesystem::path DefaultProfile() {
  DWORD const required = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
  if (required == 0) return {};
  std::wstring directory(required, L'\0');
  DWORD const size = GetEnvironmentVariableW(L"LOCALAPPDATA", directory.data(), required);
  if (size == 0 || size >= required) return {};
  directory.resize(size);
  return std::filesystem::path{directory} / "AppTraverse" / "CalendarPrototype";
}
#endif

int RunCalendar(bool demo, std::filesystem::path const& profile) {
  ui::windows::EnsureWinProcessDpiAwareness();
  auto const startup_environment = ui::windows::WinUiEnvironment{nullptr}.snapshot();
  ApplicationModelRuntime runtime;
  CalendarService service([&runtime](CalendarSnapshot snapshot) {
    runtime.Post([snapshot = std::move(snapshot)](ae::Domain& domain) mutable {
      domain.Find(kCalendarRootId).as<CalendarApplication>()->Receive(std::move(snapshot));
    });
  }, demo);
  CalendarShell shell{runtime};
  int result = 1;
  windows::WinApplicationHostCallbacks callbacks;
  callbacks.run_model = [&](ApplicationPublishedCallback publish) {
    ae::RamDomainStorage user, local;
    auto const local_profile = profile.empty() ? std::filesystem::path{} : profile / "local";
#ifndef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
    if (!local_profile.empty() && !LoadUserStorageFile(local, local_profile)) {
      WriteFatalStderr("Could not load Calendar device state\n");
      return;
    }
#endif
    ApplicationModelSessionHooks<CalendarApplication> hooks;
    hooks.prepare = [&service, &startup_environment](CalendarApplication& root) {
      root.Prepare([&service](auto command) { service.Submit(command); });
      root.main_window->device_state->ObserveEnvironment(startup_environment,
                                                          ui::UiEnvironmentReason::kStartup);
    };
    hooks.persist = [&](CalendarApplication& root) {
      if (local_profile.empty()) return 0;
      // Device placement is the only persistent graph saved here. Calendar data
      // stays in this session, and the credentials have their own OS store.
      auto const& device = root.main_window->device_state;
      ae::DomainGraph graph{device.domain()};
      auto const saved = graph.SaveRoot(device.cached(), device.id());
      if (saved.IsErr() || !SaveUserStorageFile(local, local_profile)) {
        WriteFatalStderr("Could not save Calendar device state\n");
        return 1;
      }
      return 0;
    };
#ifdef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
    ae::RamDomainStorage backing;
    BuildCalendarSupply(backing);
    result = RunClientLocalApplicationModelSession(user, local, backing, {}, kCalendarRootId,
                                                   runtime, std::move(publish), hooks);
#else
    result = RunEmbeddedApplicationModelSession(user, local,
        embedded_distilled::calendar::kEmbeddedGraph, runtime, std::move(publish), hooks);
#endif
  };
  callbacks.request_stop = [&] { runtime.RequestStop(); };
  callbacks.on_desktop_window_close = [&](ae::Obj& root, ae::Obj& closed, ModelObjectProxy&) {
    shell.OnClose(closed.obj_id, static_cast<CalendarApplication&>(root));
  };
  callbacks.after_initial = [&](ae::Obj& root) {
    auto& app = static_cast<CalendarApplication&>(root);
    shell.Attach(app);
    shell.ApplyVisibility(app.visibility);
    shell.PresentReminder(app);
  };
  callbacks.after_incremental = [&](ae::Obj& root) {
    auto& app = static_cast<CalendarApplication&>(root);
    shell.ApplyVisibility(app.visibility);
    shell.PresentReminder(app);
  };
  windows::WinApplicationHost host(runtime,
      {L"AppTraverseCalendarLoading", L"Google Calendar", L"Opening calendar", 200, 190, 320, 95},
      std::move(callbacks));
  host.Run();
  return result;
}

}  // namespace
}  // namespace apptraverse::example::calendar

int wmain(int argc, wchar_t** argv) {
  using namespace apptraverse;
  using namespace apptraverse::example::calendar;
  EnsureCoreObjectRegistration();
  ui::windows::EnsureWinControlPresenterRegistration();
  RegisterCalendarModel();

  bool demo = false;
  std::filesystem::path profile;
  for (int i = 1; i < argc; ++i) {
    std::wstring_view const option{argv[i]};
    if (option == L"--demo") {
      demo = true;
#ifdef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
    } else if (option == L"--distill-only" && i + 1 == argc - 1) {
      return WriteCalendarSupply(std::filesystem::path{argv[i + 1]}) ? 0 : 1;
#endif
    } else if (option == L"--state-dir" && i + 1 < argc) {
      profile = argv[++i];
    } else {
      WriteFatalStderr("Unknown Calendar argument\n");
      return 1;
    }
  }
#ifdef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
  if (!profile.empty()) profile /= "debug-run-" + std::to_string(ae::ObjId::GenerateUnique().id());
#else
  if (profile.empty() && !demo) profile = DefaultProfile();
#endif
  FreeConsole();
  return RunCalendar(demo, profile);
}
