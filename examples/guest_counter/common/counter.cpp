#include "counter.h"

#include <cstdlib>
#include <limits>

#include "apptraverse/object_clone.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"

namespace guest_counter {
APPTRAVERSE_REGISTER(Counter);
APPTRAVERSE_REGISTER(Change);
APPTRAVERSE_REGISTER(CounterButton);
APPTRAVERSE_REGISTER(RoomButton);
APPTRAVERSE_REGISTER(Application);
APPTRAVERSE_REGISTER(Attach);
APPTRAVERSE_REGISTER(RoomUpdate);

void RegisterModel() {
  EnsureSharedNodeRegistration();
  (void)&g_apptraverse_registrar_Counter;
  (void)&g_apptraverse_registrar_Change;
  (void)&g_apptraverse_registrar_CounterButton;
  (void)&g_apptraverse_registrar_RoomButton;
  (void)&g_apptraverse_registrar_Application;
  (void)&g_apptraverse_registrar_Attach;
  (void)&g_apptraverse_registrar_RoomUpdate;
}

bool Counter::CanApply(Change const& event) const {
  return event.operation <= Operation::reset;
}

void Counter::Apply(Change const& event) {
  switch (event.operation) {
    case Operation::increment:
      if (value < std::numeric_limits<std::int64_t>::max()) ++value;
      break;
    case Operation::decrement:
      if (value > std::numeric_limits<std::int64_t>::min()) --value;
      break;
    case Operation::reset:
      value = 0;
      break;
  }
  NoteMaterializedChange();
}

void CounterButton::HandlePushButtonClicked() {
  application->ChangeValue(operation);
}

void Application::ChangeValue(Operation operation) {
  auto event = CloneEventPrefab(prefabs.change);
  if (!event.is_loaded()) std::abort();
  event->operation = operation;
  if (!counter->Submit(std::move(event))) {
    UpdateRoom(Status::unavailable);
    return;
  }
  ProjectValue();
}

void RoomButton::HandlePushButtonClicked() {
  application->Request(command);
}

Counter::ptr Application::ActiveRoom() const {
  if (sharing.retiring.is_valid()) return sharing.retiring;
  return counter->links.empty() ? Counter::ptr{} : counter;
}

bool Application::CommandAvailable(Command command) const {
  if (!hosting_ || sharing.retiring.is_valid()) return false;
  switch (status_) {
    case Status::connecting:
    case Status::signing_in:
    case Status::confirmation:
    case Status::preparing:
    case Status::joining:
    case Status::creating:
    case Status::leaving:
      return false;
    default:
      break;
  }
  if (command == Command::disconnect) return !counter->links.empty();
  return counter->links.empty() && (command != Command::google || accounts_);
}

void Application::Request(Command command) {
  if (!request || !CommandAvailable(command)) return;
  auto address = command == Command::join ? sharing.address->control->text : std::string{};
  if (command == Command::share) UpdateRoom(Status::creating);
  else UpdateRoom(command == Command::disconnect ? Status::preparing : Status::connecting);
  request(command, std::move(address));
}

void Application::ConfigureSharing(bool hosting, bool accounts) {
  hosting_ = hosting;
  accounts_ = accounts;
  if (!hosting_) return UpdateRoom(Status::disabled);
  if (sharing.retiring.is_valid()) return UpdateRoom(Status::leaving);
  UpdateRoom(counter->links.empty() ? Status::local : Status::shared);
}

void Application::UpdateRoom(Status status, std::string detail) {
  auto event = CloneEventPrefab(prefabs.status);
  if (!event.is_loaded()) std::abort();
  event->status = status;
  event->detail = std::move(detail);
  Commit(std::move(event));
}

void Application::Apply(RoomUpdate const& event) {
  status_ = event.status;
  if ((status_ == Status::local || status_ == Status::shared) && !event.detail.empty())
    device_uid_ = event.detail;
  ProjectRoom(event.detail);
  NoteMaterializedChange();
}

void Application::ProjectRoom(std::string const& detail) {
  auto text = sharing.messages.at(static_cast<unsigned>(status_))->Resolve(0);
  if (status_ == Status::confirmation) text += detail;
  sharing.status->control->Materialize(std::move(text), {}, true, true, true);
  auto const show_uid = hosting_ && status_ == Status::shared && !device_uid_.empty();
  sharing.identity->control->Materialize(show_uid ? device_uid_ : std::string{}, {},
                                          show_uid, show_uid, true);
  for (auto const& presenter : sharing.buttons) {
    auto& button = static_cast<RoomButton&>(*presenter->button);
    button.MaterializeEnabled(CommandAvailable(button.command));
  }
  auto& address = *sharing.address->control;
  auto value = address.text;
  if (!hosting_ || ActiveRoom().is_valid() || status_ == Status::local) value.clear();
  address.Materialize(std::move(value), {}, CommandAvailable(Command::join), true, false);
}

void Application::Prepare() {
  SetImmediateEventCompaction(true);
  counter.Load();
  if (sharing.retiring.is_valid()) sharing.retiring.Load();
  ui::LoadPresentedWindow(window);
  auto presenter = window->presenter;
  presenter->locale.Load();
  const auto language = presenter->locale->language_index();
  presenter->title->MaterializeLanguage(language);
  value_label->MaterializeLanguage(language);
  display.Load();
  display->control.Load();
  display->control->MaterializeAccessibleLabel(value_label->Resolve(language));
  for (auto& button : buttons) {
    button.Load();
    button->button.Load();
    button->button->label->MaterializeLanguage(language);
  }
  for (auto& button : sharing.buttons) {
    button.Load();
    button->button.Load();
    button->button->label->MaterializeLanguage(language);
  }
  for (auto& label : sharing.messages) label->MaterializeLanguage(language);
  sharing.address.Load();
  sharing.address->control.Load();
  sharing.address->control->MaterializeAccessibleLabel(sharing.messages.at(0)->Resolve(language));
  sharing.identity.Load();
  sharing.identity->control.Load();
  sharing.identity->control->MaterializeAccessibleLabel(
      sharing.messages.at(static_cast<unsigned>(Status::device_uid))->Resolve(language));
  sharing.status.Load();
  sharing.status->control.Load();
  ConfigureSharing(false, false);
  ProjectValue();
}

void Application::Apply(Attach const& event) {
  sharing.retiring = event.leave_intent ? counter : Counter::ptr{};
  sharing.leave_intent = event.leave_intent;
  counter = event.counter;
  NoteMaterializedChange();
}

void Application::SwitchCounter(Counter::ptr next, std::uint64_t leave_intent) {
  if (!next.is_loaded()) {
    next = Counter::ptr::Create(ae::CreateWith{*domain});
    next->links.clear();
    next->value = 0;
    InitializeRuntimeNode(*next, *this);
  }
  next->CopyMaterializedChangeNotifierFrom(*this);
  auto event = CloneEventPrefab(prefabs.attach);
  if (!event.is_loaded()) std::abort();
  event->counter = std::move(next);
  event->leave_intent = leave_intent;
  Commit(std::move(event));
  ConfigureSharing(hosting_, accounts_);
  ProjectValue();
}

void Application::ProjectValue() {
  auto text = std::to_string(counter->value);
  if (display->control->text != text)
    display->control->Materialize(std::move(text), {}, true, true, true);
}
}  // namespace guest_counter
