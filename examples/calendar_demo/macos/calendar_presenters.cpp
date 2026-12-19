#include "calendar_presenters.h"

#include <algorithm>
#include <iterator>
#include <limits>

#include "apptraverse/model_object_proxy.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/platform/macos/macos_ui_presenters.h"

namespace apptraverse::example::calendar {
namespace {

APPTRAVERSE_REGISTER(CalendarMacTextPresenter);
APPTRAVERSE_REGISTER(CalendarMacChoicePresenter);
APPTRAVERSE_REGISTER(CalendarMacMeetingListPresenter);

}  // namespace

void RegisterMacCalendar() {
  EnsureCoreObjectRegistration();
  ui::macos::EnsureMacUiPresenterRegistration();
  ui::EnsureUiTextControlRegistration();
  RegisterCalendarModel();
  (void)&g_apptraverse_registrar_CalendarMacTextPresenter;
  (void)&g_apptraverse_registrar_CalendarMacChoicePresenter;
  (void)&g_apptraverse_registrar_CalendarMacMeetingListPresenter;
}

void CalendarMacMeetingListPresenter::SubmitTopRowFromUi(
    ModelObjectProxy& proxy, ae::ObjId application_id, ae::ObjId row_id) {
  proxy.EnqueueModelWork([application_id, row_id](ae::Domain& domain) {
    auto app = domain.Find(application_id).as<CalendarApplication>();
    auto const& rows = app->controls.meetings->rows;
    auto const top = std::find_if(rows.begin(), rows.end(),
                                  [row_id](auto const& row) { return row.id() == row_id; });
    if (top == rows.end()) return;  // The row may have been replaced after the UI measured it.
    auto const index = std::distance(rows.begin(), top);
    if (index <= std::numeric_limits<int>::max()) app->SetListTop(static_cast<int>(index));
  });
}

}  // namespace apptraverse::example::calendar
