#include "calendar_model.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <utility>

#include "apptraverse/runtime_node.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"
#include "apptraverse/ui/ui_locale_settings.h"

namespace apptraverse::example::calendar {

class CalendarViewEvent : public EventFor<CalendarViewState, CalendarViewEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarViewEvent", CalendarViewEvent, Event, 0)
 protected:
  CalendarViewEvent() = default;
 public:
  explicit CalendarViewEvent(ae::ObjProp prop) : EventFor{prop} {}
  int horizon_index{}, top_row{};
  AE_OBJECT_REFLECT(AE_MMBR(horizon_index), AE_MMBR(top_row))
};

class CalendarPeriodEvent : public EventFor<CalendarViewState, CalendarPeriodEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarPeriodEvent",
                           CalendarPeriodEvent, Event, 0)
 protected:
  CalendarPeriodEvent() = default;
 public:
  explicit CalendarPeriodEvent(ae::ObjProp prop) : EventFor{prop} {}
  int period_index{};
  AE_OBJECT_REFLECT(AE_MMBR(period_index))
};

void CalendarViewState::Set(int horizon, int top) {
  if (horizon_index == horizon && top_row == top) return;
  auto event = CalendarViewEvent::ptr::Create(ae::CreateWith{*domain});
  event->horizon_index = horizon;
  event->top_row = top;
  CommitLocal(std::move(event));
}

void CalendarViewState::SetPeriod(int period) {
  if (period_index == period) return;
  auto event = CalendarPeriodEvent::ptr::Create(ae::CreateWith{*domain});
  event->period_index = period;
  CommitLocal(std::move(event));
}

void CalendarViewState::Apply(CalendarViewEvent const& e) {
  horizon_index = e.horizon_index;
  top_row = e.top_row;
  NoteMaterializedChange();
}

void CalendarViewState::Apply(CalendarPeriodEvent const& event) {
  period_index = event.period_index;
  NoteMaterializedChange();
}

class CalendarPreferencesEvent : public EventFor<CalendarLocal, CalendarPreferencesEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarPreferencesEvent", CalendarPreferencesEvent, Event, 0)
 protected:
  CalendarPreferencesEvent() = default;
 public:
  explicit CalendarPreferencesEvent(ae::ObjProp prop) : EventFor{prop} {}
  CalendarPreferences value;
  AE_OBJECT_REFLECT(AE_MMBR(value))
};

void CalendarLocal::Set(CalendarPreferences const& next) {
  if (next == value) return;
  auto event = CalendarPreferencesEvent::ptr::Create(ae::CreateWith{*domain});
  event->value = next;
  CommitLocal(std::move(event));
}

void CalendarLocal::Apply(CalendarPreferencesEvent const& event) {
  value = event.value;
  NoteMaterializedChange();
}

class CalendarPresentationEvent
    : public EventFor<CalendarApplication, CalendarPresentationEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::calendar::CalendarPresentationEvent",
      CalendarPresentationEvent, Event, 0)
 protected:
  CalendarPresentationEvent() = default;

 public:
  explicit CalendarPresentationEvent(ae::ObjProp property) : EventFor{property} {}

  CalendarStatus status{};
  std::string status_text;
  std::string clock;
  std::string next_meeting;
  std::string reminder_id;
  std::string reminder_title;
  std::string reminder_url;
  AE_OBJECT_REFLECT(AE_MMBR(status), AE_MMBR(status_text), AE_MMBR(clock), AE_MMBR(next_meeting),
                    AE_MMBR(reminder_id), AE_MMBR(reminder_title),
                    AE_MMBR(reminder_url))
};

class CalendarWindowVisibilityEvent
    : public EventFor<CalendarApplication, CalendarWindowVisibilityEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::calendar::CalendarWindowVisibilityEvent",
      CalendarWindowVisibilityEvent, Event, 0)
 protected:
  CalendarWindowVisibilityEvent() = default;

 public:
  explicit CalendarWindowVisibilityEvent(ae::ObjProp property) : EventFor{property} {}

  CalendarWindowVisibility value;
  AE_OBJECT_REFLECT(AE_MMBR(value))
};

namespace {

std::string StatusText(CalendarStatus status, bool russian) {
  if (russian) {
    switch (status) {
      case CalendarStatus::Unconfigured: return "Клиент Google OAuth не настроен";
      case CalendarStatus::Disconnected: return "Подключите календарь Google";
      case CalendarStatus::Connecting: return "Ожидание ответа Google";
      case CalendarStatus::Ready: return "Календарь Google подключён";
      case CalendarStatus::PrimaryReady: return "Только основной календарь. Подключите остальные.";
      case CalendarStatus::Reconnect: return "Подключите календарь повторно";
      case CalendarStatus::AuthorizationFailed: return "Ошибка подключения. Попробуйте снова.";
      case CalendarStatus::Offline: return "Календарь недоступен. Попробуйте обновить.";
    }
  }
  static const std::string unconfigured = "Google OAuth client is not configured";
  static const std::string disconnected = "Connect Google Calendar to see your events";
  static const std::string connecting = "Waiting for Google Calendar";
  static const std::string ready = "Google Calendar connected";
  static const std::string reconnect = "Google Calendar needs to be reconnected";
  static const std::string authorization_failed = "Google connection failed. Select Connect to retry.";
  static const std::string offline = "Google Calendar unavailable. Select Refresh to retry.";
  switch (status) {
    case CalendarStatus::Unconfigured: return unconfigured;
    case CalendarStatus::Disconnected: return disconnected;
    case CalendarStatus::Connecting: return connecting;
    case CalendarStatus::Ready: return ready;
    case CalendarStatus::PrimaryReady: return "Primary calendar only. Connect to include the others.";
    case CalendarStatus::Reconnect: return reconnect;
    case CalendarStatus::AuthorizationFailed: return authorization_failed;
    case CalendarStatus::Offline: return offline;
  }
  return offline;
}

std::string FormatTime(std::int64_t seconds, char const* pattern, bool utc = false) {
  std::tm parts{};
  auto native_time = static_cast<std::time_t>(seconds);
#ifdef _WIN32
  auto success = (utc ? gmtime_s(&parts, &native_time) : localtime_s(&parts, &native_time)) == 0;
#else
  auto success = (utc ? gmtime_r(&native_time, &parts) : localtime_r(&native_time, &parts)) != nullptr;
#endif
  std::array<char, 40> formatted{};
  if (!success || std::strftime(formatted.data(), formatted.size(), pattern, &parts) == 0) {
    return {};
  }
  return formatted.data();
}

std::string EventLabel(CalendarEvent const& meeting, bool russian) {
  auto when = meeting.all_day
      ? FormatTime(meeting.start_unix_seconds, russian ? "%d.%m" : "%a, %b %d", true) +
            (russian ? " (весь день)" : " (all day)")
      : FormatTime(meeting.start_unix_seconds, russian ? "%d.%m %H:%M" : "%a, %b %d %H:%M");
  return when + "   " + meeting.title;
}

std::int64_t UnixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
}

bool IsHorizonIndex(int index) {
  return index >= 0 && static_cast<std::size_t>(index) < kCalendarHorizons.size();
}

std::int64_t HorizonEnd(int index, std::int64_t now) {
  return now + std::chrono::seconds{std::chrono::days{kCalendarHorizons[index]}}.count();
}

std::string const kNoTimedMeeting = "No upcoming timed meetings";

APPTRAVERSE_REGISTER(CalendarApplication);
APPTRAVERSE_REGISTER(CalendarButton);
APPTRAVERSE_REGISTER(CalendarChoice);
APPTRAVERSE_REGISTER(CalendarPresentationEvent);
APPTRAVERSE_REGISTER(CalendarWindowVisibilityEvent);
APPTRAVERSE_REGISTER(CalendarLocal);
APPTRAVERSE_REGISTER(CalendarPreferencesEvent);
APPTRAVERSE_REGISTER(CalendarViewState);
APPTRAVERSE_REGISTER(CalendarViewEvent);
APPTRAVERSE_REGISTER(CalendarPeriodEvent);

}  // namespace

void RegisterCalendarModel() {
  (void)&g_apptraverse_registrar_CalendarApplication;
  (void)&g_apptraverse_registrar_CalendarButton;
  (void)&g_apptraverse_registrar_CalendarChoice;
  (void)&g_apptraverse_registrar_CalendarPresentationEvent;
  (void)&g_apptraverse_registrar_CalendarWindowVisibilityEvent;
  (void)&g_apptraverse_registrar_CalendarLocal;
  (void)&g_apptraverse_registrar_CalendarPreferencesEvent;
  (void)&g_apptraverse_registrar_CalendarViewState;
  (void)&g_apptraverse_registrar_CalendarViewEvent;
  (void)&g_apptraverse_registrar_CalendarPeriodEvent;
}

void CalendarButton::HandlePushButtonClicked() {
  application->Submit(command);
}

void CalendarChoice::SetSelectedIndex(int index) {
  UiListContainer::HandleListRowSelectionChanged(static_cast<std::size_t>(index));
}

void CalendarChoice::HandleListRowSelectionChanged(std::size_t row_index) {
  application->SetPreference(setting, static_cast<int>(row_index));
}

void CalendarApplication::Prepare(std::function<void(CalendarCommand)> submit) {
  submit_ = std::move(submit);
  ui::LoadPresentedWindow(main_window);
  ui::LoadPresentedWindow(widget_window);
  main_window->presenter->title.Load();
  main_window->presenter->locale.Load();
  widget_window->presenter->title.Load();
  widget_window->presenter->locale.Load();
  controls.status_text.Load();
  controls.clock_text.Load();
  controls.next_meeting_text.Load();
  controls.meetings.Load();
  for (auto& button : {controls.connect, controls.refresh, controls.disconnect}) {
    button.Load();
    button->label.Load();
  }
  for (auto& presenter : presenters) presenter.Load();
  auto const no_history = JournalRetentionPolicy{.max_events = 0};
  SetJournalRetentionPolicy(no_history);
  controls.meetings->SetJournalRetentionPolicy(no_history);
  for (auto const& choice : {controls.language, controls.theme, controls.horizon, controls.period}) {
    choice.Load();
    choice->SetJournalRetentionPolicy(no_history);
  }
  main_window->device_state->SetJournalRetentionPolicy(no_history);
  local.preferences.Load();
  local.preferences->SetJournalRetentionPolicy(no_history);
  local.view.Load();
  local.view->SetJournalRetentionPolicy(no_history);
  main_window->presenter->locale->SetJournalRetentionPolicy(no_history);
  main_window->presenter->locale->SubmitLanguageIndexFromUi(local.preferences->value.language);
  auto const initial = local.preferences->value;
  if (!initial.main_visible) RequestWindowAction(CalendarWindowAction::HideCalendar);
  if (!initial.widget_visible) RequestWindowAction(CalendarWindowAction::HideWidget);
  if (main_window->device_state->appearance.theme != initial.theme) {
    main_window->device_state->SetAppearance({initial.theme, false});
  }
  auto const appearance = main_window->device_state->appearance;
  controls.language->SetSelectedIndex(initial.language);
  controls.theme->SetSelectedIndex(appearance.soften_dark ? 3 : static_cast<int>(appearance.theme));
  controls.horizon->SetSelectedIndex(local.view->horizon_index);
  controls.period->SetSelectedIndex(local.view->period_index);
  visible_rows_ = ui::ResolvePresentedListRowPrimaryTexts(*controls.meetings, 0);
  AdvanceClock();
}

void CalendarApplication::Submit(CalendarCommand command) {
  // External I/O is issued at ingress, never while applying or replaying an Event.
  if ((command == CalendarCommand::Connect && !controls.connect->enabled()) ||
      (command == CalendarCommand::Refresh && !controls.refresh->enabled()) ||
      (command == CalendarCommand::Disconnect && !controls.disconnect->enabled())) {
    return;
  }
  if (command == CalendarCommand::Connect) PublishPresentation(CalendarStatus::Connecting);
  submit_(command);
}

void CalendarApplication::Receive(CalendarSnapshot snapshot) {
  events_ = std::move(snapshot.events);
  UpdateMeetingList();
  PublishPresentation(snapshot.status);
}

void CalendarApplication::AdvanceClock() {
  PublishPresentation(status);
}

void CalendarApplication::SetHorizon(int index) {
  if (!IsHorizonIndex(index)) return;
  local.view->Set(index, local.view->top_row);
  controls.horizon->SetSelectedIndex(index);
  PublishPresentation(status);
}

void CalendarApplication::SetListTop(int index) {
  local.view->Set(local.view->horizon_index, std::max(0, index));
}

void CalendarApplication::RequestWindowAction(CalendarWindowAction action) {
  auto desired = visibility;
  switch (action) {
    case CalendarWindowAction::ShowCalendar: desired.main = true; break;
    case CalendarWindowAction::HideCalendar: desired.main = false; break;
    case CalendarWindowAction::ToggleWidget: desired.widget = !desired.widget; break;
    case CalendarWindowAction::HideWidget: desired.widget = false; break;
  }
  if (desired == visibility) return;
  auto change = CalendarWindowVisibilityEvent::ptr::Create(ae::CreateWith{*domain});
  change->value = desired;
  Commit(std::move(change));
  auto preferences = local.preferences->value;
  preferences.main_visible = desired.main;
  preferences.widget_visible = desired.widget;
  local.preferences->Set(preferences);
}

void CalendarApplication::SetPreference(CalendarSetting setting, int value) {
  auto next = local.preferences->value;
  switch (setting) {
    case CalendarSetting::Language:
      if (value < 0 || value > 1) return;
      next.language = value;
      controls.language->SetSelectedIndex(value);
      break;
    case CalendarSetting::Theme:
      if (value < 0 || value > 3) return;
      next.theme = value == 3 ? ui::UiThemeMode::kDark : static_cast<ui::UiThemeMode>(value);
      main_window->device_state->SetAppearance({next.theme, value == 3});
      controls.theme->SetSelectedIndex(value);
      break;
    case CalendarSetting::Horizon: SetHorizon(value); return;
    case CalendarSetting::Period:
      if (!IsHorizonIndex(value)) return;
      local.view->SetPeriod(value);
      controls.period->SetSelectedIndex(value);
      UpdateMeetingList();
      return;
    case CalendarSetting::PinWidget: next.pinned = value != 0; break;
    case CalendarSetting::MainMaximized: next.main_maximized = value != 0; break;
    case CalendarSetting::WidgetMaximized: next.widget_maximized = value != 0; break;
    default: return;
  }
  if (next == local.preferences->value) return;
  local.preferences->Set(next);
  if (setting == CalendarSetting::PinWidget && next.pinned && !visibility.widget) {
    RequestWindowAction(CalendarWindowAction::ToggleWidget);
  } else if (setting == CalendarSetting::Language) {
    main_window->presenter->locale->SubmitLanguageIndexFromUi(next.language);
    UpdateMeetingList();
    PublishPresentation(status);
  }
}

void CalendarApplication::UpdateMeetingList() {
  std::vector<std::string> rows;
  rows.reserve(events_.size());
  auto const cutoff = HorizonEnd(local.view->period_index, UnixNow());
  for (auto const& meeting : events_) {
    if (meeting.start_unix_seconds >= cutoff) continue;
    rows.push_back(EventLabel(meeting, local.preferences->value.language == 1));
  }
  if (rows == visible_rows_) return;
  visible_rows_ = std::move(rows);

  auto change = ui::ReplaceUiListRowsEvent::ptr::Create(ae::CreateWith{*domain});
  change->selection_index = -1;
  change->rows.reserve(visible_rows_.size());
  for (auto const& text : visible_rows_) {
    auto row = ui::UiListRow::ptr::Create(ae::CreateWith{*domain});
    auto value = ui::UiString::ptr::Create(ae::CreateWith{*domain});
    value->utf8 = text;
    row->primary_text = ui::UiLocalizationString::ptr::Create(ae::CreateWith{*domain});
    row->primary_text->strings.push_back(std::move(value));
    row->primary_text->strings.push_back(row->primary_text->strings.front());
    InitializeRuntimeNode(*row->primary_text, *row);
    InitializeRuntimeNode(*row, *controls.meetings);
    change->rows.push_back(std::move(row));
  }
  controls.meetings->Commit(std::move(change));
}

void CalendarApplication::PublishPresentation(CalendarStatus next_status) {
  auto const now = UnixNow();
  auto clock = FormatTime(now, "%H:%M");
  if (clock.size() == 5 && now % 2 != 0) clock.replace(2, 1, "\xe2\x80\x88");
  auto const upcoming = std::min_element(events_.begin(), events_.end(),
      [now](CalendarEvent const& left, CalendarEvent const& right) {
        auto const left_future = !left.all_day && left.start_unix_seconds >= now;
        auto const right_future = !right.all_day && right.start_unix_seconds >= now;
        if (left_future != right_future) return left_future;
        return left.start_unix_seconds < right.start_unix_seconds;
      });
  bool const has_meeting = upcoming != events_.end() && !upcoming->all_day &&
                           upcoming->start_unix_seconds >= now &&
                           upcoming->start_unix_seconds < HorizonEnd(local.view->horizon_index, now);
  bool const russian = local.preferences->value.language == 1;
  auto const status_text = StatusText(next_status, russian);
  auto const next_meeting = has_meeting
      ? EventLabel(*upcoming, russian)
      : (next_status == CalendarStatus::Ready
             ? (russian ? "Нет ближайших встреч" : kNoTimedMeeting)
             : status_text);

  std::string new_reminder_id, new_reminder_title, new_reminder_url;
  std::size_t due_count = 0;
  if (next_status == CalendarStatus::Ready || next_status == CalendarStatus::PrimaryReady ||
      next_status == CalendarStatus::Offline) {
    for (auto const& meeting : events_) {
      if (meeting.all_day || meeting.start_unix_seconds < now ||
          meeting.start_unix_seconds - now > 300) continue;
      auto identity = meeting.id + "@" + std::to_string(meeting.start_unix_seconds);
      if (!reminded_.insert(identity).second) continue;
      if (++due_count == 1) {
        new_reminder_id = std::move(identity);
        new_reminder_title = meeting.title;
        new_reminder_url = meeting.meeting_url;
      }
    }
  }
  if (due_count > 1) {
    if (russian) new_reminder_title += " и ещё " + std::to_string(due_count - 1);
    else new_reminder_title += " and " + std::to_string(due_count - 1) + " more";
    new_reminder_url.clear();
  }
  if (status == next_status && controls.status_text->text == status_text && controls.clock_text->text == clock &&
      controls.next_meeting_text->text == next_meeting && new_reminder_id.empty()) {
    return;
  }

  auto event = CalendarPresentationEvent::ptr::Create(ae::CreateWith{*domain});
  event->status = next_status;
  event->status_text = status_text;
  event->clock = clock;
  event->next_meeting = next_meeting;
  event->reminder_id = std::move(new_reminder_id);
  event->reminder_title = std::move(new_reminder_title);
  event->reminder_url = std::move(new_reminder_url);
  Commit(std::move(event));
}

void CalendarApplication::Apply(CalendarPresentationEvent const& event) {
  status = event.status;
  controls.status_text->Materialize(event.status_text, {}, true, true, true);
  controls.clock_text->Materialize(event.clock, {}, true, true, true);
  controls.next_meeting_text->Materialize(event.next_meeting, {}, true, true, true);
  controls.connect->MaterializeEnabled(status == CalendarStatus::Disconnected ||
      status == CalendarStatus::Reconnect || status == CalendarStatus::AuthorizationFailed ||
      status == CalendarStatus::PrimaryReady);
  controls.refresh->MaterializeEnabled(status == CalendarStatus::Ready || status == CalendarStatus::PrimaryReady ||
                                       status == CalendarStatus::Offline);
  controls.disconnect->MaterializeEnabled(status == CalendarStatus::Connecting || status == CalendarStatus::Ready ||
                                         status == CalendarStatus::PrimaryReady ||
                                         status == CalendarStatus::Offline || status == CalendarStatus::Reconnect);
  if (!event.reminder_id.empty()) {
    reminder_id = event.reminder_id;
    reminder_title = event.reminder_title;
    reminder_url = event.reminder_url;
  } else if (status == CalendarStatus::Disconnected || status == CalendarStatus::Reconnect ||
             status == CalendarStatus::AuthorizationFailed) {
    reminder_id.clear();
    reminder_title.clear();
    reminder_url.clear();
  }
  NoteMaterializedChange();
}

void CalendarApplication::Apply(CalendarWindowVisibilityEvent const& event) {
  visibility = event.value;
  NoteMaterializedChange();
}

}  // namespace apptraverse::example::calendar
