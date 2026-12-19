#pragma once

#include "apptraverse/ui/ui_native_presenter_schema.h"
#include "apptraverse/ui/ui_presenters.h"
#include "apptraverse/ui/ui_text_control.h"
#include "common/calendar_model.h"

namespace apptraverse::example::calendar {

// These controls use the standard presentation contracts. The Calendar
// composition renders them as custom SwiftUI content in MacApplicationHost.
class CalendarMacTextPresenter : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT(ui::native_schema::kText, CalendarMacTextPresenter,
                           ui::UiTextControlPresenter, 0)

 protected:
  CalendarMacTextPresenter() = default;

 public:
  explicit CalendarMacTextPresenter(ae::ObjProp prop) : UiTextControlPresenter{prop} {}

  template <class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_); }
};

class CalendarMacChoicePresenter : public ui::UiListContainerPresenter {
  APPTRAVERSE_NAMED_OBJECT(ui::native_schema::kDropDown, CalendarMacChoicePresenter,
                           ui::UiListContainerPresenter, 0)

 protected:
  CalendarMacChoicePresenter() = default;

 public:
  explicit CalendarMacChoicePresenter(ae::ObjProp prop) : UiListContainerPresenter{prop} {}

  template <class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_); }
};

class CalendarMacMeetingListPresenter : public ui::UiListContainerPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarMacMeetingListPresenter",
                           CalendarMacMeetingListPresenter, ui::UiListContainerPresenter, 0)

 protected:
  CalendarMacMeetingListPresenter() = default;

 public:
  explicit CalendarMacMeetingListPresenter(ae::ObjProp prop) : UiListContainerPresenter{prop} {}

  CalendarApplication::ptr application;
  CalendarViewState::ptr view;

  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(view))
  template <class D> void Load(ae::Version<0>, D& d) { d(base_, application, view); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, application, view); }

  static void SubmitTopRowFromUi(ModelObjectProxy& proxy, ae::ObjId application_id,
                                 ae::ObjId row_id);
};

void RegisterMacCalendar();

}  // namespace apptraverse::example::calendar
