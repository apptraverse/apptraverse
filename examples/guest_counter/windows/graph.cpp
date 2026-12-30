#include "counter.h"

#include "apptraverse/distill.h"
#ifndef GUEST_COUNTER_HEADLESS
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/platform/windows/win_ui_push_button_presenter.h"
#include "apptraverse/platform/windows/win_ui_text_control_presenter.h"
#endif
#include "apptraverse/runtime_node.h"
#include "apptraverse/ui/ui_presented_window_composition.h"

namespace guest_counter {
namespace {
#ifdef GUEST_COUNTER_HEADLESS
using WindowPresenter = ui::UiWindowPresenter;
using ButtonPresenter = ui::UiPushButtonPresenter;
using TextPresenter = ui::UiTextControlPresenter;
#else
using WindowPresenter = ui::windows::WinDesktopWindowPresenter;
using ButtonPresenter = ui::windows::WinPushButtonPresenter;
using TextPresenter = ui::windows::WinTextControlPresenter;
#endif
ui::UiLocalizationString::ptr English(Node& owner, char const* text) {
  auto label = ui::UiLocalizationString::ptr::Create(ae::CreateWith{*owner.domain});
  auto slot = ui::UiString::ptr::Create(ae::CreateWith{*owner.domain});
  slot->utf8 = text;
  label->strings = {slot};
  InitializeRuntimeNode(*label, owner);
  return label;
}

struct Action {
  Operation operation;
  std::uint32_t id;
  char const* text;
};
constexpr Action actions[] = {
    {Operation::decrement, 102, "− Decrement"},
    {Operation::increment, 103, "+ Increment"},
    {Operation::reset, 104, "Reset"}
};

struct RoomAction {
  Command command;
  std::uint32_t id;
  char const* text;
};
constexpr RoomAction room_actions[] = {
    {Command::join, 108, "Connect"},
    {Command::google, 109, "Sign in with Google"},
    {Command::disconnect, 110, "Disconnect"},
    {Command::share, 111, "Share"}
};
}  // namespace

Application::ptr BuildGraph(ae::Domain& domain) {
  auto application = Application::ptr::Create(ae::CreateWith{domain}.with_id(kApplication));
  auto prefab = [&](auto& ptr, ae::ObjId::Type id) {
    using P = std::decay_t<decltype(ptr)>;
    ptr = P::Create(ae::CreateWith{domain}.with_id(id));
    ptr->SetObjectScope({{}, {}, true});
    SaveDistilledRoot(*ptr);
    ptr.SetFlags(ptr.flags() | ae::ObjFlags::kUnloadedByDefault);
    ptr.Reset();
  };
  prefab(application->prefabs.change, kChangePrefab);
  prefab(application->prefabs.attach, kAttachPrefab);
  prefab(application->prefabs.join, kJoinPrefab);
  prefab(application->prefabs.leave, kLeavePrefab);
  prefab(application->prefabs.status, kStatusPrefab);
  application->local_root = ClientLocalState::ptr::Create(ae::CreateWith{domain}.with_id(kDevice));
  InitializeRuntimeNode(*application->local_root);
  SaveDistilledRoot(*application->local_root);

  auto device = ui::UiDeviceState::ptr::Create(ae::CreateWith{domain});
  device->Bootstrap({ui::UiThemeMode::kAuto, false}, ui::UiDeviceEnvironment{});
  InitializeRuntimeNode(*device, *application);
  auto locale = ui::UiLocaleSettings::ptr::Create(ae::CreateWith{domain});
  locale->BootstrapLanguageIndex(static_cast<int>(ui::UiLanguage::kEnglish));
  InitializeRuntimeNode(*locale, *application);

  auto layout = ui::UiLayoutDefinition::ptr::Create(ae::CreateWith{domain});
  auto& root = layout->root;
  root.flow = ui::UiLayoutFlow::kVertical;
  root.padding = 16;
  root.gap = 12;
  ui::UiLayoutNode value;
  value.control_id = 101;
  value.min_height = 36;
  value.grow = 1;
  value.alignment = ui::UiLayoutAlignment::kCenter;
  root.children.push_back(value);
  ui::UiLayoutNode row;
  row.flow = ui::UiLayoutFlow::kHorizontal;
  row.gap = 8;
  for (auto const& action : actions) {
    ui::UiLayoutNode button;
    button.control_id = action.id;
    button.min_height = 36;
    button.grow = 1;
    row.children.push_back(button);
  }
  root.children.push_back(row);
  for (auto id : {107u, 105u, 106u}) {
    ui::UiLayoutNode field;
    field.control_id = id;
    field.min_height = 30;
    root.children.push_back(field);
  }
  for (auto first : {108u, 110u}) {
    ui::UiLayoutNode pair;
    pair.flow = ui::UiLayoutFlow::kHorizontal;
    pair.gap = 8;
    for (auto id : {first, first + 1}) {
      ui::UiLayoutNode button;
      button.control_id = id;
      button.grow = 1;
      button.min_height = 36;
      pair.children.push_back(button);
    }
    root.children.push_back(pair);
  }
  auto state = ui::UiLayoutState::ptr::Create(ae::CreateWith{domain});
  state->Bootstrap(layout, false, {});
  InitializeRuntimeNode(*state, *application);
  auto window = ui::UiDesktopWindow::ptr::Create(ae::CreateWith{domain});
  window->BootstrapFrame(120, 80, 550, 372, ui::UiDesktopWindow::InitialPlacement::Explicit);
  auto presenter = WindowPresenter::ptr::Create(ae::CreateWith{domain});
  ui::ComposePresentedWindow(window, presenter, English(*application, "Guest Counter"),
                             locale, state, device);
  InitializeRuntimeNode(*window, *application);
  application->window = window;

  application->counter = Counter::ptr::Create(ae::CreateWith{domain});
  application->counter->value = 0;
  application->counter->links.clear();
  InitializeRuntimeNode(*application->counter, *application);
  application->value_label = English(*application, "Guest count");
  auto text = [&](std::uint32_t id, ui::UiTextControlKind kind, char const* initial) {
    auto control = ui::UiTextControl::ptr::Create(ae::CreateWith{domain});
    control->kind = kind;
    control->text = initial;
    control->accessible_label.clear();
    control->rows.clear();
    control->enabled = true;
    control->visible = true;
    control->revision = 0;
    control->read_only = kind == ui::UiTextControlKind::kLabel;
    InitializeRuntimeNode(*control, *window);
    auto view = TextPresenter::ptr::Create(ae::CreateWith{domain});
    view->control = control;
    view->window_presenter = presenter;
    view->control_id = id;
    return view;
  };
  application->display = text(value.control_id, ui::UiTextControlKind::kLabel, "0");
  application->sharing.status = text(105, ui::UiTextControlKind::kLabel, "");
  application->sharing.address = text(106, ui::UiTextControlKind::kEdit, "");
  application->sharing.identity = text(107, ui::UiTextControlKind::kEdit, "");
  application->sharing.identity->control->read_only = true;
  for (auto label : {"Peer UID", "Select Share or enter a peer UID below.", "Shared counter",
                     "Connecting to the application service…", "Your UID",
                     "Cannot connect to this UID.", "Service unavailable. Try again.",
                     "Sign in in your browser.", "Confirm code in your browser: ",
                     "Sign-in failed.", "Enter a valid UID.", "Requesting to leave the shared counter…",
                     "Waiting for the shared counter…", "Sharing is unavailable.",
                     "Leaving the room. New changes are local.", "Creating your shared counter…"}) {
    application->sharing.messages.push_back(English(*application, label));
  }

  for (auto const& action : actions) {
    auto button = CounterButton::ptr::Create(ae::CreateWith{domain});
    button->application = application;
    button->operation = action.operation;
    button->BootstrapSetEnabled(true);
    button->label = English(*button, action.text);
    InitializeRuntimeNode(*button, *window);
    auto control = ButtonPresenter::ptr::Create(ae::CreateWith{domain});
    control->button = button;
    control->window_presenter = presenter;
    control->control_id = action.id;
    control->layout_x = control->layout_y = control->layout_width = control->layout_height = 0;
    application->buttons.push_back(control);
  }
  for (auto const& action : room_actions) {
    auto button = RoomButton::ptr::Create(ae::CreateWith{domain});
    button->application = application;
    button->command = action.command;
    button->BootstrapSetEnabled(action.command != Command::disconnect);
    button->label = English(*button, action.text);
    InitializeRuntimeNode(*button, *window);
    auto control = ButtonPresenter::ptr::Create(ae::CreateWith{domain});
    control->button = button;
    control->window_presenter = presenter;
    control->control_id = action.id;
    control->layout_x = control->layout_y = control->layout_width = control->layout_height = 0;
    application->sharing.buttons.push_back(control);
  }
  InitializeRuntimeNode(*application);
  return application;
}
}  // namespace guest_counter
