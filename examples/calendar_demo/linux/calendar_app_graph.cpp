#include "calendar_app_graph.h"
#include "calendar_presenters.h"

#include <initializer_list>
#include <utility>

#include "apptraverse/distill.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "apptraverse/platform/linux/linux_ui_push_button_presenter.h"
#include "apptraverse/platform/linux/linux_ui_text_control_presenter.h"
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

void AppendTranslation(ui::UiLocalizationString& label, char const* text) {
  auto value = ui::UiString::ptr::Create(ae::CreateWith{*label.domain}.with_flags(ae::ObjFlags::kUnloadedByDefault));
  value->utf8 = text;
  label.strings.push_back(std::move(value));
}

ui::UiLocalizationString::ptr Label(ae::Domain& domain, char const* text) {
  auto label = ui::UiLocalizationString::ptr::Create(ae::CreateWith{domain});
  AppendTranslation(*label, text);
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
  auto presenter = ui::linux::LinuxDesktopWindowPresenter::ptr::Create(ae::CreateWith{domain});
  auto layout = ui::UiLayoutState::ptr::Create(ae::CreateWith{domain});
  auto definition = ui::UiLayoutDefinition::ptr::Create(ae::CreateWith{domain});
  auto scope = definition->object_scope();
  scope.is_constant = true;
  definition->SetObjectScope(scope);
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
  control->accessible_label = {};
  control->rows = {};
  control->kind = ui::UiTextControlKind::kLabel;
  control->enabled = true;
  control->visible = true;
  control->read_only = true;
  control->revision = 0;
  ui::linux::LinuxTextControlPresenter::ptr presenter;
  if (id == kClock) {
    presenter = LinuxCalendarClockPresenter::ptr::Create(ae::CreateWith{*app.domain});
  } else {
    presenter = ui::linux::LinuxTextControlPresenter::ptr::Create(ae::CreateWith{*app.domain});
  }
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
  auto presenter = ui::linux::LinuxPushButtonPresenter::ptr::Create(ae::CreateWith{*app.domain});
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

CalendarChoice::ptr AddChoice(
    CalendarApplication& app, std::uint32_t id, CalendarSetting setting, int selection,
    std::initializer_list<std::pair<char const*, char const*>> options) {
  auto choice = CalendarChoice::ptr::Create(ae::CreateWith{*app.domain});
  choice->application = CalendarApplication::ptr::MakeFromThis(&app);
  choice->setting = setting;
  choice->selection_index = selection;
  for (auto const& [english, russian] : options) {
    auto row = ui::UiListRow::ptr::Create(ae::CreateWith{*app.domain});
    row->primary_text = Label(*app.domain, english);
    AppendTranslation(*row->primary_text, russian);
    choice->rows.push_back(std::move(row));
  }

  auto presenter = LinuxCalendarDropDownPresenter::ptr::Create(ae::CreateWith{*app.domain});
  presenter->container = choice;
  presenter->window_presenter = app.main_window->presenter;
  presenter->control_id = id;
  presenter->layout_x = 0;
  presenter->layout_y = 0;
  presenter->layout_width = 162;
  presenter->layout_height = 28;
  presenter->notify_list_selection_change = true;
  app.presenters.push_back(std::move(presenter));
  return choice;
}

}  // namespace

void BuildCalendarSupply(ae::RamDomainStorage& storage) {
  ae::Domain domain{storage};
  ae::Domain::ObjectIdSequence supply_ids{domain, ae::ObjId{2000}, ae::ObjId{2999}};
  auto app = CalendarApplication::ptr::Create(ae::CreateWith{domain}.with_id(kCalendarRootId));
  app->status = CalendarStatus::Unconfigured;
  app->session = {};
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
  settings.children = {Control(kCalendarLanguageControl, 110, 28),
                       Control(kCalendarThemeControl, 154, 28)};
  ui::UiLayoutNode periods;
  periods.flow = ui::UiLayoutFlow::kHorizontal;
  periods.gap = 8;
  periods.children = {Control(kCalendarHorizonControl, 143, 28),
                       Control(kCalendarPeriodControl, 144, 28)};
  main_content.children = {Control(kStatus, 280, 22), std::move(buttons), std::move(settings),
                           std::move(periods), Control(kMeetings, 280, 100, 1)};
  ui::UiLayoutNode widget_content;
  widget_content.flow = ui::UiLayoutFlow::kVertical;
  widget_content.padding = 14;
  widget_content.gap = 8;
  widget_content.children = {Control(kClock, 180, 42), Control(kNextMeeting, 0, 24)};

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
  auto list = LinuxCalendarMeetingListPresenter::ptr::Create(ae::CreateWith{domain});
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
  app->local.preferences->value = {.language = 0, .theme = ui::UiThemeMode::kAuto, .pinned = false, .main_visible = true, .widget_visible = true, .main_maximized = false, .widget_maximized = false};
  AppendTranslation(*app->main_window->presenter->title, "Календарь Google");
  AppendTranslation(*app->widget_window->presenter->title, "Ближайшая встреча");
  AppendTranslation(*app->controls.connect->label, "Подключить");
  AppendTranslation(*app->controls.refresh->label, "Обновить");
  AppendTranslation(*app->controls.disconnect->label, "Отключить");
  app->local.view = CalendarViewState::ptr::Create(ae::CreateWith{domain});
  app->local.view->horizon_index = 2;
  app->local.view->top_row = 0;
  app->local.view->period_index = kDefaultCalendarPeriodIndex;

  // The historical bases of the existing LOCAL roots are stored in profiles.
  // Allocate them before extending the supplied graph with the settings UI.
  FinalizeDistilledGraph(*app);
  list->application = app;
  list->view = app->local.view;
  {
    ae::Domain::ObjectIdSequence settings_ids{domain, ae::ObjId{3000}, ae::ObjId{3999}};
    app->controls.language = AddChoice(*app, kCalendarLanguageControl, CalendarSetting::Language, 0,
                                       {{"English", "English"}, {"Русский", "Русский"}});
    app->controls.theme = AddChoice(*app, kCalendarThemeControl, CalendarSetting::Theme, 0,
                                   {{"System theme", "Системная тема"}, {"Light theme", "Светлая тема"},
                                    {"Dark theme", "Тёмная тема"}, {"Soft dark theme", "Мягкая тёмная тема"}});
    app->controls.horizon = AddChoice(*app, kCalendarHorizonControl, CalendarSetting::Horizon,
        app->local.view->horizon_index, {{"Widget: 1 day", "Виджет: 1 день"},
                                         {"Widget: 3 days", "Виджет: 3 дня"},
                                         {"Widget: 7 days", "Виджет: 7 дней"},
                                         {"Widget: 14 days", "Виджет: 14 дней"},
                                         {"Widget: 30 days", "Виджет: 30 дней"}});
    app->controls.period = AddChoice(*app, kCalendarPeriodControl, CalendarSetting::Period,
        app->local.view->period_index, {{"Events: 1 day", "События: 1 день"},
                                        {"Events: 3 days", "События: 3 дня"},
                                        {"Events: 7 days", "События: 7 дней"},
                                        {"Events: 14 days", "События: 14 дней"},
                                        {"Events: 30 days", "События: 30 дней"}});
    FinalizeDistilledGraph(*app);
    app->CaptureBaseState();
  }

  {
    ae::Domain::ObjectIdSequence user_ids{domain, kCalendarUserStateId, ae::ObjId{4999}};
    app->user_state = CalendarUserState::ptr::Create(ae::CreateWith{domain});
    app->user_state->meetings.clear();
    app->user_state->last_sync_unix_seconds = 0;
    app->user_state->cache_owner.clear();
    FinalizeDistilledGraph(*app);
    app->CaptureBaseState();
  }
  BuildCalendarPrefabs(*app);
  SaveDistilledRoot(*app);
}

}  // namespace apptraverse::example::calendar
