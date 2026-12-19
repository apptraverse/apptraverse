#include "calendar_app_graph.h"

#include <utility>

#include "apptraverse/distill.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/platform/windows/win_ui_text_control_presenter.h"
#include "apptraverse/ui/ui_locale_settings.h"
#include "apptraverse/ui/ui_presented_window_composition.h"
#include "common/calendar_model.h"

namespace apptraverse::example::calendar {
namespace {

constexpr std::uint32_t kStatus = 101;
constexpr std::uint32_t kConnect = 102;
constexpr std::uint32_t kRefresh = 103;
constexpr std::uint32_t kDisconnect = 104;
constexpr std::uint32_t kMeetings = 105;
constexpr std::uint32_t kClock = 106;
constexpr std::uint32_t kNextMeeting = 107;

ui::UiLocalizationString::ptr Label(ae::Domain& domain, char const* text) {
  auto value = ui::UiString::ptr::Create(ae::CreateWith{domain});
  value->utf8 = text;
  auto label = ui::UiLocalizationString::ptr::Create(ae::CreateWith{domain});
  label->strings.push_back(std::move(value));
  return label;
}

ui::UiLayoutNode Control(std::uint32_t id, double width, double height,
                         double grow = 0) {
  ui::UiLayoutNode node;
  node.control_id = id;
  node.min_width = width;
  node.min_height = height;
  node.grow = grow;
  return node;
}

ui::UiDesktopWindow::ptr Window(ae::Domain& domain, char const* title,
    int x, int y, int width, int height, ui::UiLayoutNode content,
    ui::UiLocaleSettings::ptr const& locale, ui::UiDeviceState::ptr const& device) {
  auto window = ui::UiDesktopWindow::ptr::Create(ae::CreateWith{domain});
  window->BootstrapFrame(x, y, width, height,
                        ui::UiDesktopWindow::InitialPlacement::Explicit);
  auto presenter = ui::windows::WinDesktopWindowPresenter::ptr::Create(ae::CreateWith{domain});
  auto layout = ui::UiLayoutState::ptr::Create(ae::CreateWith{domain});
  auto definition = ui::UiLayoutDefinition::ptr::Create(ae::CreateWith{domain});
  definition->root = std::move(content);
  layout->Bootstrap(std::move(definition), false, {});
  ui::ComposePresentedWindow(window, presenter, Label(domain, title), locale,
                             layout, device);
  return window;
}

ui::UiTextControl::ptr AddText(CalendarApplication& app,
    ui::UiDesktopWindow const& window, std::uint32_t id, char const* text) {
  auto control = ui::UiTextControl::ptr::Create(ae::CreateWith{*app.domain});
  control->text = text;
  control->read_only = true;
  auto presenter = ui::windows::WinTextControlPresenter::ptr::Create(ae::CreateWith{*app.domain});
  presenter->control = control;
  presenter->window_presenter = window.presenter;
  presenter->control_id = id;
  app.presenters.push_back(presenter);
  return control;
}

CalendarButton::ptr AddButton(CalendarApplication& app, std::uint32_t id,
                              CalendarCommand command, char const* text) {
  auto button = CalendarButton::ptr::Create(ae::CreateWith{*app.domain});
  button->application = CalendarApplication::ptr::MakeFromThis(&app);
  button->command = command;
  button->label = Label(*app.domain, text);
  button->BootstrapSetEnabled(false);
  auto presenter = ui::windows::WinPushButtonPresenter::ptr::Create(ae::CreateWith{*app.domain});
  presenter->button = button;
  presenter->window_presenter = app.main_window->presenter;
  presenter->control_id = id;
  presenter->layout_x = 0;
  presenter->layout_y = 0;
  presenter->layout_width = 116;
  presenter->layout_height = 30;
  app.presenters.push_back(presenter);
  return button;
}

}  // namespace

void BuildCalendarSupply(ae::RamDomainStorage& storage) {
  ae::Domain domain{storage};
  ae::Domain::ObjectIdSequence supply_ids{domain, ae::ObjId{2000}, ae::ObjId{2999}};
  auto app = CalendarApplication::ptr::Create(ae::CreateWith{domain}.with_id(kCalendarRootId));
  app->status = CalendarStatus::Unconfigured;
  app->reminder_id = {};
  app->reminder_title = {};
  app->reminder_url = {};
  app->visibility = {.main = true, .widget = true};
  auto locale = ui::UiLocaleSettings::ptr::Create(ae::CreateWith{domain});
  locale->BootstrapLanguageIndex(0);
  auto device = ui::UiDeviceState::ptr::Create(ae::CreateWith{domain});
  device->Bootstrap({ui::UiThemeMode::kAuto, false}, {});

  ui::UiLayoutNode buttons;
  buttons.flow = ui::UiLayoutFlow::kHorizontal;
  buttons.gap = 8;
  buttons.children = {Control(kConnect, 140, 30), Control(kRefresh, 94, 30),
                      Control(kDisconnect, 104, 30)};
  ui::UiLayoutNode main_content;
  main_content.flow = ui::UiLayoutFlow::kVertical;
  main_content.padding = 16;
  main_content.gap = 12;
  ui::UiLayoutNode settings;
  settings.flow = ui::UiLayoutFlow::kHorizontal;
  settings.gap = 8;
  settings.children = {Control(kCalendarLanguageControl, 162, 28),
                       Control(kCalendarThemeControl, 162, 28),
                       Control(kCalendarHorizonControl, 162, 28)};
  main_content.children = {Control(kStatus, 280, 22), std::move(buttons), std::move(settings),
                           Control(kMeetings, 280, 100, 1)};
  ui::UiLayoutNode widget_content;
  widget_content.flow = ui::UiLayoutFlow::kVertical;
  widget_content.padding = 14;
  widget_content.gap = 8;
  widget_content.children = {Control(kClock, 180, 42), Control(kNextMeeting, 180, 38, 1)};

  app->main_window = Window(domain, "Google Calendar", 130, 120, 650, 410,
                            std::move(main_content), locale, device);
  app->widget_window = Window(domain, "Next meeting", 820, 120, 340, 168,
                              std::move(widget_content), locale, device);
  app->controls.status_text = AddText(*app, *app->main_window, kStatus, "Checking Google Calendar connection");
  app->controls.clock_text = AddText(*app, *app->widget_window, kClock, "");
  app->controls.next_meeting_text = AddText(*app, *app->widget_window, kNextMeeting, "");
  app->controls.connect = AddButton(*app, kConnect, CalendarCommand::Connect, "Connect Google Calendar");
  app->controls.refresh = AddButton(*app, kRefresh, CalendarCommand::Refresh, "Refresh");
  app->controls.disconnect = AddButton(*app, kDisconnect, CalendarCommand::Disconnect, "Disconnect");

  app->controls.meetings = ui::UiListContainer::ptr::Create(ae::CreateWith{domain});
  app->controls.meetings->selection_index = -1;
  auto list = ui::windows::WinListContainerPresenter::ptr::Create(ae::CreateWith{domain});
  list->container = app->controls.meetings;
  list->window_presenter = app->main_window->presenter;
  list->control_id = kMeetings;
  list->layout_x = 0;
  list->layout_y = 0;
  list->layout_width = 320;
  list->layout_height = 150;
  list->notify_list_selection_change = false;
  app->presenters.push_back(list);

  app->local.preferences = CalendarLocal::ptr::Create(ae::CreateWith{domain});
  app->local.preferences->value = {};
  auto translate = [&](ui::UiLocalizationString& label, const char* text) {
    auto value = ui::UiString::ptr::Create(ae::CreateWith{domain});
    value->utf8 = text;
    label.strings.push_back(std::move(value));
  };
  translate(*app->main_window->presenter->title, "Календарь Google");
  translate(*app->widget_window->presenter->title, "Ближайшая встреча");
  translate(*app->controls.connect->label, "Подключить");
  translate(*app->controls.refresh->label, "Обновить");
  translate(*app->controls.disconnect->label, "Отключить");
  app->local.view = CalendarViewState::ptr::Create(ae::CreateWith{domain});
  app->local.view->horizon_index = 2;
  app->local.view->top_row = 0;

  FinalizeDistilledGraph(*app);
  SaveDistilledRoot(*app);
}

bool WriteCalendarSupply(std::filesystem::path const& output_directory) {
  ae::RamDomainStorage backing;
  BuildCalendarSupply(backing);
  return WriteEmbeddedDistilledSupplyHeader(
      output_directory / "embedded_calendar_supply.h", "calendar",
      "APPTRAVERSE_EMBEDDED_CALENDAR_SUPPLY_H_", kCalendarRootId, {}, backing,
      CollectStoredObjectIds(backing));
}

}  // namespace apptraverse::example::calendar
