#include "calendar_app_graph.h"

#include <initializer_list>
#include <utility>

#include "apptraverse/distill.h"
#include "apptraverse/platform/macos/macos_ui_presenters.h"
#include "apptraverse/ui/ui_locale_settings.h"
#include "apptraverse/ui/ui_presented_window_composition.h"
#include "calendar_presenters.h"

namespace apptraverse::example::calendar {
namespace {

using Translations = std::pair<char const*, char const*>;

void MarkConstant(ae::Obj& object) {
  auto scope = object.object_scope();
  scope.is_constant = true;
  object.SetObjectScope(scope);
}

ui::UiLocalizationString::ptr Label(ae::Domain& domain, Translations text) {
  auto label = ui::UiLocalizationString::ptr::Create(ae::CreateWith{domain});
  MarkConstant(*label);
  for (auto const* translation : {text.first, text.second}) {
    auto value = ui::UiString::ptr::Create(ae::CreateWith{domain}.with_flags(ae::ObjFlags::kUnloadedByDefault));
    MarkConstant(*value);
    value->utf8 = translation;
    label->strings.push_back(std::move(value));
  }
  return label;
}

ui::UiLayoutNode Control(unsigned id, double width, double height, double grow = 0) {
  return {.control_id = id, .min_width = width, .min_height = height, .grow = grow};
}

ui::UiLayoutNode Group(ui::UiLayoutFlow flow, double gap, double padding,
                       std::initializer_list<ui::UiLayoutNode> children) {
  return {.flow = flow, .padding = padding, .gap = gap, .children = children};
}

ui::UiDesktopWindow::ptr Window(ae::Domain& domain, Translations title,
    int x, int y, int width, int height, ui::UiLayoutNode content,
    ui::UiLocaleSettings::ptr const& locale, ui::UiDeviceState::ptr const& device) {
  auto window = ui::UiDesktopWindow::ptr::Create(ae::CreateWith{domain});
  window->BootstrapFrame(x, y, width, height, ui::UiDesktopWindow::InitialPlacement::Explicit);
  auto presenter = ui::macos::MacDesktopWindowPresenter::ptr::Create(ae::CreateWith{domain});
  auto layout = ui::UiLayoutState::ptr::Create(ae::CreateWith{domain});
  auto definition = ui::UiLayoutDefinition::ptr::Create(ae::CreateWith{domain});
  MarkConstant(*definition);
  definition->root = std::move(content);
  layout->Bootstrap(std::move(definition), false, {});
  ui::ComposePresentedWindow(window, presenter, Label(domain, title), locale, layout, device);
  return window;
}

template <class Presenter>
void SetControlSlot(Presenter& presenter, ui::UiDesktopWindow const& window,
                    unsigned id, int width, int height) {
  presenter.window_presenter = window.presenter;
  presenter.control_id = id;
  presenter.layout_x = 0;
  presenter.layout_y = 0;
  presenter.layout_width = width;
  presenter.layout_height = height;
}

ui::UiTextControl::ptr AddText(CalendarApplication& app, ui::UiDesktopWindow const& window,
                               unsigned id, char const* text) {
  auto control = ui::UiTextControl::ptr::Create(ae::CreateWith{*app.domain});
  control->text = text;
  control->accessible_label = {};
  control->rows = {};
  control->kind = ui::UiTextControlKind::kLabel;
  control->enabled = true;
  control->visible = true;
  control->read_only = true;
  control->revision = 0;
  auto presenter = CalendarMacTextPresenter::ptr::Create(ae::CreateWith{*app.domain});
  presenter->control = control;
  presenter->window_presenter = window.presenter;
  presenter->control_id = id;
  app.presenters.push_back(std::move(presenter));
  return control;
}

CalendarButton::ptr AddButton(CalendarApplication& app, unsigned id,
                              CalendarCommand command, Translations text, int width) {
  auto button = CalendarButton::ptr::Create(ae::CreateWith{*app.domain});
  button->application = CalendarApplication::ptr::MakeFromThis(&app);
  button->command = command;
  button->label = Label(*app.domain, text);
  button->BootstrapSetEnabled(false);
  auto presenter = ui::macos::MacPushButtonPresenter::ptr::Create(ae::CreateWith{*app.domain});
  presenter->button = button;
  SetControlSlot(*presenter, *app.main_window, id, width, 30);
  app.presenters.push_back(std::move(presenter));
  return button;
}

CalendarChoice::ptr AddChoice(CalendarApplication& app, ui::UiDesktopWindow const& window,
                              unsigned id, CalendarSetting setting, int selection,
                              std::initializer_list<Translations> options) {
  auto choice = CalendarChoice::ptr::Create(ae::CreateWith{*app.domain});
  choice->application = CalendarApplication::ptr::MakeFromThis(&app);
  choice->setting = setting;
  choice->selection_index = selection;
  for (auto const& text : options) {
    auto row = ui::UiListRow::ptr::Create(ae::CreateWith{*app.domain});
    MarkConstant(*row);
    row->primary_text = Label(*app.domain, text);
    row->delete_button = {};
    row->presenter = {};
    choice->rows.push_back(std::move(row));
  }
  auto presenter = CalendarMacChoicePresenter::ptr::Create(ae::CreateWith{*app.domain});
  presenter->container = choice;
  SetControlSlot(*presenter, window, id, 158, 28);
  presenter->notify_list_selection_change = true;
  app.presenters.push_back(std::move(presenter));
  return choice;
}

void AddMeetingList(CalendarApplication& app) {
  auto list = ui::UiListContainer::ptr::Create(ae::CreateWith{*app.domain});
  list->rows.clear();
  list->selection_index = -1;
  app.controls.meetings = list;
  auto presenter = CalendarMacMeetingListPresenter::ptr::Create(ae::CreateWith{*app.domain});
  presenter->container = std::move(list);
  SetControlSlot(*presenter, *app.main_window, kMacCalendarMeetingsControl, 360, 140);
  presenter->notify_list_selection_change = false;
  presenter->application = CalendarApplication::ptr::MakeFromThis(&app);
  presenter->view = app.local.view;
  app.presenters.push_back(std::move(presenter));
}

}  // namespace

void BuildMacCalendarSupply(ae::RamDomainStorage& storage) {
  ae::Domain domain{storage};
  ae::Domain::ObjectIdSequence supply_ids{domain, ae::ObjId{2000}, ae::ObjId{2999}};
  auto app = CalendarApplication::ptr::Create(ae::CreateWith{domain}.with_id(kCalendarRootId));
  app->status = CalendarStatus::Unconfigured;
  app->session = {};
  app->visibility = {.main = true, .widget = true};
  app->local.preferences = CalendarLocal::ptr::Create(ae::CreateWith{domain});
  app->local.preferences->value = {.language = 0, .theme = ui::UiThemeMode::kAuto,
      .pinned = false, .main_visible = true, .widget_visible = true,
      .main_maximized = false, .widget_maximized = false};
  app->local.view = CalendarViewState::ptr::Create(ae::CreateWith{domain});
  app->local.view->horizon_index = 2;
  app->local.view->top_row = 0;
  app->local.view->top_meeting.clear();
  app->local.view->period_index = kDefaultCalendarPeriodIndex;

  auto locale = ui::UiLocaleSettings::ptr::Create(ae::CreateWith{domain});
  locale->BootstrapLanguageIndex(0);
  auto device = ui::UiDeviceState::ptr::Create(ae::CreateWith{domain});
  device->Bootstrap({ui::UiThemeMode::kAuto, false}, {});

  auto main_content = Group(ui::UiLayoutFlow::kVertical, 12, 16, {
      Control(kMacCalendarStatusControl, 270, 22),
      Group(ui::UiLayoutFlow::kHorizontal, 8, 0, {
          Control(kMacCalendarConnectControl, 150, 30),
          Control(kMacCalendarRefreshControl, 95, 30),
          Control(kMacCalendarDisconnectControl, 105, 30)}),
      Group(ui::UiLayoutFlow::kHorizontal, 8, 0, {
          Control(kCalendarLanguageControl, 90, 28),
          Control(kCalendarThemeControl, 150, 28)}),
      Group(ui::UiLayoutFlow::kHorizontal, 8, 0, {
          Control(kCalendarHorizonControl, 150, 28),
          Control(kCalendarPeriodControl, 150, 28)}),
      Control(kMacCalendarMeetingsControl, 270, 100, 1)});
  auto widget_content = Group(ui::UiLayoutFlow::kVertical, 8, 14, {
      Control(kMacCalendarClockControl, 150, 52),
      Control(kMacCalendarNextMeetingControl, 0, 36)});

  app->main_window = Window(domain, {"Google Calendar", "Календарь Google"},
                            110, 90, 650, 410, std::move(main_content), locale, device);
  app->widget_window = Window(domain, {"Next meeting", "Ближайшая встреча"},
                              792, 90, 316, 124, std::move(widget_content), locale, device);
  app->controls.status_text = AddText(*app, *app->main_window, kMacCalendarStatusControl,
                                     "Checking Google Calendar connection");
  app->controls.clock_text = AddText(*app, *app->widget_window, kMacCalendarClockControl, "");
  app->controls.next_meeting_text = AddText(*app, *app->widget_window,
                                            kMacCalendarNextMeetingControl, "");
  app->controls.connect = AddButton(*app, kMacCalendarConnectControl, CalendarCommand::Connect,
                                    {"Connect Google Calendar", "Подключить"}, 150);
  app->controls.refresh = AddButton(*app, kMacCalendarRefreshControl, CalendarCommand::Refresh,
                                    {"Refresh", "Обновить"}, 95);
  app->controls.disconnect = AddButton(*app, kMacCalendarDisconnectControl, CalendarCommand::Disconnect,
                                       {"Disconnect", "Отключить"}, 105);
  AddMeetingList(*app);

  {
    ae::Domain::ObjectIdSequence settings_ids{domain, ae::ObjId{3000}, ae::ObjId{3999}};
    app->controls.language = AddChoice(*app, *app->main_window, kCalendarLanguageControl, CalendarSetting::Language, 0,
                                       {{"English", "English"}, {"Русский", "Русский"}});
    app->controls.theme = AddChoice(*app, *app->main_window, kCalendarThemeControl, CalendarSetting::Theme, 0,
                                   {{"System theme", "Системная тема"}, {"Light theme", "Светлая тема"},
                                    {"Dark theme", "Тёмная тема"}, {"Soft dark theme", "Мягкая тёмная тема"}});
    app->controls.horizon = AddChoice(*app, *app->main_window, kCalendarHorizonControl, CalendarSetting::Horizon,
        app->local.view->horizon_index, {{"Widget: 1 day", "Виджет: 1 день"},
                                         {"Widget: 3 days", "Виджет: 3 дня"},
                                         {"Widget: 7 days", "Виджет: 7 дней"},
                                         {"Widget: 14 days", "Виджет: 14 дней"},
                                         {"Widget: 30 days", "Виджет: 30 дней"}});
    app->controls.period = AddChoice(*app, *app->main_window, kCalendarPeriodControl, CalendarSetting::Period,
        app->local.view->period_index, {{"Events: 1 day", "События: 1 день"},
                                        {"Events: 3 days", "События: 3 дня"},
                                        {"Events: 7 days", "События: 7 дней"},
                                        {"Events: 14 days", "События: 14 дней"},
                                        {"Events: 30 days", "События: 30 дней"}});
  }

  app->user_state = CalendarUserState::ptr::Create(ae::CreateWith{domain}.with_id(kCalendarUserStateId));
  app->user_state->meetings.clear();
  app->user_state->last_sync_unix_seconds = 0;
  app->user_state->cache_owner.clear();
  FinalizeDistilledGraph(*app);
  BuildCalendarPrefabs(*app);
  SaveDistilledRoot(*app);
}

}  // namespace apptraverse::example::calendar
