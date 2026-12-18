#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_text_control.h"
#include "calendar_service.h"

namespace apptraverse::example::calendar {

inline const ae::ObjId kCalendarRootId{0x07CA0001};

class CalendarApplication;
class CalendarPresentationEvent;
class CalendarWindowVisibilityEvent;

enum class CalendarWindowAction { ShowCalendar, HideCalendar, ToggleWidget, HideWidget };

struct CalendarWindowVisibility {
  bool main{true};
  bool widget{true};
  AE_REFLECT_MEMBERS(main, widget)
  bool operator==(CalendarWindowVisibility const&) const = default;
};

class CalendarButton : public NodeFor<CalendarButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::calendar::CalendarButton",
                           CalendarButton, ui::UiPushButton, 0)
 protected:
  CalendarButton() = default;

 public:
  explicit CalendarButton(ae::ObjProp property) : NodeFor{property} {}

  ae::ObjPtr<CalendarApplication> application;
  CalendarCommand command{};
  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(command))

  template <class D> void Load(ae::Version<0>, D& d) { d(base_, application, command); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, application, command); }

  void HandlePushButtonClicked() override;
};

struct CalendarControls {
  ui::UiTextControl::ptr status_text;
  ui::UiTextControl::ptr clock_text;
  ui::UiTextControl::ptr next_meeting_text;
  ui::UiListContainer::ptr meetings;
  CalendarButton::ptr connect;
  CalendarButton::ptr refresh;
  CalendarButton::ptr disconnect;
  AE_REFLECT_MEMBERS(status_text, clock_text, next_meeting_text, meetings,
                     connect, refresh, disconnect)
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
  CalendarControls controls;
  std::vector<Presenter::ptr> presenters;
  CalendarStatus status{CalendarStatus::Unconfigured};
  std::string reminder_id;
  std::string reminder_title;
  std::string reminder_url;
  CalendarWindowVisibility visibility;
  AE_OBJECT_REFLECT(AE_MMBR(main_window), AE_MMBR(widget_window),
                    AE_MMBR(controls), AE_MMBR(presenters),
                    AE_MMBR(status), AE_MMBR(reminder_id),
                    AE_MMBR(reminder_title), AE_MMBR(reminder_url), AE_MMBR(visibility))

  template <class D> void Load(ae::Version<0>, D& d) {
    d(base_, main_window, widget_window, controls, presenters, status,
      reminder_id, reminder_title, reminder_url, visibility);
  }
  template <class D> void Save(ae::Version<0>, D& d) const {
    d(base_, main_window, widget_window, controls, presenters, status,
      reminder_id, reminder_title, reminder_url, visibility);
  }

  void Prepare(std::function<void(CalendarCommand)> submit);
  void Submit(CalendarCommand command);
  void Receive(CalendarSnapshot snapshot);
  void AdvanceClock();
  void RequestWindowAction(CalendarWindowAction action);
  void Apply(CalendarPresentationEvent const& event);
  void Apply(CalendarWindowVisibilityEvent const& event);

 private:
  void PublishPresentation(CalendarStatus next_status);
  void UpdateMeetingList();

  std::function<void(CalendarCommand)> submit_;
  std::vector<CalendarEvent> events_;
  std::vector<std::string> visible_rows_;
  std::unordered_set<std::string> reminded_;
};

void RegisterCalendarModel();

}  // namespace apptraverse::example::calendar
