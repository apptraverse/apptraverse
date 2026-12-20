#pragma once
#include "calendar_model.h"

namespace apptraverse::example::calendar {
class CalendarUserSnapshotEvent : public EventFor<CalendarUserState, CalendarUserSnapshotEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarUserSnapshotEvent", CalendarUserSnapshotEvent, Event, 0)
 protected:
  CalendarUserSnapshotEvent() = default;
 public:
  explicit CalendarUserSnapshotEvent(ae::ObjProp prop) : EventFor{prop} {}
  std::vector<CalendarMeeting> meetings;
  std::int64_t synchronized_at;
  std::string cache_owner;
  AE_OBJECT_REFLECT(AE_MMBR(meetings), AE_MMBR(synchronized_at), AE_MMBR(cache_owner))
};

class CalendarEventsExpiredEvent : public EventFor<CalendarUserState, CalendarEventsExpiredEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarEventsExpiredEvent", CalendarEventsExpiredEvent, Event, 0)
 protected:
  CalendarEventsExpiredEvent() = default;
 public:
  explicit CalendarEventsExpiredEvent(ae::ObjProp prop) : EventFor{prop} {}
  std::int64_t timed_cutoff, date_cutoff;
  AE_OBJECT_REFLECT(AE_MMBR(timed_cutoff), AE_MMBR(date_cutoff))
};

class CalendarViewEvent : public EventFor<CalendarViewState, CalendarViewEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarViewEvent", CalendarViewEvent, Event, 0)
 protected:
  CalendarViewEvent() = default;
 public:
  explicit CalendarViewEvent(ae::ObjProp prop) : EventFor{prop} {}
  int horizon_index, top_row;
  std::string top_meeting;
  AE_OBJECT_REFLECT(AE_MMBR(horizon_index), AE_MMBR(top_row), AE_MMBR(top_meeting))
};

class CalendarPeriodEvent : public EventFor<CalendarViewState, CalendarPeriodEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarPeriodEvent",
                           CalendarPeriodEvent, Event, 0)
 protected:
  CalendarPeriodEvent() = default;
 public:
  explicit CalendarPeriodEvent(ae::ObjProp prop) : EventFor{prop} {}
  int period_index;
  AE_OBJECT_REFLECT(AE_MMBR(period_index))
};

class CalendarPreferencesEvent : public EventFor<CalendarLocal, CalendarPreferencesEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarPreferencesEvent", CalendarPreferencesEvent, Event, 0)
 protected:
  CalendarPreferencesEvent() = default;
 public:
  explicit CalendarPreferencesEvent(ae::ObjProp prop) : EventFor{prop} {}
  CalendarPreferences value;
  AE_OBJECT_REFLECT(AE_MMBR(value))
};

class CalendarSnapshotEvent : public EventFor<CalendarApplication, CalendarSnapshotEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarSnapshotEvent",
                           CalendarSnapshotEvent, Event, 0)
 protected:
  CalendarSnapshotEvent() = default;
 public:
  explicit CalendarSnapshotEvent(ae::ObjProp property) : EventFor{property} {}
  CalendarStatus status;
  std::vector<CalendarMeeting> meetings;
  AE_OBJECT_REFLECT(AE_MMBR(status), AE_MMBR(meetings))
};

class CalendarPresentationEvent
    : public EventFor<CalendarApplication, CalendarPresentationEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::calendar::CalendarPresentationEvent",
      CalendarPresentationEvent, Event, 0)
 protected:
  CalendarPresentationEvent() = default;

 public:
  explicit CalendarPresentationEvent(ae::ObjProp property) : EventFor{property} {}

  CalendarStatus status;
  std::string status_text;
  std::string clock;
  std::string next_meeting;
  std::string reminder_id;
  std::string reminder_title;
  std::string reminder_url;
  std::vector<std::string> reminded;
  std::vector<std::string> pending_reminders;
  std::uint64_t reminder_sequence;
  AE_OBJECT_REFLECT(AE_MMBR(status), AE_MMBR(status_text), AE_MMBR(clock), AE_MMBR(next_meeting),
                    AE_MMBR(reminder_id), AE_MMBR(reminder_title),
                    AE_MMBR(reminder_url), AE_MMBR(reminded), AE_MMBR(pending_reminders),
                    AE_MMBR(reminder_sequence))
};

class CalendarReminderAcknowledgedEvent
    : public EventFor<CalendarApplication, CalendarReminderAcknowledgedEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::calendar::CalendarReminderAcknowledgedEvent",
      CalendarReminderAcknowledgedEvent, Event, 0)
 protected:
  CalendarReminderAcknowledgedEvent() = default;
 public:
  explicit CalendarReminderAcknowledgedEvent(ae::ObjProp property) : EventFor{property} {}
  std::uint64_t sequence;
  AE_OBJECT_REFLECT(AE_MMBR(sequence))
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

}  // namespace apptraverse::example::calendar
