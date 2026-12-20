#import "CalendarMacBridge.h"

#include <atomic>
#include <cstdlib>
#include <filesystem>

#include "apptraverse/desktop_profile.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/macos/macos_application_bridge.h"
#include "apptraverse/single_file_user_storage.h"
#include "common/calendar_model.h"
#include "calendar_presenters.h"
#include "calendar_app_graph.h"
#if !defined(APPTRAVERSE_CALENDAR_MAC_DEBUG)
#include "embedded_calendar_macos_supply.h"
#endif

using namespace apptraverse;
using namespace apptraverse::example::calendar;

@interface ATMacCalendarRow ()
@property(nonatomic, readwrite) uint64_t identity;
@property(nonatomic, readwrite) NSString* title;
@end
@implementation ATMacCalendarRow
@end

@interface ATMacCalendarChoice ()
@property(nonatomic, readwrite) uint64_t identity;
@property(nonatomic, readwrite) uint64_t parent;
@property(nonatomic, readwrite) uint32_t control;
@property(nonatomic, readwrite) NSString* title;
@property(nonatomic, readwrite) NSArray<NSString*>* items;
@property(nonatomic, readwrite) NSInteger selected;
@end
@implementation ATMacCalendarChoice
@end

@interface ATMacCalendarState ()
@property(nonatomic, readwrite) uint64_t mainToken, widgetToken, reminderSequence;
@property(nonatomic, readwrite) uint32_t statusControl, clockControl, meetingControl, listControl;
@property(nonatomic, readwrite) BOOL mainVisible, widgetVisible, mainMaximized, widgetMaximized, pinned;
@property(nonatomic, readwrite) BOOL refreshEnabled;
@property(nonatomic, readwrite) NSInteger language, theme, horizon, period, status, meetingCount, topRow;
@property(nonatomic, readwrite) int64_t lastSync;
@property(nonatomic, readwrite) NSString* topMeeting;
@property(nonatomic, readwrite) NSString *statusText, *clockText, *nextMeetingText, *reminderTitle, *reminderURL;
@property(nonatomic, readwrite) NSArray<ATMacCalendarChoice*>* choices;
@property(nonatomic, readwrite) NSArray<ATMacCalendarRow*>* rows;
@end
@implementation ATMacCalendarState
@end

namespace {

NSString* NativeText(std::string const& utf8) {
  NSString* result = [[NSString alloc] initWithBytes:utf8.data()
      length:utf8.size() encoding:NSUTF8StringEncoding];
  if (!result) {
    WriteFatalStderr("Could not present UTF-8 Calendar text\n");
    std::abort();
  }
  return result;
}

DesktopProfileDirectories ProfileDirectories(NSString* supplied) {
  if (!supplied) {
    if (auto profile = ResolveDesktopProfile(kCalendarProfileName)) return *profile;
  } else if (char const* path = supplied.fileSystemRepresentation; path) {
    std::filesystem::path user{path};
    if (user.is_absolute()) return {user, user / "local"};
  }
  WriteFatalStderr("Could not resolve Calendar's macOS Application Support directory\n");
  std::abort();
}

ATMacCalendarState* ProjectCalendar(CalendarApplication& calendar) {
  auto* result = [ATMacCalendarState new];
  result.mainToken = reinterpret_cast<uintptr_t>(&*calendar.main_window->presenter);
  result.widgetToken = reinterpret_cast<uintptr_t>(&*calendar.widget_window->presenter);
  auto const& options = calendar.local.preferences->value;
  result.mainVisible = calendar.visibility.main;
  result.widgetVisible = calendar.visibility.widget;
  result.mainMaximized = options.main_maximized;
  result.widgetMaximized = options.widget_maximized;
  result.pinned = options.pinned;
  result.refreshEnabled = calendar.controls.refresh->enabled();
  result.language = options.language;
  result.theme = calendar.main_window->device_state->appearance.soften_dark
      ? 3 : static_cast<int>(options.theme);
  result.horizon = calendar.local.view->horizon_index;
  result.period = calendar.local.view->period_index;
  result.topRow = calendar.local.view->top_row;
  result.topMeeting = NativeText(calendar.local.view->top_meeting);
  result.status = static_cast<int>(calendar.status);
  result.meetingCount = calendar.controls.meetings->rows.size();
  result.lastSync = calendar.user_state->last_sync_unix_seconds;
  result.statusText = NativeText(calendar.controls.status_text->text);
  result.clockText = NativeText(calendar.controls.clock_text->text);
  result.nextMeetingText = NativeText(calendar.controls.next_meeting_text->text);
  auto const& reminder = calendar.session;
  if (!reminder.reminder_id.empty() && calendar.status != CalendarStatus::Disconnected &&
      calendar.status != CalendarStatus::Reconnect && calendar.status != CalendarStatus::AuthorizationFailed) {
    result.reminderSequence = reminder.reminder_sequence;
    result.reminderTitle = NativeText(reminder.reminder_title);
    result.reminderURL = NativeText(reminder.reminder_url);
  } else {
    result.reminderTitle = @"";
    result.reminderURL = @"";
  }

  bool const russian = options.language == 1;
  auto choice = [&](CalendarMacChoicePresenter& presenter) {
    auto& model = static_cast<CalendarChoice&>(*presenter.container);
    auto* state = [ATMacCalendarChoice new];
    state.identity = model.obj_id.id();
    state.parent = reinterpret_cast<uintptr_t>(&*presenter.window_presenter);
    state.control = presenter.control_id;
    switch (model.setting) {
      case CalendarSetting::Language: state.title = russian ? @"Язык" : @"Language"; break;
      case CalendarSetting::Theme: state.title = russian ? @"Тема" : @"Theme"; break;
      case CalendarSetting::Horizon: state.title = russian ? @"Период" : @"Horizon"; break;
      case CalendarSetting::Period: state.title = russian ? @"События" : @"Events"; break;
      default: std::abort();
    }
    state.selected = model.selection_index;
    auto* items = [NSMutableArray arrayWithCapacity:model.rows.size()];
    for (auto const& label : presenter.ResolveListRowPrimaryTexts(options.language)) {
      [items addObject:NativeText(label)];
    }
    state.items = [items copy];
    return state;
  };
  auto* choices = [NSMutableArray arrayWithCapacity:4];
  auto* rows = [NSMutableArray arrayWithCapacity:result.meetingCount];
  for (auto const& entry : calendar.presenters) {
    if (entry->GetClassId() == CalendarMacChoicePresenter::kClassId) {
      [choices addObject:choice(static_cast<CalendarMacChoicePresenter&>(*entry))];
    } else if (entry->GetClassId() == CalendarMacTextPresenter::kClassId) {
      auto& presenter = static_cast<CalendarMacTextPresenter&>(*entry);
      if (presenter.control.id() == calendar.controls.status_text.id()) result.statusControl = presenter.control_id;
      if (presenter.control.id() == calendar.controls.clock_text.id()) result.clockControl = presenter.control_id;
      if (presenter.control.id() == calendar.controls.next_meeting_text.id()) result.meetingControl = presenter.control_id;
    } else if (entry->GetClassId() == CalendarMacMeetingListPresenter::kClassId) {
      auto& presenter = static_cast<CalendarMacMeetingListPresenter&>(*entry);
      result.listControl = presenter.control_id;
      for (auto const& row : presenter.container->rows) {
        auto* state = [ATMacCalendarRow new];
        state.identity = row.id().id();
        state.title = NativeText(presenter.ResolveListRowPrimaryText(row, options.language));
        [rows addObject:state];
      }
    }
  }
  result.choices = [choices copy];
  result.rows = [rows copy];
  return result;
}

bool SaveRoot(auto const& root, char const* failure) {
  ae::DomainGraph graph{root.domain()};
  if (!graph.SaveRoot(root.cached(), root.id()).IsErr()) return true;
  WriteFatalStderr(failure);
  return false;
}

struct CalendarMacSession {
  DesktopProfileDirectories profile;
  ApplicationModelRuntime runtime;
  ModelObjectProxy proxy{[this](auto work) { runtime.Post(std::move(work)); }};
  std::atomic_bool clock_pending{false};

  void Tick() {
    // Advancing uses the current wall time, so pending ticks can share one model command.
    if (clock_pending.exchange(true)) return;
    bool const accepted = runtime.TryPost([this](ae::Domain& domain) {
      domain.Find(kCalendarRootId).as<CalendarApplication>()->AdvanceClock();
      clock_pending.store(false);
    });
    if (!accepted) clock_pending.store(false);
  }

  int Run(ApplicationPublishedCallback publish, ui::UiDeviceEnvironment const& startup) {
    ae::RamDomainStorage user, local;
#if !defined(APPTRAVERSE_CALENDAR_MAC_DEBUG)
    if (!LoadUserStorageFile(user, profile.user)) {
      WriteFatalStderr("Could not read or decode Calendar USER user.bin\n");
      return 1;
    }
    if (!LoadUserStorageFile(local, profile.local)) {
      WriteFatalStderr("Could not read or decode Calendar LOCAL local/user.bin\n");
      return 1;
    }
    if (!ValidateCalendarPartitions(user, local)) {
      WriteFatalStderr("Invalid Calendar S0 USER or LOCAL partition\n");
      return 1;
    }
#endif
    CalendarService service([this](CalendarSnapshot snapshot) {
      runtime.Post([snapshot = std::move(snapshot)](ae::Domain& domain) mutable {
        domain.Find(kCalendarRootId).as<CalendarApplication>()->Receive(std::move(snapshot));
      });
    });
    ApplicationModelSessionHooks<CalendarApplication> hooks;
    hooks.prepare = [&](CalendarApplication& calendar) {
      calendar.Prepare([&service](auto command) { service.Submit(command); });
      calendar.main_window->device_state->ObserveEnvironment(startup, ui::UiEnvironmentReason::kStartup);
    };
#if defined(APPTRAVERSE_CALENDAR_MAC_DEBUG)
    hooks.persist = [](CalendarApplication&) { return 0; };
    ae::RamDomainStorage backing;
    BuildMacCalendarSupply(backing);
    return RunClientLocalApplicationModelSession(user, local, backing,
        CollectMacCalendarSupplyConstantIds(backing), kCalendarRootId, runtime,
        std::move(publish), hooks);
#else
    hooks.persist = [&](CalendarApplication& calendar) {
      bool user_saved = SaveRoot(calendar.user_state, "Could not serialize Calendar USER state\n");
      if (user_saved && !SaveUserStorageFile(user, profile.user)) {
        WriteFatalStderr("Could not write Calendar USER user.bin\n");
        user_saved = false;
      }
      bool local_saved = SaveRoot(calendar.main_window->device_state,
          "Could not serialize Calendar LOCAL device state\n") &&
          SaveRoot(calendar.local.preferences, "Could not serialize Calendar LOCAL preferences\n") &&
          SaveRoot(calendar.local.view, "Could not serialize Calendar LOCAL view state\n");
      if (local_saved && !SaveUserStorageFile(local, profile.local)) {
        WriteFatalStderr("Could not write Calendar LOCAL local/user.bin\n");
        local_saved = false;
      }
      return user_saved && local_saved ? 0 : 1;
    };
    return RunEmbeddedApplicationModelSession(user, local,
        embedded_distilled::calendar::kEmbeddedGraph, runtime, std::move(publish), hooks);
#endif
  }
};

}  // namespace

void ATRegisterMacCalendarApplication(void) { RegisterMacCalendar(); }

@implementation ATMacCalendarApplication {
  std::shared_ptr<CalendarMacSession> _session;
  void (^_publish)(ATMacCalendarState*);
}

- (instancetype)initWithProfileDirectory:(NSString*)directory
                                 publish:(void (^)(ATMacCalendarState*))publish {
  if ((self = [super init])) {
    _session = std::make_shared<CalendarMacSession>();
    _session->profile = ProfileDirectories(directory);
    _publish = [publish copy];
  }
  return self;
}

- (ATMacApplicationBridge*)makeBridge:(id<ATMacApplicationBridgeDelegate>)delegate {
  auto session = _session;
  auto startup = ui::macos::ReadMacDeviceEnvironment();
  auto publish = _publish;
  ui::macos::MacApplicationBridgeCallbacks callbacks;
  callbacks.runtime = &session->runtime;
  callbacks.main_window_id = [](ae::Obj& root) {
    return static_cast<CalendarApplication&>(root).main_window.id();
  };
  callbacks.run_model = [session, startup = std::move(startup)](
      ApplicationModelRuntime&, ApplicationPublishedCallback done) {
    return session->Run(std::move(done), startup);
  };
  callbacks.after_initial = [publish](ae::Obj& root) {
    publish(ProjectCalendar(static_cast<CalendarApplication&>(root)));
  };
  callbacks.after_incremental = callbacks.after_initial;
  callbacks.close_desktop_window = [](ae::Obj& root, ae::Obj& window, ModelObjectProxy& proxy,
                                      std::function<void()>) {
    auto& calendar = static_cast<CalendarApplication&>(root);
    proxy.Invoke(kCalendarRootId, &CalendarApplication::RequestWindowAction,
                 window.obj_id == calendar.main_window.id() ? CalendarWindowAction::HideCalendar
                                                            : CalendarWindowAction::HideWidget);
    return false;
  };
  return ui::macos::MakeMacApplicationBridge(std::move(callbacks), delegate);
}

- (void)selectSetting:(NSInteger)setting value:(NSInteger)value {
  if (setting < 0 || setting > static_cast<NSInteger>(CalendarSetting::Period)) return;
  _session->proxy.Invoke(kCalendarRootId, &CalendarApplication::SetPreference,
                         static_cast<CalendarSetting>(setting), static_cast<int>(value));
}

- (void)windowAction:(NSInteger)action {
  if (action < 0 || action > static_cast<NSInteger>(CalendarWindowAction::HideWidget)) return;
  _session->proxy.Invoke(kCalendarRootId, &CalendarApplication::RequestWindowAction,
                         static_cast<CalendarWindowAction>(action));
}

- (void)setTopRow:(uint64_t)identity {
  CalendarMacMeetingListPresenter::SubmitTopRowFromUi(_session->proxy, kCalendarRootId,
      ae::ObjId{static_cast<std::uint32_t>(identity)});
}

- (void)choose:(uint64_t)identity item:(NSInteger)item {
  if (item < 0) return;
  _session->proxy.Invoke(ae::ObjId{static_cast<std::uint32_t>(identity)},
      &ui::UiListContainer::SubmitListRowSelectionChangedFromUi, static_cast<std::size_t>(item));
}

- (void)refresh { _session->proxy.Invoke(kCalendarRootId, &CalendarApplication::Submit, CalendarCommand::Refresh); }
- (void)observeSystemAppearance {
  auto environment = ui::macos::ReadMacDeviceEnvironment();
  _session->proxy.EnqueueModelWork([environment = std::move(environment)](ae::Domain& domain) {
    auto& calendar = *domain.Find(kCalendarRootId).as<CalendarApplication>();
    calendar.main_window->device_state->ObserveEnvironment(
        environment, ui::UiEnvironmentReason::kSystemNotification);
  });
}
- (void)tick { _session->Tick(); }
- (void)acknowledge:(uint64_t)sequence {
  _session->proxy.Invoke(kCalendarRootId, &CalendarApplication::AcknowledgeReminder, sequence);
}

@end
