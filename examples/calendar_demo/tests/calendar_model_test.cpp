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
  auto const distant = now + duration_cast<seconds>(days{5}).count();
  return {CalendarStatus::Ready,
          {{"next", "Planning meeting", "https://meet.example/planning", now + 120, now + 1920, false},
           {"later", "Design meeting", {}, now + 3600, now + 7200, false},
           {"today", "Company holiday", {}, midnight, next_midnight, true},
           {"distant", "Team offsite", {}, distant, distant + 3600, false}}};
}

enum class Stage {
  kInitial,
  kDisconnected,
  kConnecting,
  kReady,
  kPeriodShortened,
  kIndependentHorizon,
  kHorizonShortened,
  kWidgetHidden,
  kCleared,
  kDone,
};

void CheckRestoredView(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                       ae::RamDomainStorage& backing, int expected_period) {
  ApplicationModelRuntime runtime;
  ModelObjectProxy proxy{[&runtime](auto work) { runtime.Post(std::move(work)); }};
  ApplicationModelSessionHooks<CalendarApplication> hooks;
  hooks.prepare = [](CalendarApplication& model) { model.Prepare([](CalendarCommand) {}); };
  hooks.persist = [](CalendarApplication&) { return 0; };

  bool restored = false;
  auto const publish = [&](ApplicationPublicationKind kind) {
    Check(kind == ApplicationPublicationKind::Initial, "restored view publishes once");
    auto const bytes = runtime.TakePublishedCopyForUiApply();
    ApplicationUiSession mirror{bytes, nullptr, proxy, nullptr, false};
    auto const& app = static_cast<CalendarApplication const&>(mirror.root());
    Check(app.controls.period->selection_index == expected_period &&
              app.controls.horizon->selection_index == 1,
          "main period and widget horizon restore independently");
    runtime.NotifyPublicationConsumed();
    restored = true;
    runtime.RequestStop();
  };

  auto const result = RunClientLocalApplicationModelSession(
      user, local, backing, {}, kCalendarRootId, runtime, publish, hooks);
  Check(result == 0 && restored, "restored headless calendar session completed");
}

void RunSessionWithoutNativeWindows() {
  ae::RamDomainStorage user, local, backing;
  BuildCalendarSupply(backing);
  // Earlier LOCAL snapshots reference these supplied historical base IDs.
  // Reusing an ID for a different graph can corrupt an otherwise valid load.
  auto const preferences_base = backing.ReadObjectScope(ae::ObjId{2103});
  auto const view_base = backing.ReadObjectScope(ae::ObjId{2104});
  Check(preferences_base && preferences_base->root_id == ae::ObjId{2034} &&
            view_base && view_base->root_id == ae::ObjId{2040},
        "Calendar supply preserves historical LOCAL object identities");

  ApplicationModelRuntime runtime;
  ModelObjectProxy proxy{[&runtime](auto work) { runtime.Post(std::move(work)); }};
  std::optional<ApplicationUiSession> mirror;
  std::vector<CalendarCommand> service_commands;
  Stage stage = Stage::kInitial;
  ae::ObjId view_id;

  ApplicationModelSessionHooks<CalendarApplication> hooks;
  hooks.prepare = [&](CalendarApplication& model) {
    model.Prepare([&service_commands](CalendarCommand command) { service_commands.push_back(command); });
  };
  hooks.persist = [&](CalendarApplication& model) {
    auto const& view = model.local.view;
    view_id = view.id();
    auto const result = ae::DomainGraph{view.domain()}.SaveRoot(view.cached(), view_id);
    Check(result.IsOk(), "save calendar device view");
    return 0;
  };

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
        Check(controls.period->selection_index == kDefaultCalendarPeriodIndex &&
                  controls.horizon->selection_index == 2,
              "fresh calendar defaults to 30 days and widget defaults to 7 days");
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
        Check(labels.size() == 4 && labels[0].find("Planning meeting") != labels[0].npos &&
                  labels[2].find("Company holiday") != labels[2].npos &&
                  labels[3].find("Team offsite") != labels[3].npos,
              "the default period publishes timed, all-day, and distant events");
        Check(controls.next_meeting_text->text.find("Planning meeting") != std::string::npos &&
                  !app.reminder_id.empty() && app.reminder_url == "https://meet.example/planning",
              "next meeting and reminder use the upcoming timed event");
        stage = Stage::kPeriodShortened;
        proxy.Invoke(controls.period.id(), &ui::UiListContainer::SubmitListRowSelectionChangedById,
                     controls.period->rows.front().id());
        break;
      }
      case Stage::kPeriodShortened: {
        Check(controls.period->selection_index == 0 && controls.meetings->rows.size() == 3 &&
                  controls.horizon->selection_index == 2 &&
                  service_commands == std::vector{CalendarCommand::Connect},
              "the 1-day main period filters the current snapshot locally");
        auto distant_only = ConnectedCalendar();
        distant_only.events.erase(distant_only.events.begin(), distant_only.events.begin() + 3);
        stage = Stage::kIndependentHorizon;
        proxy.Invoke(kCalendarRootId, &CalendarApplication::Receive, std::move(distant_only));
        break;
      }
      case Stage::kIndependentHorizon:
        Check(controls.meetings->rows.empty() &&
                  controls.next_meeting_text->text.find("Team offsite") != std::string::npos,
              "the widget still shows a meeting filtered out of the main list");
        stage = Stage::kHorizonShortened;
        proxy.Invoke(controls.horizon.id(), &ui::UiListContainer::SubmitListRowSelectionChangedById,
                     controls.horizon->rows[1].id());
        break;
      case Stage::kHorizonShortened:
        Check(controls.period->selection_index == 0 && controls.meetings->rows.empty() &&
                  controls.horizon->selection_index == 1 &&
                  controls.next_meeting_text->text == "No upcoming timed meetings",
              "shortening the widget horizon independently hides a distant meeting");
        stage = Stage::kWidgetHidden;
        proxy.Invoke(kCalendarRootId, &CalendarApplication::RequestWindowAction,
                     CalendarWindowAction::HideWidget);
        break;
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
  Check(local.state.contains(view_id) && !user.state.contains(view_id), "view is device-local");
  CheckRestoredView(user, local, backing, 0);

  // A previous profile had only the widget horizon and scroll position in S0.
  auto& view_layers = local.state.at(view_id)->at(CalendarViewState::kClassId);
  Check(view_layers.contains(0) && view_layers.erase(1) == 1, "construct a saved S0-only profile");
  CheckRestoredView(user, local, backing, kDefaultCalendarPeriodIndex);
}

}  // namespace

int main() {
  EnsureCoreObjectRegistration();
  ui::windows::EnsureWinControlPresenterRegistration();
  RegisterCalendarModel();
  RunSessionWithoutNativeWindows();
  return EXIT_SUCCESS;
}
