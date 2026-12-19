#include <chrono>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "apptraverse/application_ui_session.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/distill.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/single_file_user_storage.h"
#include "common/calendar_model.h"
#include "windows/calendar_app_graph.h"
#include "windows/calendar_presenters.h"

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

void CheckSupplyOwnership(ae::RamDomainStorage& backing) {
  ae::Domain domain{backing};
  auto app = LoadApplication<CalendarApplication>(domain, kCalendarRootId);
  for (auto window : {app->main_window, app->widget_window}) {
    window.Load();
    window->layout_state.Load();
    auto const definition = window->layout_state->definition.id();
    auto const scope = backing.ReadObjectScope(definition);
    Check(scope.has_value() && backing.IsConstantObject(definition),
          "both supplied layout definitions have constant native object scopes");
    Check(!backing.IsConstantObject(window.id()) &&
              !backing.IsConstantObject(window->layout_state.id()),
          "windows and layout state remain mutable model nodes");
  }
  Check(!backing.IsConstantObject(app.id()) &&
            !backing.IsConstantObject(app->controls.meetings.id()) &&
            !backing.IsConstantObject(app->controls.status_text.id()) &&
            !backing.IsConstantObject(app->controls.connect.id()) &&
            !backing.IsConstantObject(app->local.preferences.id()) &&
            !backing.IsConstantObject(app->local.view.id()),
        "UI and LOCAL preferences retain mutable scopes");
}

void RunReminderDeliveryAcknowledgments() {
  ae::RamDomainStorage backing;
  BuildCalendarSupply(backing);
  for (bool const delivered_first : {false, true}) {
    ae::RamDomainStorage session;
    OverlayDomainStorage overlay{session, backing, CollectCalendarSupplyConstantIds(backing)};
    ae::Domain domain{overlay};
    auto app = LoadApplication<CalendarApplication>(domain, kCalendarRootId);
    app->Prepare([](CalendarCommand) { Check(false, "reminder delivery does not invoke service I/O"); });
    app->SetImmediateEventCompaction(false);
    app->SetJournalRetentionPolicy({});
    app->SetJournalCompactionBlocked(true);
    auto first = ConnectedCalendar();
    first.events.resize(1);
    app->Receive(first);
    auto const first_sequence = app->session.reminder_sequence;
    auto const first_id = app->session.reminder_id;
    if (delivered_first) {
      app->AcknowledgeReminder(first_sequence);
      Check(app->session.acknowledged_reminder_sequence == first_sequence,
            "successful native submission is a model acknowledgment Event");
    }
    auto combined = first;
    auto second = first.events.front();
    second.id = "second";
    second.title = "Second meeting";
    second.meeting_url = "https://meet.example/second";
    combined.events.push_back(second);
    app->Receive(combined);
    auto const second_sequence = app->session.reminder_sequence;
    Check(second_sequence == first_sequence + 1 && app->session.reminded.size() == 2,
          "a new due identity creates one new notification decision");
    if (delivered_first) {
      Check(app->session.pending_reminders.size() == 1 &&
                app->session.reminder_title == "Second meeting" &&
                app->session.reminder_url == "https://meet.example/second",
            "after acknowledgment only the newly due meeting needs delivery");
    } else {
      Check(app->session.pending_reminders.size() == 2 && app->session.reminder_id == first_id &&
                app->session.reminder_title == "Planning meeting and 1 more" &&
                app->session.reminder_url.empty(),
            "an unavailable native tray combines new meetings with undelivered eligible meetings");
    }
    auto const acknowledged_before = app->session.acknowledged_reminder_sequence;
    auto const generation_before = app->Generation();
    app->AcknowledgeReminder(first_sequence);
    app->AcknowledgeReminder(second_sequence + 1);
    Check(app->session.acknowledged_reminder_sequence == acknowledged_before &&
              app->Generation() == generation_before,
          "stale and future native acknowledgments do not mutate the model");
    app->AcknowledgeReminder(second_sequence);
    auto const generation_after = app->Generation();
    app->AcknowledgeReminder(second_sequence);
    Check(app->Generation() == generation_after &&
              app->session.acknowledged_reminder_sequence == second_sequence,
          "repeated successful acknowledgments are idempotent");
    auto const expected_pending = app->session.pending_reminders;
    app->session.acknowledged_reminder_sequence = 0;
    bool const replayed = app->TryReplayFromBase();
    Check(replayed && app->session.acknowledged_reminder_sequence == second_sequence &&
              app->session.pending_reminders == expected_pending &&
              app->session.reminder_sequence == second_sequence,
          "native replay restores delivery acknowledgment and pending decisions");
    app->Receive(combined);
    Check(app->session.reminder_sequence == second_sequence && app->session.reminded.size() == 2,
          "a repeated snapshot after replay cannot reissue acknowledged reminders");
    auto const saved = ae::DomainGraph{&domain}.SaveRoot(app.cached(), kCalendarRootId);
    Check(saved.IsOk(), "save native delivery acknowledgment to RAM");
    std::vector<std::uint8_t> bytes;
    ae::RamDomainStorage restored;
    bool const encoded = SerializeUserStorage(session, bytes);
    bool const decoded = DeserializeUserStorage(restored, bytes);
    Check(encoded && decoded, "roundtrip acknowledged decisions through native RAM bytes");
    OverlayDomainStorage cold_overlay{restored, backing, CollectCalendarSupplyConstantIds(backing)};
    ae::Domain cold_domain{cold_overlay};
    auto cold = LoadApplication<CalendarApplication>(cold_domain, kCalendarRootId);
    Check(cold->session.acknowledged_reminder_sequence == second_sequence,
          "native storage serializes acknowledgment without a runtime delivery cache");
    auto third = second;
    third.id = "third";
    third.title = "Third meeting";
    combined.events.push_back(third);
    cold->Receive(std::move(combined));
    Check(cold->session.reminder_sequence == second_sequence + 1 &&
              cold->session.pending_reminders.size() == 1 &&
              cold->session.reminder_title == "Third meeting",
          "restored acknowledgment excludes delivered meetings from the next due group");
  }
}

void RunNativeSnapshotAndDecisionReplay() {
  ae::RamDomainStorage backing, session;
  BuildCalendarSupply(backing);
  CheckSupplyOwnership(backing);
  auto snapshot = ConnectedCalendar();
  // Both due identities must be remembered, even though presentation groups
  // them into one reminder. A repeated service item is only one decision.
  auto second = snapshot.events.front();
  second.id = "parallel";
  second.title = "Parallel meeting";
  snapshot.events.push_back(second);
  snapshot.events.push_back(second);
  auto const first_identity = snapshot.events.front().id + "@" +
      std::to_string(snapshot.events.front().start_unix_seconds);
  auto const second_identity = second.id + "@" + std::to_string(second.start_unix_seconds);
  std::vector<std::string> const expected_decisions{first_identity, second_identity};
  std::size_t saved_journal_size{};
  {
    OverlayDomainStorage overlay{session, backing, CollectCalendarSupplyConstantIds(backing)};
    ae::Domain domain{overlay};
    auto app = LoadApplication<CalendarApplication>(domain, kCalendarRootId);
    int service_commands = 0;
    app->Prepare([&](CalendarCommand) { ++service_commands; });
    app->SetImmediateEventCompaction(false);
    app->SetJournalRetentionPolicy({});
    app->SetJournalCompactionBlocked(true);
    app->Receive(snapshot);
    Check(app->session.meetings.size() == snapshot.events.size() &&
              app->session.meetings.front() == snapshot.events.front() &&
              app->session.meetings.back() == snapshot.events.back(),
          "service snapshot is authoritative native model data");
    Check(app->session.reminded == expected_decisions && app->session.reminder_id == first_identity &&
              app->session.reminder_title == "Planning meeting and 1 more" && app->session.reminder_url.empty(),
          "grouped reminders record every unique due identity");
    app->Receive(snapshot);
    Check(app->session.reminded == expected_decisions && app->session.reminder_id == first_identity,
          "a repeated snapshot does not issue a duplicate reminder");
    auto const journal_size = app->journal.size();
    auto const rows = ui::ResolvePresentedListRowPrimaryTexts(*app->controls.meetings, 0);
    app->session.meetings.clear();
    app->session.reminded.clear();
    bool const replayed = app->TryReplayFromBase();
    Check(replayed && app->session.meetings.size() == snapshot.events.size() &&
              app->session.reminded == expected_decisions && app->journal.size() == journal_size &&
              app->session.reminder_title == "Planning meeting and 1 more" && service_commands == 0,
          "native base and journal replay restore snapshot and grouped decisions without service I/O");
    Check(ui::ResolvePresentedListRowPrimaryTexts(*app->controls.meetings, 0) == rows,
          "replaying decisions preserves the native meeting list");
    auto const first_sequence = app->session.reminder_sequence;
    auto survivor = snapshot;
    survivor.events.erase(survivor.events.begin());
    app->Receive(survivor);
    Check(app->session.reminder_id == second_identity &&
              app->session.reminder_title == "Parallel meeting" &&
              app->session.pending_reminders == std::vector<std::string>{second_identity} &&
              app->session.reminder_sequence == first_sequence,
          "cancelling the first grouped meeting selects its survivor without a new notification");
    survivor.events[survivor.events.size() - 2].meeting_url = "https://meet.example/updated";
    survivor.events.back().meeting_url = "https://meet.example/updated";
    app->Receive(std::move(survivor));
    Check(app->session.reminder_url == "https://meet.example/updated" &&
              app->session.reminder_sequence == first_sequence,
          "an active reminder follows its current meeting URL without notifying again");
    app->Receive({CalendarStatus::Disconnected, {}});
    Check(app->session.meetings.empty() && app->controls.meetings->rows.empty() &&
              app->session.reminder_id.empty() && app->session.reminded.empty() && app->session.pending_reminders.empty(),
          "explicit disconnect clears private data and the account session's reminder decisions");
    app->Receive(snapshot);
    Check(app->session.reminder_id == first_identity && app->session.reminded == expected_decisions &&
              app->controls.meetings->rows.size() == snapshot.events.size() &&
              app->session.reminder_sequence == first_sequence + 1,
          "a new connection session can remind the same upcoming meetings");
    app->AdvanceClockAt(snapshot.events.front().start_unix_seconds);
    Check(app->session.reminder_id.empty() && app->session.reminder_url.empty() && app->session.pending_reminders.empty() &&
              app->session.reminded == expected_decisions,
          "clock ingress clears pending reminders exactly when their meetings start");
    app->Receive(snapshot);
    Check(app->session.reminder_id.empty() && app->session.reminded == expected_decisions,
          "later snapshots cannot reissue a reminder already decided in this session");
    bool const reconnected_replay = app->TryReplayFromBase();
    Check(reconnected_replay && app->session.reminder_id.empty() && app->session.reminded == expected_decisions &&
              service_commands == 0,
          "replay preserves reminder expiration and performs no service calls");
    saved_journal_size = app->journal.size();
    auto const result = ae::DomainGraph{&domain}.SaveRoot(app.cached(), kCalendarRootId);
    Check(result.IsOk(), "save the model and its native journal to session RAM");
  }
  // Exercise native encoding without touching a profile or writing private data
  // to disk. The receiving graph has no prepared service callback.
  std::vector<std::uint8_t> bytes;
  bool const encoded = SerializeUserStorage(session, bytes);
  ae::RamDomainStorage restored;
  bool const decoded = DeserializeUserStorage(restored, bytes);
  Check(encoded && decoded && !bytes.empty(), "roundtrip session-only native storage bytes");
  {
    OverlayDomainStorage overlay{restored, backing, CollectCalendarSupplyConstantIds(backing)};
    ae::Domain domain{overlay};
    auto app = LoadApplication<CalendarApplication>(domain, kCalendarRootId);
    Check(app->session.meetings.size() == snapshot.events.size() && app->session.reminded == expected_decisions &&
              app->session.reminder_id.empty() && app->journal.size() == saved_journal_size,
          "native RAM roundtrip retains authoritative data and decisions");
    bool const replayed = app->TryReplayFromBase();
    Check(replayed && app->session.meetings.front() == snapshot.events.front() &&
              app->session.reminded == expected_decisions && app->session.reminder_id.empty(),
          "a fresh domain replays the retained native model journal");
    app->Receive(snapshot);
    Check(app->session.reminded == expected_decisions && app->session.reminder_id.empty(),
          "native restore has no runtime reminder cache to lose");
    auto rescheduled = snapshot;
    rescheduled.events.front().start_unix_seconds += 30;
    app->Receive(std::move(rescheduled));
    Check(app->session.reminded.size() == 3 && !app->session.reminder_id.empty() &&
              app->session.reminder_title == "Planning meeting" &&
              app->session.reminder_url == "https://meet.example/planning",
          "a rescheduled timed meeting has a new reminder identity");
    auto cancelled = snapshot;
    cancelled.events.erase(cancelled.events.begin());
    app->Receive(std::move(cancelled));
    Check(app->session.reminder_id.empty() && app->session.reminder_title.empty() &&
              app->session.reminder_url.empty() && app->session.pending_reminders.empty() && app->session.reminded.size() == 3,
          "a cancelled reminder clears its pending URL without forgetting prior decisions");
  }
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
      user, local, backing, CollectCalendarSupplyConstantIds(backing),
      kCalendarRootId, runtime, publish, hooks);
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
                  !app.session.reminder_id.empty() && app.session.reminder_url == "https://meet.example/planning",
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
                  app.session.reminder_id.empty() && !controls.disconnect->enabled() && service_commands.size() == 2 &&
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
      user, local, backing, CollectCalendarSupplyConstantIds(backing),
      kCalendarRootId, runtime, publish, hooks);
  Check(result == 0 && stage == Stage::kDone, "headless calendar session completed");
  Check(local.state.contains(view_id) && !user.state.contains(view_id), "view is device-local");
  Check(!local.state.contains(kCalendarRootId) && !user.state.contains(kCalendarRootId),
        "private calendar snapshots and decisions remain outside persisted USER and LOCAL");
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
  EnsureCalendarPresenterRegistration();
  RegisterCalendarModel();
  RunReminderDeliveryAcknowledgments();
  RunNativeSnapshotAndDecisionReplay();
  RunSessionWithoutNativeWindows();
  return EXIT_SUCCESS;
}
