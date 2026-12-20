#pragma once

#include <cstdint>
#include <array>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_text_control.h"
#include "calendar_service.h"

namespace apptraverse::example::calendar {

inline const ae::ObjId kCalendarRootId{0x07CA0001};
inline const ae::ObjId kCalendarUserStateId{4000};
inline constexpr char kCalendarProfileName[] = "CalendarS0";

class CalendarApplication;
class CalendarSnapshotEvent;
class CalendarPresentationEvent;
class CalendarReminderAcknowledgedEvent;
class CalendarWindowVisibilityEvent;
class CalendarUserSnapshotEvent;
class CalendarEventsExpiredEvent;
class CalendarViewEvent;
class CalendarPeriodEvent;
class CalendarPreferencesEvent;

enum class CalendarWindowAction { ShowCalendar, HideCalendar, ToggleWidget, HideWidget };

enum class CalendarSetting { Language, Theme, PinWidget, MainMaximized, WidgetMaximized, Horizon, Period };
inline constexpr unsigned kCalendarLanguageControl = 108;
inline constexpr unsigned kCalendarThemeControl = 109;
inline constexpr unsigned kCalendarHorizonControl = 110;
inline constexpr unsigned kCalendarPeriodControl = 111;

struct CalendarDropdownLabel {
  unsigned control;
  char const* english;
  char const* russian;

  constexpr char const* Name(int language) const { return language == 1 ? russian : english; }
};

// These category names also label the SwiftUI Calendar pickers on macOS.
inline constexpr std::array kCalendarDropdownLabels{
    CalendarDropdownLabel{kCalendarLanguageControl, "Language", "Язык"},
    CalendarDropdownLabel{kCalendarThemeControl, "Theme", "Тема"},
    CalendarDropdownLabel{kCalendarHorizonControl, "Horizon", "Период"},
    CalendarDropdownLabel{kCalendarPeriodControl, "Events", "События"},
};

inline constexpr std::array kCalendarHorizons{1, 3, 7, 14, 30};
inline constexpr int kDefaultCalendarPeriodIndex = kCalendarHorizons.size() - 1;

struct CalendarPreferences {
  int language;
  ui::UiThemeMode theme;
  bool pinned, main_visible, widget_visible, main_maximized, widget_maximized;
  AE_REFLECT_MEMBERS(language, theme, pinned, main_visible, widget_visible, main_maximized, widget_maximized)
  bool operator==(CalendarPreferences const&) const = default;
};

class CalendarPreferencesEvent;
class CalendarLocal : public NodeFor<CalendarLocal, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarLocal", CalendarLocal, ClientLocalState, 0)
 protected:
  CalendarLocal() = default;
 public:
  explicit CalendarLocal(ae::ObjProp prop) : NodeFor{prop} {}
  CalendarPreferences value;
  AE_OBJECT_REFLECT(AE_MMBR(value))
  template <class D> void Load(ae::Version<0>, D& d) { d(base_, value); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, value); }
  void Set(CalendarPreferences const& next);
  void Apply(CalendarPreferencesEvent const& event);
  ae::ObjPtr<CalendarPreferencesEvent> event_prefab;
};

class CalendarViewEvent;
class CalendarPeriodEvent;
class CalendarViewState : public NodeFor<CalendarViewState, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarViewState", CalendarViewState, ClientLocalState, 0)
 protected:
  CalendarViewState() = default;
 public:
  explicit CalendarViewState(ae::ObjProp prop) : NodeFor{prop} {}
  int horizon_index, top_row;
  int period_index;
  std::string top_meeting;
  AE_OBJECT_REFLECT(AE_MMBR(horizon_index), AE_MMBR(top_row), AE_MMBR(period_index), AE_MMBR(top_meeting))
  template <class D> void Load(ae::Version<0>, D& d) {
    d(base_, horizon_index, top_row, period_index, top_meeting);
  }
  template <class D> void Save(ae::Version<0>, D& d) const {
    d(base_, horizon_index, top_row, period_index, top_meeting);
  }
  void Set(int horizon, int top, std::string const& meeting);
  void SetPeriod(int period);
  void Apply(CalendarViewEvent const& e);
  void Apply(CalendarPeriodEvent const& event);
  ae::ObjPtr<CalendarViewEvent> view_event_prefab;
  ae::ObjPtr<CalendarPeriodEvent> period_event_prefab;
};

struct CalendarLocalRoots {
  CalendarLocal::ptr preferences;
  CalendarViewState::ptr view;
  AE_REFLECT_MEMBERS(preferences, view)
};

struct CalendarWindowVisibility {
  bool main;
  bool widget;
  AE_REFLECT_MEMBERS(main, widget)
  bool operator==(CalendarWindowVisibility const&) const = default;
};

// Native model data belongs to this session's RAM graph. The service DTO stays
// independent of AppTraverse, while snapshots and decisions use native history.
struct CalendarMeeting : CalendarEvent {
  CalendarMeeting() = default;
  explicit CalendarMeeting(CalendarEvent value) : CalendarEvent{std::move(value)} {}
  AE_REFLECT_MEMBERS(id, title, meeting_url, start_unix_seconds, end_unix_seconds, all_day)
};

struct CalendarSessionData {
  std::vector<CalendarMeeting> meetings;
  std::vector<std::string> reminded;
  std::vector<std::string> pending_reminders;
  std::uint64_t reminder_sequence;
  std::uint64_t acknowledged_reminder_sequence;
  std::string reminder_id;
  std::string reminder_title;
  std::string reminder_url;
  AE_REFLECT_MEMBERS(meetings, reminded, pending_reminders, reminder_sequence, acknowledged_reminder_sequence,
                     reminder_id, reminder_title, reminder_url)
};

class CalendarUserState : public NodeFor<CalendarUserState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarUserState", CalendarUserState, Node, 0)
 protected:
  CalendarUserState() = default;
 public:
  explicit CalendarUserState(ae::ObjProp prop) : NodeFor{prop} {}
  std::vector<CalendarMeeting> meetings;
  std::int64_t last_sync_unix_seconds;
  std::string cache_owner;
  AE_OBJECT_REFLECT(AE_MMBR(meetings), AE_MMBR(last_sync_unix_seconds), AE_MMBR(cache_owner))
  template <class D> void Load(ae::Version<0>, D& d) { d(base_, meetings, last_sync_unix_seconds, cache_owner); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, meetings, last_sync_unix_seconds, cache_owner); }
  void Replace(std::vector<CalendarMeeting> meetings, std::int64_t synchronized_at, std::string owner = {});
  void Expire(std::int64_t now);
  void Apply(CalendarUserSnapshotEvent const& event);
  void Apply(CalendarEventsExpiredEvent const& event);
  ae::ObjPtr<CalendarUserSnapshotEvent> snapshot_prefab;
  ae::ObjPtr<CalendarEventsExpiredEvent> expired_prefab;
};

class CalendarButton : public NodeFor<CalendarButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarButton",
                           CalendarButton, ui::UiPushButton, 0)
 protected:
  CalendarButton() = default;

 public:
  explicit CalendarButton(ae::ObjProp property) : NodeFor{property} {}

  ae::ObjPtr<CalendarApplication> application;
  CalendarCommand command;
  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(command))

  template <class D> void Load(ae::Version<0>, D& d) { d(base_, application, command); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, application, command); }

  void HandlePushButtonClicked() override;
};

class CalendarChoice : public NodeFor<CalendarChoice, ui::UiListContainer> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarChoice",
                           CalendarChoice, ui::UiListContainer, 0)
 protected:
  CalendarChoice() = default;

 public:
  explicit CalendarChoice(ae::ObjProp property) : NodeFor{property} {}

  ae::ObjPtr<CalendarApplication> application;
  CalendarSetting setting;
  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(setting))

  template <class D> void Load(ae::Version<0>, D& d) { d(base_, application, setting); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, application, setting); }

  void SetSelectedIndex(int index);
  void HandleListRowSelectionChanged(std::size_t row_index) override;
};

struct CalendarControls {
  ui::UiTextControl::ptr status_text;
  ui::UiTextControl::ptr clock_text;
  ui::UiTextControl::ptr next_meeting_text;
  ui::UiListContainer::ptr meetings;
  CalendarButton::ptr connect;
  CalendarButton::ptr refresh;
  CalendarButton::ptr disconnect;
  CalendarChoice::ptr language;
  CalendarChoice::ptr theme;
  CalendarChoice::ptr horizon;
  CalendarChoice::ptr period;
  AE_REFLECT_MEMBERS(status_text, clock_text, next_meeting_text, meetings,
                     connect, refresh, disconnect, language, theme, horizon, period)
};

struct CalendarPrefabs {
  ae::ObjPtr<CalendarUserSnapshotEvent> user_snapshot;
  ae::ObjPtr<CalendarEventsExpiredEvent> expired;
  ae::ObjPtr<CalendarViewEvent> view;
  ae::ObjPtr<CalendarPeriodEvent> period;
  ae::ObjPtr<CalendarPreferencesEvent> preferences;
  ae::ObjPtr<CalendarSnapshotEvent> snapshot;
  ae::ObjPtr<CalendarPresentationEvent> presentation;
  ae::ObjPtr<CalendarReminderAcknowledgedEvent> acknowledged;
  ae::ObjPtr<CalendarWindowVisibilityEvent> visibility;
  ui::UiListRow::ptr meeting_row;
  ae::ObjPtr<ui::ReplaceUiListRowsEvent> replace_rows;
  AE_REFLECT_MEMBERS(user_snapshot, expired, view, period, preferences, snapshot,
                    presentation, acknowledged, visibility, meeting_row, replace_rows)
};

class CalendarApplication : public NodeFor<CalendarApplication> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarApplication",
                           CalendarApplication, Node, 0)
 protected:
  CalendarApplication() = default;

 public:
  explicit CalendarApplication(ae::ObjProp property) : NodeFor{property} {}

  ui::UiDesktopWindow::ptr main_window;
  ui::UiDesktopWindow::ptr widget_window;
  CalendarLocalRoots local;
  CalendarControls controls;
  std::vector<Presenter::ptr> presenters;
  CalendarStatus status;
  CalendarSessionData session;
  CalendarWindowVisibility visibility;
  CalendarUserState::ptr user_state;
  CalendarPrefabs prefabs;
  AE_OBJECT_REFLECT(AE_MMBR(main_window), AE_MMBR(widget_window),
                    AE_MMBR(controls), AE_MMBR(presenters), AE_MMBR(local),
                    AE_MMBR(status), AE_MMBR(session), AE_MMBR(visibility), AE_MMBR(user_state), AE_MMBR(prefabs))

  template <class D> void Load(ae::Version<0>, D& d) {
    d(base_, main_window, widget_window, controls, presenters, status, visibility, local, session, user_state, prefabs);
  }
  template <class D> void Save(ae::Version<0>, D& d) const {
    d(base_, main_window, widget_window, controls, presenters, status, visibility, local, session, user_state, prefabs);
  }

  void Prepare(std::function<void(CalendarCommand)> submit);
  void BindRuntimePrefabs();
  void Submit(CalendarCommand command);
  void Receive(CalendarSnapshot snapshot);
  void ReceiveAt(CalendarSnapshot snapshot, std::int64_t now);
  void AdvanceClock();
  void AdvanceClockAt(std::int64_t now);
  void AcknowledgeReminder(std::uint64_t sequence);
  void RequestWindowAction(CalendarWindowAction action);
  void SetPreference(CalendarSetting setting, int value);
  void SetListTop(int index);
  void Apply(CalendarSnapshotEvent const& event);
  void Apply(CalendarPresentationEvent const& event);
  void Apply(CalendarReminderAcknowledgedEvent const& event);
  void Apply(CalendarWindowVisibilityEvent const& event);

 private:
  void SetHorizon(int index);
  void PublishPresentation(CalendarStatus next_status);
  void PublishPresentation(CalendarStatus next_status, std::int64_t now);
  void UpdateMeetingList();
  void UpdateMeetingList(std::int64_t now);
  void MaterializeActiveLabels();

  std::function<void(CalendarCommand)> submit_;
  // Derived in the same pass as the visible labels, in display order.
  std::vector<std::string> visible_meeting_ids_;
  bool disconnect_pending_{};
  bool cache_allowed_{};
  std::int64_t next_list_update_{}, last_list_clock_{};
};

void RegisterCalendarModel();
[[nodiscard]] bool ValidateCalendarPartitions(ae::RamDomainStorage const& user,
                                              ae::RamDomainStorage const& local);
void BuildCalendarPrefabs(CalendarApplication& app);

}  // namespace apptraverse::example::calendar
