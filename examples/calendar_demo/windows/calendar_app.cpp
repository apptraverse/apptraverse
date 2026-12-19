#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_application_host.h"
#include "apptraverse/platform/windows/win_notification_area.h"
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

enum TrayAction : unsigned { kShowCalendar = 1, kToggleWidget, kRefreshCalendar, kExit, kPinWidget };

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
    auto* widget_presenter = ui::windows::WinDesktopWindowPresenter::FromNativeWindow(widget_);
    widget_presenter->SetPresentationContentFit(420);
    widget_presenter->SetPresentationBackdrop(ui::windows::WinWindowBackdrop::kBlurred);
    list_ = GetDlgItem(main_, 105);
    clock_ = GetDlgItem(widget_, 106);
    if (!SetWindowSubclass(list_, ListSubclass, kShellSubclass, reinterpret_cast<DWORD_PTR>(this)) ||
        !SetWindowSubclass(clock_, ClockSubclass, kShellSubclass, reinterpret_cast<DWORD_PTR>(this))) {
      FatalWin32("SetWindowSubclass Calendar controls", GetLastError());
    }
    SendMessageW(clock_, WM_SETFONT, SendMessageW(clock_, WM_GETFONT, 0, 0), TRUE);
    taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");
    if (!SetWindowSubclass(main_, Subclass, kShellSubclass,
                           reinterpret_cast<DWORD_PTR>(this))) {
      FatalWin32("SetWindowSubclass Calendar shell", GetLastError());
    }
    if (!SetWindowSubclass(widget_, Subclass, kShellSubclass, reinterpret_cast<DWORD_PTR>(this))) {
      FatalWin32("SetWindowSubclass Calendar widget", GetLastError());
    }
    ShowWindow(main_, SW_SHOW);
    SetForegroundWindow(main_);
    AddTrayIcon();
    ArmClock();
  }

  void ApplySettings(CalendarApplication const& app) {
    auto const next = app.local.preferences->value;
    auto const previous = settings_;
    settings_ = next;
    auto const count = SendMessageW(list_, LB_GETCOUNT, 0, 0);
    if (list_replaced_ && count > 0) {
      list_replaced_ = false;
      restoring_scroll_ = true;
      SendMessageW(list_, LB_SETTOPINDEX, std::min<LRESULT>(app.local.view->top_row, count - 1), 0);
      restoring_scroll_ = false;
    }
    if (!settings_initialized_ || previous.pinned != next.pinned) {
      ui::windows::WinDesktopWindowPresenter::FromNativeWindow(widget_)
          ->SetPresentationTopmost(next.pinned);
    }
    if (!settings_initialized_) {
      if (next.main_visible && next.main_maximized) ShowWindow(main_, SW_MAXIMIZE);
      if (next.widget_visible && next.widget_maximized) ShowWindow(widget_, SW_MAXIMIZE);
    }
    settings_initialized_ = true;
  }

  void OnClose(ae::ObjId window_id, CalendarApplication const& app) {
    if (window_id == app.widget_window.id()) {
      RequestWindowAction(CalendarWindowAction::HideWidget);
    } else if (tray_.available()) {
      RequestWindowAction(CalendarWindowAction::HideCalendar);
    } else {
      runtime_.RequestStop();
    }
  }

  void ApplyVisibility(CalendarWindowVisibility visibility) {
    if (!visibility.main && !tray_.available()) {
      RequestWindowAction(CalendarWindowAction::ShowCalendar);
      visibility.main = true;
    }
    if (visibility.main != published_visibility_.main) {
      ShowWindow(main_, visibility.main ? (settings_.main_maximized ? SW_MAXIMIZE : SW_RESTORE) : SW_HIDE);
      if (visibility.main) SetForegroundWindow(main_);
    }
    if (visibility.widget != published_visibility_.widget) {
      ShowWindow(widget_, visibility.widget ? (settings_.widget_maximized ? SW_MAXIMIZE : SW_SHOWNOACTIVATE) : SW_HIDE);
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
    tray_.Notify(settings_.language == 1 ? L"Ближайшая встреча" : L"Upcoming meeting",
                 ui::windows::Utf8ToWide(app.reminder_title));
  }

 private:
  void SetPreference(CalendarSetting setting, int value) {
    proxy_.Invoke(kCalendarRootId, &CalendarApplication::SetPreference, setting, value);
  }

  void AddTrayIcon() {
    if (!tray_.Install(main_, 1, kTrayMessage, LoadIconW(nullptr, MAKEINTRESOURCEW(32512)),
                       L"Google Calendar") && !published_visibility_.main) {
      RequestWindowAction(CalendarWindowAction::ShowCalendar);
    }
  }

  void ArmClock() const {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    auto const milliseconds = 1000u - now.wMilliseconds;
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
      ShowWindow(main_, settings_.main_maximized ? SW_MAXIMIZE : SW_RESTORE);
      SetForegroundWindow(main_);
    }
    RequestWindowAction(CalendarWindowAction::ShowCalendar);
  }

  void RequestWindowAction(CalendarWindowAction action) {
    proxy_.Invoke(kCalendarRootId, &CalendarApplication::RequestWindowAction, action);
  }

  void OpenTrayMenu() {
    bool const ru = settings_.language == 1;
    std::array const items{
        ui::windows::WinTrayMenuItem{kShowCalendar, ru ? L"Открыть календарь" : L"Open calendar"},
        ui::windows::WinTrayMenuItem{kToggleWidget,
            published_visibility_.widget ? (ru ? L"Скрыть виджет" : L"Hide widget")
                                         : (ru ? L"Показать виджет" : L"Show widget")},
        ui::windows::WinTrayMenuItem{kPinWidget, ru ? L"Виджет поверх всех окон" : L"Keep widget on top",
                                    settings_.pinned},
        ui::windows::WinTrayMenuItem{kRefreshCalendar, ru ? L"Обновить события" : L"Refresh events"},
        ui::windows::WinTrayMenuItem{0, nullptr},
        ui::windows::WinTrayMenuItem{kExit, ru ? L"Выход" : L"Exit"}};
    POINT cursor{};
    if (GetCursorPos(&cursor)) {
      auto const choice = tray_.ShowMenu(items, cursor);
      if (choice) RunTrayAction(choice);
    }
  }

  void RunTrayAction(unsigned choice) {
    switch (choice) {
      case kShowCalendar: ShowCalendar(); break;
      case kToggleWidget: RequestWindowAction(CalendarWindowAction::ToggleWidget); break;
      case kRefreshCalendar: Refresh(); break;
      case kPinWidget: SetPreference(CalendarSetting::PinWidget, !settings_.pinned); break;
      case kExit: runtime_.RequestStop(); break;
    }
  }

  LRESULT OnMessage(HWND window, UINT message, WPARAM word, LPARAM parameter) {
    if (message == WM_SIZE && settings_initialized_ && word != SIZE_MINIMIZED) {
      SetPreference(window == main_ ? CalendarSetting::MainMaximized : CalendarSetting::WidgetMaximized,
                    word == SIZE_MAXIMIZED);
    }
    if (window == widget_) {
      if (message == WM_NCDESTROY) RemoveWindowSubclass(window, Subclass, kShellSubclass);
      return DefSubclassProc(window, message, word, parameter);
    }
    if (message == WM_COMMAND && parameter == 0 && LOWORD(word) >= kShowCalendar && LOWORD(word) <= kPinWidget) {
      RunTrayAction(LOWORD(word));
      return 0;
    }
    if (taskbar_created_ && message == taskbar_created_) AddTrayIcon();
    if (message == WM_NCDESTROY) {
      KillTimer(window, kClockTimer);
      tray_.Remove();
      RemoveWindowSubclass(window, Subclass, kShellSubclass);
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

  static LRESULT CALLBACK ClockSubclass(HWND window, UINT message, WPARAM word,
                                       LPARAM parameter, UINT_PTR, DWORD_PTR data) {
    auto& shell = *reinterpret_cast<CalendarShell*>(data);
    if (message == WM_SETFONT && word) {
      LOGFONTW spec{};
      if (GetObjectW(reinterpret_cast<HFONT>(word), sizeof(spec), &spec) != sizeof(spec)) {
        FatalWin32("GetObjectW Calendar clock font", GetLastError());
      }
      spec.lfHeight *= 2;
      spec.lfWidth = 0;
      auto large = CreateFontIndirectW(&spec);
      if (!large) FatalWin32("CreateFontIndirectW Calendar clock", GetLastError());
      auto const result = DefSubclassProc(window, message, reinterpret_cast<WPARAM>(large), parameter);
      if (shell.clock_font_) DeleteObject(shell.clock_font_);
      shell.clock_font_ = large;
      return result;
    }
    if (message == WM_NCDESTROY) {
      RemoveWindowSubclass(window, ClockSubclass, kShellSubclass);
      auto const result = DefSubclassProc(window, message, word, parameter);
      if (shell.clock_font_) DeleteObject(std::exchange(shell.clock_font_, nullptr));
      return result;
    }
    return DefSubclassProc(window, message, word, parameter);
  }

  static LRESULT CALLBACK ListSubclass(HWND window, UINT message, WPARAM word,
                                      LPARAM parameter, UINT_PTR, DWORD_PTR data) {
    auto& shell = *reinterpret_cast<CalendarShell*>(data);
    if (message == WM_NCDESTROY) RemoveWindowSubclass(window, ListSubclass, kShellSubclass);
    if (message == LB_RESETCONTENT) shell.list_replaced_ = true;
    auto const result = DefSubclassProc(window, message, word, parameter);
    if (!shell.restoring_scroll_ && !shell.list_replaced_ && (message == WM_MOUSEWHEEL || message == WM_VSCROLL ||
        message == WM_KEYDOWN || message == LB_SETTOPINDEX)) {
      shell.proxy_.Invoke(kCalendarRootId, &CalendarApplication::SetListTop,
                          static_cast<int>(SendMessageW(window, LB_GETTOPINDEX, 0, 0)));
    }
    return result;
  }

  ApplicationModelRuntime& runtime_;
  ModelObjectProxy proxy_{[this](auto work) { runtime_.Post(std::move(work)); }};
  HWND main_{};
  HWND widget_{};
  HWND list_{}, clock_{};
  HFONT clock_font_{};
  bool list_replaced_{true}, restoring_scroll_{};
  UINT taskbar_created_{};
  ui::windows::WinNotificationArea tray_;
  CalendarWindowVisibility published_visibility_;
  CalendarPreferences settings_;
  bool settings_initialized_{};
  std::string displayed_reminder_;
  std::string active_reminder_url_;
};

int RunCalendar(std::filesystem::path const& local_profile) {
  ui::windows::EnsureWinProcessDpiAwareness();
  auto const startup_environment = ui::windows::WinUiEnvironment{nullptr}.snapshot();
  ApplicationModelRuntime runtime;
  CalendarService service([&runtime](CalendarSnapshot snapshot) {
    runtime.Post([snapshot = std::move(snapshot)](ae::Domain& domain) mutable {
      domain.Find(kCalendarRootId).as<CalendarApplication>()->Receive(std::move(snapshot));
    });
  });
  CalendarShell shell{runtime};
  int result = 1;
  windows::WinApplicationHostCallbacks callbacks;
  callbacks.run_model = [&](ApplicationPublishedCallback publish) {
    ae::RamDomainStorage user, local;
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
      // Save only the LOCAL roots. Calendar data stays in this session and
      // credentials have their own OS store.
      auto const& device = root.main_window->device_state;
      ae::DomainGraph graph{device.domain()};
      auto const saved = graph.SaveRoot(device.cached(), device.id());
      ae::DomainGraph settings_graph{root.local.preferences.domain()};
      auto const settings_saved = settings_graph.SaveRoot(root.local.preferences.cached(), root.local.preferences.id());
      ae::DomainGraph view_graph{root.local.view.domain()};
      auto const view_saved = view_graph.SaveRoot(root.local.view.cached(), root.local.view.id());
      if (saved.IsErr() || settings_saved.IsErr() || view_saved.IsErr() ||
          !SaveUserStorageFile(local, local_profile)) {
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
    shell.ApplySettings(app);
    shell.ApplyVisibility(app.visibility);
    shell.PresentReminder(app);
  };
  callbacks.after_incremental = [&](ae::Obj& root) {
    auto& app = static_cast<CalendarApplication&>(root);
    shell.ApplySettings(app);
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

#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
int wmain(int argc, wchar_t** argv) {
#else
int wmain() {
#endif
  using namespace apptraverse;
  using namespace apptraverse::example::calendar;
  EnsureCoreObjectRegistration();
  ui::windows::EnsureWinControlPresenterRegistration();
  RegisterCalendarModel();

  std::filesystem::path local_profile;
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
  if (argc == 3 && std::wstring_view{argv[1]} == L"--state-dir") {
    auto profile = std::filesystem::path{argv[2]};
#ifdef APPTRAVERSE_CALENDAR_DEBUG_SUPPLY
    profile /= "debug-run-" + std::to_string(ae::ObjId::GenerateUnique().id());
#endif
    local_profile = profile / "local";
  } else if (argc != 1) {
    WriteFatalStderr("Invalid Calendar fixture arguments\n");
    return 1;
  }
#elif !defined(APPTRAVERSE_CALENDAR_DEBUG_SUPPLY)
  auto standard_profile = DesktopProfileDirectory("CalendarPrototype", DesktopProfileKind::Local);
  if (!standard_profile) {
    WriteFatalStderr("Could not resolve Calendar's Windows application data folder\n");
    return 1;
  }
  local_profile = std::move(*standard_profile);
#endif
  FreeConsole();
  return RunCalendar(local_profile);
}
