#include <chrono>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "apptraverse/application_ui_session.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "common/calendar_model.h"
#include "windows/calendar_app_graph.h"

namespace {

using namespace apptraverse;
using namespace apptraverse::example::calendar;

void Check(bool condition, std::string_view description) {
  if (condition) return;
  std::cerr << "calendar_model_test: " << description << '\n';
  std::exit(EXIT_FAILURE);
}

CalendarSnapshot ConnectedCalendar() {
  using namespace std::chrono;
  auto const timestamp = floor<seconds>(system_clock::now());
  auto const now = timestamp.time_since_epoch().count();
  auto const day = floor<days>(timestamp);
  auto const midnight = duration_cast<seconds>(day.time_since_epoch()).count();
  auto const next_midnight = duration_cast<seconds>((day + days{1}).time_since_epoch()).count();
  return {CalendarStatus::Ready,
          {{"next", "Planning meeting", "https://meet.example/planning", now + 120, now + 1920, false},
           {"later", "Design meeting", {}, now + 3600, now + 7200, false},
           {"today", "Company holiday", {}, midnight, next_midnight, true}}};
}

enum class Stage { kInitial, kDisconnected, kConnecting, kReady, kWidgetHidden, kCleared, kDone };

void RunSessionWithoutNativeWindows() {
  ae::RamDomainStorage user, local, backing;
  BuildCalendarSupply(backing);

  ApplicationModelRuntime runtime;
  ModelObjectProxy proxy{[&runtime](auto work) { runtime.Post(std::move(work)); }};
  std::optional<ApplicationUiSession> mirror;
  std::vector<CalendarCommand> service_commands;
  Stage stage = Stage::kInitial;

  ApplicationModelSessionHooks<CalendarApplication> hooks;
  hooks.prepare = [&](CalendarApplication& model) {
    model.Prepare([&service_commands](CalendarCommand command) { service_commands.push_back(command); });
  };
  hooks.persist = [](CalendarApplication&) { return 0; };

  auto const publish = [&](ApplicationPublicationKind kind) {
    auto const bytes = runtime.TakePublishedCopyForUiApply();
    Check(!bytes.empty(), "model publication is available to the mirror");
    if (kind == ApplicationPublicationKind::Initial) {
      Check(stage == Stage::kInitial, "one initial publication");
      mirror.emplace(bytes, nullptr, proxy, nullptr, false);
    } else {
      Check(mirror.has_value(), "incremental publication follows initialization");
      mirror->ApplyStructural(bytes);
    }
    runtime.NotifyPublicationConsumed();

    auto const& app = static_cast<CalendarApplication const&>(mirror->root());
    auto const& controls = app.controls;
    switch (stage) {
      case Stage::kInitial:
        Check(app.main_window.id() != app.widget_window.id(), "two distinct supplied windows");
        Check(app.main_window->presenter->NativeChildParentHandle() == nullptr,
              "headless mirror has no mounted Win32 window");
        Check(app.status == CalendarStatus::Unconfigured && !controls.connect->enabled(),
              "unconfigured calendar cannot connect");
        stage = Stage::kDisconnected;
        proxy.Invoke(kCalendarRootId, &CalendarApplication::Receive,
                     CalendarSnapshot{CalendarStatus::Disconnected, {}});
        break;
      case Stage::kDisconnected:
        Check(app.status == CalendarStatus::Disconnected && controls.connect->enabled() &&
                  controls.meetings->rows.empty(), "disconnected result opens the Connect action");
        stage = Stage::kConnecting;
        controls.connect->QueueClickFromUi(proxy);
        break;
      case Stage::kConnecting:
        Check(app.status == CalendarStatus::Connecting && !controls.connect->enabled() &&
                  service_commands == std::vector{CalendarCommand::Connect},
              "mirror button queues the model action exactly once");
        stage = Stage::kReady;
        proxy.Invoke(kCalendarRootId, &CalendarApplication::Receive, ConnectedCalendar());
        break;
      case Stage::kReady: {
        Check(app.status == CalendarStatus::Ready && controls.refresh->enabled() &&
                  controls.disconnect->enabled(), "ready state exposes Refresh and Disconnect");
        auto const labels = ui::ResolvePresentedListRowPrimaryTexts(*controls.meetings, 0);
        Check(labels.size() == 3 && labels[0].find("Planning meeting") != labels[0].npos &&
                  labels[2].find("Company holiday") != labels[2].npos,
              "the same model publishes timed and all-day events to the mirror");
        Check(controls.next_meeting_text->text.find("Planning meeting") != std::string::npos &&
                  !app.reminder_id.empty() && app.reminder_url == "https://meet.example/planning",
              "next meeting and reminder use the upcoming timed event");
        stage = Stage::kWidgetHidden;
        proxy.Invoke(kCalendarRootId, &CalendarApplication::RequestWindowAction,
                     CalendarWindowAction::HideWidget);
        break;
      }
      case Stage::kWidgetHidden:
        Check(app.visibility.main && !app.visibility.widget,
              "widget visibility is changed by a model action");
        stage = Stage::kCleared;
        controls.disconnect->QueueClickFromUi(proxy);
        proxy.Invoke(kCalendarRootId, &CalendarApplication::Receive,
                     CalendarSnapshot{CalendarStatus::Disconnected, {}});
        break;
      case Stage::kCleared:
        Check(app.status == CalendarStatus::Disconnected && controls.meetings->rows.empty() &&
                  app.reminder_id.empty() && !controls.disconnect->enabled() && service_commands.size() == 2 &&
                  service_commands.back() == CalendarCommand::Disconnect,
              "disconnect command and cleared snapshot follow the same model route");
        stage = Stage::kDone;
        runtime.RequestStop();
        break;
      case Stage::kDone:
        Check(false, "unexpected publication after shutdown");
        break;
    }
  };

  int const result = RunClientLocalApplicationModelSession(
      user, local, backing, {}, kCalendarRootId, runtime, publish, hooks);
  Check(result == 0 && stage == Stage::kDone, "headless calendar session completed");
}

}  // namespace

int main() {
  EnsureCoreObjectRegistration();
  ui::windows::EnsureWinControlPresenterRegistration();
  RegisterCalendarModel();
  RunSessionWithoutNativeWindows();
  return EXIT_SUCCESS;
}
