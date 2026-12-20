#include "calendar_events.h"
#include "apptraverse/distill.h"

namespace apptraverse::example::calendar {
void BuildCalendarPrefabs(CalendarApplication& app) {
  auto& domain = *app.domain;
  ae::Domain::ObjectIdSequence ids{domain, ae::ObjId{5000}, ae::ObjId{5999}};
  auto& p = app.prefabs;
  p.user_snapshot = CalendarUserSnapshotEvent::ptr::Create(ae::CreateWith{domain});
  p.user_snapshot->meetings.clear();
  p.user_snapshot->synchronized_at = 0;
  p.user_snapshot->cache_owner.clear();
  p.expired = CalendarEventsExpiredEvent::ptr::Create(ae::CreateWith{domain});
  p.expired->timed_cutoff = 0;
  p.expired->date_cutoff = 0;
  p.view = CalendarViewEvent::ptr::Create(ae::CreateWith{domain});
  p.view->horizon_index = 2;
  p.view->top_row = 0;
  p.view->top_meeting.clear();
  p.period = CalendarPeriodEvent::ptr::Create(ae::CreateWith{domain});
  p.period->period_index = kDefaultCalendarPeriodIndex;
  p.preferences = CalendarPreferencesEvent::ptr::Create(ae::CreateWith{domain});
  p.preferences->value = {.language = 0, .theme = ui::UiThemeMode::kAuto,
      .pinned = false, .main_visible = true, .widget_visible = true,
      .main_maximized = false, .widget_maximized = false};
  p.snapshot = CalendarSnapshotEvent::ptr::Create(ae::CreateWith{domain});
  p.snapshot->status = CalendarStatus::Unconfigured;
  p.snapshot->meetings.clear();
  p.presentation = CalendarPresentationEvent::ptr::Create(ae::CreateWith{domain});
  p.presentation->status = CalendarStatus::Unconfigured;
  p.presentation->status_text.clear();
  p.presentation->clock.clear();
  p.presentation->next_meeting.clear();
  p.presentation->reminder_id.clear();
  p.presentation->reminder_title.clear();
  p.presentation->reminder_url.clear();
  p.presentation->reminded.clear();
  p.presentation->pending_reminders.clear();
  p.presentation->reminder_sequence = 0;
  p.acknowledged = CalendarReminderAcknowledgedEvent::ptr::Create(ae::CreateWith{domain});
  p.acknowledged->sequence = 0;
  p.visibility = CalendarWindowVisibilityEvent::ptr::Create(ae::CreateWith{domain});
  p.visibility->value = {.main = true, .widget = true};
  p.meeting_row = ui::UiListRow::ptr::Create(ae::CreateWith{domain});
  p.meeting_row->primary_text = ui::UiLocalizationString::ptr::Create(ae::CreateWith{domain});
  auto text = ui::UiString::ptr::Create(ae::CreateWith{domain});
  text->utf8.clear();
  text->SetOriginId(text.id());
  p.meeting_row->primary_text->SetOriginId(p.meeting_row->primary_text.id());
  p.meeting_row->primary_text->strings = {text, text};
  p.meeting_row->delete_button = {};
  p.meeting_row->presenter = {};
  p.replace_rows = ui::ReplaceUiListRowsEvent::ptr::Create(ae::CreateWith{domain});
  p.replace_rows->selection_index = -1;
  p.replace_rows->rows.clear();
  auto constant = [](auto& object) {
    auto scope = object->object_scope();
    scope.is_constant = true;
    object->SetObjectScope(scope);
    object.SetFlags(object.flags() | ae::ObjFlags::kUnloadedByDefault);
  };
  constant(p.user_snapshot); constant(p.expired); constant(p.view);
  constant(p.period); constant(p.preferences); constant(p.snapshot);
  constant(p.presentation); constant(p.acknowledged); constant(p.visibility);
  constant(p.meeting_row); constant(p.replace_rows);
  FinalizeDistilledGraph(app);
  app.CaptureBaseState();
}

}  // namespace apptraverse::example::calendar
