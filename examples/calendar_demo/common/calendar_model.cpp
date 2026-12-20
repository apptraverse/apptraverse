#include "calendar_model.h"
#include "calendar_events.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <limits>
#include <utility>
#include <cstdlib>
#include <cstdio>

#include "apptraverse/object_clone.h"
#include "apptraverse/distill.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"
#include "apptraverse/ui/ui_locale_settings.h"

namespace apptraverse::example::calendar {
namespace {
template <class T>
ae::ObjPtr<T> Instantiate(ae::Domain& domain, ae::ObjPtr<T> const& source) {
  auto prefab = source;
  auto loaded = prefab.Load();
  auto result = CloneCanonicalRoot(domain, *loaded, domain,
      {.stable_origin = source.id(), .stable_prefab_ids = {source.id()}});
  if (!result) {
    std::fprintf(stderr, "Could not instantiate Calendar prefab (%d)\n", static_cast<int>(result.error));
    std::abort();
  }
  return ae::ObjPtr<T>{result.root};
}
}



void CalendarUserState::Replace(std::vector<CalendarMeeting> next, std::int64_t synchronized_at, std::string owner) {
  auto event = Instantiate(*domain, snapshot_prefab);
  event->meetings = std::move(next);
  event->synchronized_at = synchronized_at;
  event->cache_owner = std::move(owner);
  Commit(std::move(event));
}

void CalendarUserState::Apply(CalendarUserSnapshotEvent const& event) {
  meetings = event.meetings;
  last_sync_unix_seconds = event.synchronized_at;
  cache_owner = event.cache_owner;
  NoteMaterializedChange();
}

void CalendarUserState::Expire(std::int64_t now) {
  auto native = static_cast<std::time_t>(now);
  std::tm local{};
#ifdef _WIN32
  auto const success = localtime_s(&local, &native) == 0;
#else
  auto const success = localtime_r(&native, &local) != nullptr;
#endif
  if (!success) return;
  using namespace std::chrono;
  auto const date = sys_days{year{local.tm_year + 1900} / month{static_cast<unsigned>(local.tm_mon + 1)} /
                             day{static_cast<unsigned>(local.tm_mday)}};
  auto const date_cutoff = duration_cast<seconds>(date.time_since_epoch()).count();
  if (std::none_of(meetings.begin(), meetings.end(), [&](CalendarMeeting const& meeting) {
        return meeting.end_unix_seconds <= (meeting.all_day ? date_cutoff : now);
      })) return;
  auto event = Instantiate(*domain, expired_prefab);
  event->timed_cutoff = now;
  event->date_cutoff = date_cutoff;
  Commit(std::move(event));
}

void CalendarUserState::Apply(CalendarEventsExpiredEvent const& event) {
  std::erase_if(meetings, [&](CalendarMeeting const& meeting) {
    return meeting.end_unix_seconds <= (meeting.all_day ? event.date_cutoff : event.timed_cutoff);
  });
  NoteMaterializedChange();
}



void CalendarViewState::Set(int horizon, int top, std::string const& meeting) {
  if (horizon_index == horizon && top_row == top && top_meeting == meeting) return;
  auto event = Instantiate(*domain, view_event_prefab);
  event->horizon_index = horizon;
  event->top_row = top;
  event->top_meeting = meeting;
  CommitLocal(std::move(event));
}

void CalendarViewState::SetPeriod(int period) {
  if (period_index == period) return;
  auto event = Instantiate(*domain, period_event_prefab);
  event->period_index = period;
  CommitLocal(std::move(event));
}

void CalendarViewState::Apply(CalendarViewEvent const& e) {
  horizon_index = e.horizon_index;
  top_row = e.top_row;
  top_meeting = e.top_meeting;
  NoteMaterializedChange();
}

void CalendarViewState::Apply(CalendarPeriodEvent const& event) {
  period_index = event.period_index;
  NoteMaterializedChange();
}


void CalendarLocal::Set(CalendarPreferences const& next) {
  if (next == value) return;
  auto event = Instantiate(*domain, event_prefab);
  event->value = next;
  CommitLocal(std::move(event));
}

void CalendarLocal::Apply(CalendarPreferencesEvent const& event) {
  value = event.value;
  NoteMaterializedChange();
}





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
APPTRAVERSE_REGISTER(CalendarUserState);
APPTRAVERSE_REGISTER(CalendarUserSnapshotEvent);
APPTRAVERSE_REGISTER(CalendarEventsExpiredEvent);
APPTRAVERSE_REGISTER(CalendarButton);
APPTRAVERSE_REGISTER(CalendarChoice);
APPTRAVERSE_REGISTER(CalendarSnapshotEvent);
APPTRAVERSE_REGISTER(CalendarPresentationEvent);
APPTRAVERSE_REGISTER(CalendarReminderAcknowledgedEvent);
APPTRAVERSE_REGISTER(CalendarWindowVisibilityEvent);
APPTRAVERSE_REGISTER(CalendarLocal);
APPTRAVERSE_REGISTER(CalendarPreferencesEvent);
APPTRAVERSE_REGISTER(CalendarViewState);
APPTRAVERSE_REGISTER(CalendarViewEvent);
APPTRAVERSE_REGISTER(CalendarPeriodEvent);

}  // namespace

void RegisterCalendarModel() {
  (void)&g_apptraverse_registrar_CalendarUserState;
  (void)&g_apptraverse_registrar_CalendarUserSnapshotEvent;
  (void)&g_apptraverse_registrar_CalendarEventsExpiredEvent;
  (void)&g_apptraverse_registrar_CalendarApplication;
  (void)&g_apptraverse_registrar_CalendarButton;
  (void)&g_apptraverse_registrar_CalendarChoice;
  (void)&g_apptraverse_registrar_CalendarSnapshotEvent;
  (void)&g_apptraverse_registrar_CalendarPresentationEvent;
  (void)&g_apptraverse_registrar_CalendarReminderAcknowledgedEvent;
  (void)&g_apptraverse_registrar_CalendarWindowVisibilityEvent;
  (void)&g_apptraverse_registrar_CalendarLocal;
  (void)&g_apptraverse_registrar_CalendarPreferencesEvent;
  (void)&g_apptraverse_registrar_CalendarViewState;
  (void)&g_apptraverse_registrar_CalendarViewEvent;
  (void)&g_apptraverse_registrar_CalendarPeriodEvent;
}

bool ValidateCalendarPartitions(ae::RamDomainStorage const& user,
                                ae::RamDomainStorage const& local) {
  for (auto const& [id, layers] : user.state) {
    if (!layers || local.state.contains(id) || layers->contains(ClientLocalState::kClassId))
      return false;
    if (auto it = layers->find(CalendarUserState::kClassId); it != layers->end() &&
        (it->second.size() != 1 || !it->second.contains(0))) return false;
  }
  for (auto const& [id, layers] : local.state) {
    if (!layers || id == kCalendarUserStateId || layers->contains(CalendarUserState::kClassId))
      return false;
    for (auto type : {CalendarViewState::kClassId, CalendarLocal::kClassId}) {
      if (auto it = layers->find(type); it != layers->end() &&
          (it->second.size() != 1 || !it->second.contains(0))) return false;
    }
  }
  return true;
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

void CalendarApplication::BindRuntimePrefabs() {
  local.preferences.Load();
  local.view.Load();
  user_state.Load();
  local.preferences->event_prefab = prefabs.preferences;
  local.view->view_event_prefab = prefabs.view;
  local.view->period_event_prefab = prefabs.period;
  user_state->snapshot_prefab = prefabs.user_snapshot;
  user_state->expired_prefab = prefabs.expired;
}

void CalendarApplication::Prepare(std::function<void(CalendarCommand)> submit) {
  submit_ = std::move(submit);
  BindRuntimePrefabs();
  auto const& saved = local.preferences->value;
  auto const theme = static_cast<int>(saved.theme);
  if (saved.language < 0 || saved.language > 1 || theme < static_cast<int>(ui::UiThemeMode::kAuto) ||
      theme > static_cast<int>(ui::UiThemeMode::kDark) ||
      !IsHorizonIndex(local.view->horizon_index) ||
      !IsHorizonIndex(local.view->period_index) || local.view->top_row < 0) {
    std::fputs("Could not load Calendar device state: unsupported preference value\n", stderr);
    std::abort();
  }
  user_state->SetJournalRetentionPolicy({.max_events = 0});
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
  MaterializeActiveLabels();
  auto initial_snapshot = Instantiate(*domain, prefabs.snapshot);
  initial_snapshot->status = status;
  initial_snapshot->meetings.clear();
  Commit(std::move(initial_snapshot));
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
  if (command == CalendarCommand::Connect) disconnect_pending_ = false;
  if (command == CalendarCommand::Disconnect) {
    ReceiveAt(CalendarSnapshot{CalendarStatus::Disconnected, {}, true}, UnixNow());
    disconnect_pending_ = true;
  }
  submit_(command);
}

void CalendarApplication::Receive(CalendarSnapshot snapshot) {
  ReceiveAt(std::move(snapshot), UnixNow());
}

void CalendarApplication::ReceiveAt(CalendarSnapshot snapshot, std::int64_t now) {
  if (disconnect_pending_ && (snapshot.status == CalendarStatus::Ready ||
                              snapshot.status == CalendarStatus::PrimaryReady)) return;
  if (snapshot.status == CalendarStatus::Disconnected || snapshot.status == CalendarStatus::Offline)
    disconnect_pending_ = false;
  user_state.Load();
  if (snapshot.clear_user_state) {
    user_state->Replace({}, 0);
    local.view->Set(local.view->horizon_index, 0, {});
  }
  else if (snapshot.status == CalendarStatus::Ready || snapshot.status == CalendarStatus::PrimaryReady) {
    std::vector<CalendarMeeting> meetings;
    meetings.reserve(snapshot.events.size());
    for (auto& meeting : snapshot.events) meetings.emplace_back(std::move(meeting));
    user_state->Replace(std::move(meetings), now, snapshot.cache_owner);
  }
  user_state->Expire(now);
  auto event = Instantiate(*domain, prefabs.snapshot);
  event->status = snapshot.status;
  bool const can_display = snapshot.status == CalendarStatus::Ready || snapshot.status == CalendarStatus::PrimaryReady ||
      snapshot.status == CalendarStatus::Connecting || snapshot.status == CalendarStatus::Offline;
  cache_allowed_ = can_display && snapshot.cache_owner == user_state->cache_owner;
  if (cache_allowed_) event->meetings = user_state->meetings;
  Commit(std::move(event));
  UpdateMeetingList(now);
  PublishPresentation(snapshot.status, now);
}

void CalendarApplication::Apply(CalendarSnapshotEvent const& event) {
  status = event.status;
  session.meetings = event.meetings;
  if (status == CalendarStatus::Disconnected) {
    session.reminded.clear();
    session.pending_reminders.clear();
    session.reminder_id.clear();
    session.reminder_title.clear();
    session.reminder_url.clear();
  }
  NoteMaterializedChange();
}

void CalendarApplication::AdvanceClock() {
  AdvanceClockAt(UnixNow());
}

void CalendarApplication::AdvanceClockAt(std::int64_t now) {
  auto const before = user_state->meetings.size();
  user_state->Expire(now);
  bool const expired = user_state->meetings.size() != before;
  if (expired && cache_allowed_) {
    auto event = Instantiate(*domain, prefabs.snapshot);
    event->status = status;
    event->meetings = user_state->meetings;
    Commit(std::move(event));
  }
  if (expired || now >= next_list_update_ || now < last_list_clock_) UpdateMeetingList(now);
  PublishPresentation(status, now);
}

void CalendarApplication::AcknowledgeReminder(std::uint64_t sequence) {
  if (sequence == 0 || sequence != session.reminder_sequence ||
      sequence == session.acknowledged_reminder_sequence || session.reminder_id.empty()) return;
  auto event = Instantiate(*domain, prefabs.acknowledged);
  event->sequence = sequence;
  Commit(std::move(event));
}

void CalendarApplication::Apply(CalendarReminderAcknowledgedEvent const& event) {
  session.acknowledged_reminder_sequence = event.sequence;
  NoteMaterializedChange();
}

void CalendarApplication::SetHorizon(int index) {
  if (!IsHorizonIndex(index)) return;
  local.view->Set(index, local.view->top_row, local.view->top_meeting);
  controls.horizon->SetSelectedIndex(index);
  PublishPresentation(status);
}

void CalendarApplication::SetListTop(int index) {
  if (index < 0 || static_cast<std::size_t>(index) >= visible_meeting_ids_.size()) return;
  // A user at the top follows the start of the list when new meetings arrive.
  local.view->Set(local.view->horizon_index, index,
                  index == 0 ? std::string{} : visible_meeting_ids_[index]);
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
  auto change = Instantiate(*domain, prefabs.visibility);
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
    MaterializeActiveLabels();
    UpdateMeetingList();
    PublishPresentation(status);
  }
}

void CalendarApplication::MaterializeActiveLabels() {
  auto const language = local.preferences->value.language;
  main_window->presenter->title->MaterializeLanguage(language);
  widget_window->presenter->title->MaterializeLanguage(language);
  for (auto const& button : {controls.connect, controls.refresh, controls.disconnect})
    button->label->MaterializeLanguage(language);
  for (auto const& choice : {controls.language, controls.theme, controls.horizon, controls.period}) {
    for (auto const& row : choice->rows)
      row.Load()->primary_text.Load()->MaterializeLanguage(language);
  }
}
void CalendarApplication::UpdateMeetingList() {
  UpdateMeetingList(UnixNow());
}

void CalendarApplication::UpdateMeetingList(std::int64_t now) {
  std::vector<std::string> rows;
  rows.reserve(session.meetings.size());
  visible_meeting_ids_.clear();
  visible_meeting_ids_.reserve(session.meetings.size());
  auto const cutoff = HorizonEnd(local.view->period_index, now);
  last_list_clock_ = now;
  next_list_update_ = std::numeric_limits<std::int64_t>::max();
  for (auto const& meeting : session.meetings) {
    if (meeting.start_unix_seconds >= cutoff) {
      next_list_update_ = std::min(next_list_update_, now + (meeting.start_unix_seconds - cutoff) + 1);
      continue;
    }
    rows.push_back(EventLabel(meeting, local.preferences->value.language == 1));
    visible_meeting_ids_.push_back(meeting.id + "@" + std::to_string(meeting.start_unix_seconds));
  }
  // Preserve the anchor while the service is connecting or the period hides it.
  auto& view = *local.view;
  if (!view.top_meeting.empty()) {
    auto const found = std::find(visible_meeting_ids_.begin(), visible_meeting_ids_.end(),
                                 view.top_meeting);
    if (found != visible_meeting_ids_.end())
      view.Set(view.horizon_index, static_cast<int>(found - visible_meeting_ids_.begin()),
               view.top_meeting);
  }
  if (rows == ui::ResolvePresentedListRowPrimaryTexts(*controls.meetings, 0)) return;

  auto change = Instantiate(*domain, prefabs.replace_rows);
  change->selection_index = -1;
  change->rows.reserve(rows.size());
  for (auto const& text : rows) {
    auto row = Instantiate(*domain, prefabs.meeting_row);
    row->primary_text.Load();
    row->primary_text->strings.front().Load()->utf8 = text;
    row->CopyMaterializedChangeNotifierFrom(*controls.meetings);
    row->primary_text->CopyMaterializedChangeNotifierFrom(*row);
    row->primary_text->CaptureBaseState();
    row->CaptureBaseState();
    change->rows.push_back(std::move(row));
  }
  controls.meetings->Commit(std::move(change));
}

void CalendarApplication::PublishPresentation(CalendarStatus next_status) {
  PublishPresentation(next_status, UnixNow());
}

void CalendarApplication::PublishPresentation(CalendarStatus next_status, std::int64_t now) {
  auto clock = FormatTime(now, "%H:%M");
  if (clock.size() == 5 && now % 2 != 0) clock.replace(2, 1, "\xe2\x80\x88");
  auto const upcoming = std::min_element(session.meetings.begin(), session.meetings.end(),
      [now](CalendarEvent const& left, CalendarEvent const& right) {
        auto const left_future = !left.all_day && left.start_unix_seconds >= now;
        auto const right_future = !right.all_day && right.start_unix_seconds >= now;
        if (left_future != right_future) return left_future;
        return left.start_unix_seconds < right.start_unix_seconds;
      });
  bool const has_meeting = upcoming != session.meetings.end() && !upcoming->all_day &&
                           upcoming->start_unix_seconds >= now &&
                           upcoming->start_unix_seconds < HorizonEnd(local.view->horizon_index, now);
  bool const russian = local.preferences->value.language == 1;
  auto status_text = StatusText(next_status, russian);
  if (cache_allowed_ && user_state->last_sync_unix_seconds &&
      (next_status == CalendarStatus::Offline || next_status == CalendarStatus::Connecting)) {
    if (next_status == CalendarStatus::Offline)
      status_text = russian ? "Нет связи. Синхр. " : "Offline. Last synced ";
    else status_text = russian ? "Проверка. Синхр. " : "Checking. Last synced ";
    status_text += FormatTime(user_state->last_sync_unix_seconds, russian ? "%d.%m %H:%M" : "%Y-%m-%d %H:%M");
  }
  auto const next_meeting = has_meeting
      ? EventLabel(*upcoming, russian)
      : (next_status == CalendarStatus::Ready
             ? (russian ? "Нет ближайших встреч" : kNoTimedMeeting)
             : status_text);

  auto new_pending = session.pending_reminders;
  std::erase_if(new_pending, [&](std::string const& identity) {
    return std::none_of(session.meetings.begin(), session.meetings.end(), [&](CalendarMeeting const& meeting) {
      return !meeting.all_day && meeting.start_unix_seconds > now &&
             meeting.id + "@" + std::to_string(meeting.start_unix_seconds) == identity;
    });
  });
  if (next_status != CalendarStatus::Ready && next_status != CalendarStatus::PrimaryReady &&
      next_status != CalendarStatus::Offline) new_pending.clear();
  std::vector<std::string> new_reminded;
  if (next_status == CalendarStatus::Ready || next_status == CalendarStatus::PrimaryReady ||
      next_status == CalendarStatus::Offline) {
    for (auto const& meeting : session.meetings) {
      if (meeting.all_day || meeting.start_unix_seconds <= now ||
          meeting.start_unix_seconds - now > 300) continue;
      auto identity = meeting.id + "@" + std::to_string(meeting.start_unix_seconds);
      if (std::find(session.reminded.begin(), session.reminded.end(), identity) != session.reminded.end() ||
          std::find(new_reminded.begin(), new_reminded.end(), identity) != new_reminded.end()) continue;
      new_reminded.push_back(identity);
    }
  }
  if (!new_reminded.empty()) {
    if (session.acknowledged_reminder_sequence == session.reminder_sequence) new_pending.clear();
    new_pending.insert(new_pending.end(), new_reminded.begin(), new_reminded.end());
  }
  std::string new_reminder_id, new_reminder_title, new_reminder_url;
  if (!new_pending.empty()) {
    new_reminder_id = new_pending.front();
    auto const first = std::find_if(session.meetings.begin(), session.meetings.end(),
        [&](CalendarMeeting const& meeting) {
          return meeting.id + "@" + std::to_string(meeting.start_unix_seconds) == new_reminder_id;
        });
    new_reminder_title = first->title;
    if (new_pending.size() == 1) new_reminder_url = first->meeting_url;
    else if (russian) new_reminder_title += " и ещё " + std::to_string(new_pending.size() - 1);
    else new_reminder_title += " and " + std::to_string(new_pending.size() - 1) + " more";
  }
  if (status == next_status && controls.status_text->text == status_text && controls.clock_text->text == clock &&
      controls.next_meeting_text->text == next_meeting && new_reminded.empty() &&
      new_pending == session.pending_reminders && new_reminder_id == session.reminder_id &&
      new_reminder_title == session.reminder_title && new_reminder_url == session.reminder_url) {
    return;
  }

  auto event = Instantiate(*domain, prefabs.presentation);
  event->status = next_status;
  event->status_text = status_text;
  event->clock = clock;
  event->next_meeting = next_meeting;
  event->reminder_id = std::move(new_reminder_id);
  event->reminder_title = std::move(new_reminder_title);
  event->reminder_url = std::move(new_reminder_url);
  event->reminded = std::move(new_reminded);
  event->pending_reminders = std::move(new_pending);
  event->reminder_sequence = session.reminder_sequence + (event->reminded.empty() ? 0 : 1);
  Commit(std::move(event));
}

void CalendarApplication::Apply(CalendarPresentationEvent const& event) {
  status = event.status;
  for (auto const& identity : event.reminded) {
    if (std::find(session.reminded.begin(), session.reminded.end(), identity) == session.reminded.end()) {
      session.reminded.push_back(identity);
    }
  }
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
  session.pending_reminders = event.pending_reminders;
  session.reminder_sequence = event.reminder_sequence;
  session.reminder_id = event.reminder_id;
  session.reminder_title = event.reminder_title;
  session.reminder_url = event.reminder_url;
  NoteMaterializedChange();
}

void CalendarApplication::Apply(CalendarWindowVisibilityEvent const& event) {
  visibility = event.value;
  NoteMaterializedChange();
}

}  // namespace apptraverse::example::calendar
