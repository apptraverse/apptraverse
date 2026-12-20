#include <chrono>
#include <ctime>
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
#include "apptraverse/single_file_user_storage.h"
#include "common/calendar_model.h"
#ifdef _WIN32
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "windows/calendar_app_graph.h"
#include "windows/calendar_presenters.h"
#else
#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "linux/calendar_app_graph.h"
#include "linux/calendar_presenters.h"
#endif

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
  auto native = static_cast<std::time_t>(now);
  std::tm local{};
#ifdef _WIN32
  Check(localtime_s(&local, &native) == 0, "read local fixture date");
#else
  Check(localtime_r(&native, &local) != nullptr, "read local fixture date");
#endif
  auto const day = sys_days{year{local.tm_year + 1900} / month{static_cast<unsigned>(local.tm_mon + 1)} /
                            std::chrono::day{static_cast<unsigned>(local.tm_mday)}};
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
    app->BindRuntimePrefabs();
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
    cold->BindRuntimePrefabs();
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
    app->BindRuntimePrefabs();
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
    app->BindRuntimePrefabs();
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
              "headless mirror has no mounted native window");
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

  auto& view_layers = local.state.at(view_id)->at(CalendarViewState::kClassId);
  Check(view_layers.size() == 1 && view_layers.contains(0) && ValidateCalendarPartitions(user, local),
        "period, horizon and scroll share the single S0 view layer");
  view_layers.emplace(1, view_layers.at(0));
  Check(!ValidateCalendarPartitions(user, local) && view_layers.contains(1),
        "unsupported view layers are rejected without rewriting the profile");
}

void RunPersistentOfflineCalendar() {
  using namespace std::chrono;
  ae::RamDomainStorage backing, user;
  BuildCalendarSupply(backing);
  std::tm local{};
  local.tm_year = 130;
  local.tm_mon = 5;
  local.tm_mday = 15;
  local.tm_hour = 12;
  local.tm_isdst = -1;
  auto const now = static_cast<std::int64_t>(std::mktime(&local));
  Check(now > 0, "construct deterministic local midday for all-day fixture");
  auto const today = sys_days{year{local.tm_year + 1900} / month{static_cast<unsigned>(local.tm_mon + 1)} /
                              day{static_cast<unsigned>(local.tm_mday)}};
  auto const tomorrow = duration_cast<seconds>((today + days{1}).time_since_epoch()).count();
  auto const yesterday = duration_cast<seconds>((today - days{1}).time_since_epoch()).count();
  {
    OverlayDomainStorage overlay{user, backing, CollectCalendarSupplyConstantIds(backing)};
    ae::Domain domain{overlay};
    auto app = LoadApplication<CalendarApplication>(domain, kCalendarRootId);
    app->Prepare([](CalendarCommand) {});
    Check(app->user_state.id() == kCalendarUserStateId, "USER has a stable independent root identity");
    app->user_state->SetImmediateEventCompaction(false);
    app->user_state->SetJournalRetentionPolicy({});
    app->user_state->SetJournalCompactionBlocked(true);
    CalendarSnapshot fresh{CalendarStatus::Ready,
      {{"past", "Expired timed", {}, now - 100, now, false},
       {"ongoing", "Ongoing timed", {}, now - 20, now + 30, false},
       {"future", "Future timed", {}, now + 120, now + 600, false},
       {"today", "Local all-day", {}, tomorrow - 86400, tomorrow, true},
       {"old-day", "Expired all-day", {}, yesterday - 86400, yesterday, true}}};
    app->ReceiveAt(fresh, now);
    Check(app->user_state->meetings.size() == 3 && app->session.meetings.size() == 3 &&
              app->user_state->last_sync_unix_seconds == now && app->controls.meetings->rows.size() == 3,
          "successful snapshot persists USER and prunes completed items while keeping ongoing and local all-day items");
    app->ReceiveAt({CalendarStatus::Offline, {{"bogus", "Stale service cache", {}, now, now + 500, false}}}, now + 1);
    Check(app->user_state->meetings.size() == 3 && app->user_state->meetings.front().id == "ongoing" &&
              app->user_state->last_sync_unix_seconds == now &&
              app->controls.status_text->text.find("Last synced") != std::string::npos,
          "offline service snapshots preserve USER and expose the last successful synchronization");
    app->AdvanceClockAt(now + 30);
    Check(app->user_state->meetings.size() == 2 && app->controls.meetings->rows.size() == 2 &&
              app->user_state->meetings.front().id == "future",
          "the clock expires an ongoing item exactly at its end through native Events without network I/O");
    auto const generation = app->user_state->Generation();
    app->AdvanceClockAt(now + 31);
    Check(generation == app->user_state->Generation(), "clock does not journal duplicate expiration decisions");
    auto const expected = app->user_state->meetings;
    app->user_state->meetings.clear();
    Check(app->user_state->TryReplayFromBase() && app->user_state->meetings.size() == expected.size() &&
              app->user_state->meetings.front().id == expected.front().id && app->user_state->last_sync_unix_seconds == now,
          "native USER journal replays snapshot and exact expiration decisions");
    auto const saved = ae::DomainGraph{&domain}.SaveRoot(app->user_state.cached(), kCalendarUserStateId);
    Check(saved.IsOk(), "save independent USER root to ordinary RAM storage");
    Check(user.state.contains(kCalendarUserStateId) && !user.state.contains(app->local.view.id()) &&
              !user.state.contains(app->local.preferences.id()) && !user.state.contains(kCalendarRootId),
          "persisted USER excludes LOCAL preferences and transient application projection");
  }
  std::vector<std::uint8_t> bytes;
  ae::RamDomainStorage restored;
  bool const encoded = SerializeUserStorage(user, bytes);
  bool const decoded = DeserializeUserStorage(restored, bytes);
  Check(encoded && decoded && !bytes.empty(), "native USER storage roundtrips across a restart");
  OverlayDomainStorage overlay{restored, backing, CollectCalendarSupplyConstantIds(backing)};
  ae::Domain domain{overlay};
  auto app = LoadApplication<CalendarApplication>(domain, kCalendarRootId);
  app->Prepare([](CalendarCommand) {});
  app->ReceiveAt({CalendarStatus::Offline, {}}, now + 32);
  Check(app->user_state->meetings.size() == 2 && app->controls.meetings->rows.size() == 2 &&
            app->controls.next_meeting_text->text.find("Future timed") != std::string::npos &&
            app->user_state->last_sync_unix_seconds == now,
        "cold offline startup restores upcoming events, widget and freshness from USER");
  app->ReceiveAt({CalendarStatus::Offline, {}, false, "other-client"}, now + 33);
  app->AdvanceClockAt(now + 601);
  Check(app->controls.meetings->rows.empty() && app->user_state->last_sync_unix_seconds == now &&
            app->controls.status_text->text.find("Last synced") == std::string::npos,
        "a different OAuth client cannot display old USER data even after clock expiration");
  app->ReceiveAt({CalendarStatus::Ready, {{"bound", "Bound account", {}, now + 4000, now + 8000, false}},
                  false, "bound-client"}, now + 602);
  app->ReceiveAt({CalendarStatus::Offline, {}, false, "bound-client"}, now + 603);
  Check(app->controls.meetings->rows.size() == 1 && app->user_state->cache_owner == "bound-client",
        "a successful snapshot binds USER cache to the publishing OAuth client");
  app->ReceiveAt({CalendarStatus::Connecting, {}, true, "bound-client"}, now + 604);
  app->ReceiveAt({CalendarStatus::Offline, {}, false, "bound-client"}, now + 605);
  Check(app->controls.meetings->rows.empty() && app->user_state->last_sync_unix_seconds == 0,
        "a fresh Google grant invalidates old account data before an unsuccessful calendar read");
  app->ReceiveAt({CalendarStatus::Ready,
                  {{"future", "Future timed", {}, now + 120, now + 600, false},
                   {"today", "Local all-day", {}, tomorrow - 86400, tomorrow, true}}}, now + 32);
  app->ReceiveAt({CalendarStatus::Disconnected, {}}, now + 33);
  Check(app->controls.meetings->rows.empty() && app->user_state->meetings.size() == 2,
        "signed-out startup hides cached events while retaining USER");
  app->ReceiveAt({CalendarStatus::Ready, {{"new", "Updated online", {}, now + 400, now + 800, false}}}, now + 34);
  Check(app->user_state->meetings.size() == 1 && app->user_state->meetings.front().id == "new" &&
            app->user_state->last_sync_unix_seconds == now + 34,
        "successful recovery replaces cached data and advances synchronization time");
  app->Submit(CalendarCommand::Disconnect);
  Check(app->user_state->meetings.empty() && app->user_state->last_sync_unix_seconds == 0,
        "explicit logout clears USER before asynchronous service shutdown");
  app->ReceiveAt({CalendarStatus::Ready, {{"late", "Late reply", {}, now + 500, now + 900, false}}}, now + 35);
  Check(app->user_state->meetings.empty(), "a late successful reply cannot repopulate USER during logout");
}

void RunCalendarPartitionTransfer() {
  using namespace std::chrono;
  auto const now = floor<seconds>(system_clock::now()).time_since_epoch().count();
  ae::RamDomainStorage backing, user_a, local_a, user_b, local_b;
  BuildCalendarSupply(backing);
  auto const supply_constants = CollectCalendarSupplyConstantIds(backing);
  auto const local_roots = CollectClientLocalRoots(backing);
  auto run = [&](ae::RamDomainStorage& user, ae::RamDomainStorage& local, auto action) {
    Check(ValidateCalendarPartitions(user, local), "open valid Calendar S0 partitions");
    ClientLocalDomainStorage partitions{user, local, backing, local_roots};
    OverlayDomainStorage overlay{partitions, backing, supply_constants};
    ae::Domain domain{overlay};
    auto app = LoadApplication<CalendarApplication>(domain, kCalendarRootId);
    app->Prepare([](CalendarCommand) { Check(false, "transfer performs no network I/O"); });
    action(*app);
    auto save = [&](auto const& root) {
      auto const result = ae::DomainGraph{&domain}.SaveRoot(root.cached(), root.id());
      Check(result.IsOk(), "checkpoint the current model root");
    };
    save(app->user_state);
    save(app->local.preferences);
    save(app->local.view);
    save(app->main_window->device_state);
    Check(user.state.contains(kCalendarUserStateId), "calendar snapshots belong to USER");
    Check(local.state.contains(app->local.view.id()), "changed view belongs to LOCAL");
    Check(local.state.contains(app->local.preferences.id()), "changed preferences belong to LOCAL");
    Check(ValidateCalendarPartitions(user, local), "each writable root belongs to exactly one layer");
  };
  auto seed = [&](CalendarApplication& app, bool donor) {
    app.SetPreference(CalendarSetting::Period, donor ? 1 : 3);
    app.SetPreference(CalendarSetting::Language, donor ? 1 : 0);
    app.SetPreference(CalendarSetting::PinWidget, donor ? 0 : 1);
    app.ReceiveAt({CalendarStatus::Ready,
        {{"first", donor ? "Source" : "Destination", {}, now - 100, now + 60, false},
         {"middle", "Middle", {}, now + 300, now + 500, false},
         {"anchor", "Meeting to keep visible", {}, now + 600, now + 800, false}},
        false, "fixture"}, now);
    app.SetListTop(donor ? 1 : 2);
  };
  run(user_a, local_a, [&](CalendarApplication& app) { seed(app, true); });
  run(user_b, local_b, [&](CalendarApplication& app) { seed(app, false); });
  Check(!ValidateCalendarPartitions(local_b, user_a) && !ValidateCalendarPartitions(user_a, user_a),
        "reject swapped or overlapping writable owners");
  auto cold = [](ae::RamDomainStorage& source, ae::RamDomainStorage& destination) {
    std::vector<std::uint8_t> bytes;
    Check(SerializeUserStorage(source, bytes) && DeserializeUserStorage(destination, bytes),
          "roundtrip native profile bytes");
  };
  ae::RamDomainStorage transferred, recipient;
  cold(user_a, transferred);
  cold(local_b, recipient);
  run(transferred, recipient, [&](CalendarApplication& app) {
    app.ReceiveAt({CalendarStatus::Offline, {}, false, "fixture"}, now + 10);
    Check(app.session.meetings.size() == 3 && app.session.meetings.front().title == "Source" &&
              app.local.preferences->value.pinned && app.local.preferences->value.language == 0 &&
              app.local.view->period_index == 3 &&
              app.local.view->top_row == 2, "USER A restores with the period, pin and scroll of LOCAL B");
    auto const anchor = app.local.view->top_meeting;
    app.AdvanceClockAt(now + 60);
    Check(!anchor.empty() && app.local.view->top_row == 1 &&
              app.local.view->top_meeting == anchor && app.session.meetings.at(1).id == "anchor",
          "expiration keeps the same first visible meeting through a LOCAL Event");
  });
  ae::RamDomainStorage restarted_user, restarted_local;
  cold(transferred, restarted_user);
  cold(recipient, restarted_local);
  run(restarted_user, restarted_local, [&](CalendarApplication& app) {
    app.ReceiveAt({CalendarStatus::Offline, {}, false, "fixture"}, now + 61);
    Check(app.local.view->top_row == 1 && app.session.meetings.size() == 2,
          "offline restart preserves the adjusted anchor and expired USER state");
    app.ReceiveAt({CalendarStatus::Ready,
        {{"new", "Inserted", {}, now + 100, now + 120, false},
         {"middle", "Middle", {}, now + 300, now + 500, false},
         {"anchor", "Renamed", {}, now + 600, now + 800, false}}, false, "fixture"}, now + 62);
    Check(app.local.view->top_row == 2, "insertion before a renamed meeting restores its identity");
    app.ReceiveAt({CalendarStatus::Disconnected, {}, true}, now + 63);
    Check(app.local.view->top_meeting.empty() && app.local.view->top_row == 0,
          "clearing account data also clears the device scroll referent");
  });
}

void RunAuthoredPrefabInstances() {
  ae::RamDomainStorage backing, user;
  BuildCalendarSupply(backing);
  OverlayDomainStorage overlay{user, backing, CollectCalendarSupplyConstantIds(backing)};
  ae::Domain domain{overlay};
  auto app = LoadApplication<CalendarApplication>(domain, kCalendarRootId);
  auto const source = app->prefabs.snapshot.id();
  Check(!app->prefabs.snapshot.is_loaded(), "authored Event prefab remains lazy after graph load");
  Check(source != ae::ObjId{} && backing.IsConstantObject(source),
        "snapshot prefab has a supplied constant identity");
  app->Prepare([](CalendarCommand) {});
  app->SetImmediateEventCompaction(false);
  app->SetJournalRetentionPolicy({});
  app->SetJournalCompactionBlocked(true);
  app->Receive(ConnectedCalendar());
  bool cloned_snapshot = false;
  for (auto const& record : app->journal) {
    if (record.event->origin_id() == source) {
      Check(record.event.id() != source && !record.event->object_scope().is_constant,
            "a committed Event is a dynamic instance with its own identity");
      cloned_snapshot = true;
    }
  }
  Check(cloned_snapshot, "snapshot ingress clones the typed supplied Event");
  Check(!app->prefabs.snapshot.is_loaded(), "temporary prefab materialization is released after Clone");
  auto const& row = app->controls.meetings->rows.front();
  Check(row.id() != app->prefabs.meeting_row.id() &&
            row->origin_id() == app->prefabs.meeting_row.id(),
        "runtime meeting rows are prefab instances");
  auto& slots = row->primary_text.Load()->strings;
  Check(slots.size() == 2 && slots[0].id() == slots[1].id(),
        "row cloning preserves shared localized text aliases");
  auto supplied_row = app->prefabs.meeting_row.Load();
  Check(row->primary_text.id() != supplied_row->primary_text.id() &&
            slots[0].id() != supplied_row->primary_text.Load()->strings[0].id(),
        "runtime row and nested text retain independent identities");
  auto const language = app->local.preferences->value.language;
  auto const title = app->main_window->presenter->title;
  Check(title->strings[language].is_loaded() && !title->strings[1 - language].is_loaded(),
        "only the active static label language stays materialized");
  for (int const selected_language : {1, 0}) {
    app->SetPreference(CalendarSetting::Language, selected_language);
    auto const& title_slots = app->main_window->presenter->title->strings;
    auto const& button_slots = app->controls.connect->label->strings;
    auto const& choice_slots = app->controls.theme->rows.front()->primary_text->strings;
    Check(title_slots[selected_language].is_loaded() &&
              !title_slots[1 - selected_language].is_loaded() &&
              button_slots[selected_language].is_loaded() &&
              !button_slots[1 - selected_language].is_loaded() &&
              choice_slots[selected_language].is_loaded() &&
              !choice_slots[1 - selected_language].is_loaded(),
          "RU and EN switches retain only the selected static language resources");
  }
}

}  // namespace

int main() {
  EnsureCoreObjectRegistration();
#ifdef _WIN32
  ui::windows::EnsureWinControlPresenterRegistration();
#else
  ui::linux::EnsureLinuxUiPresenterRegistration();
#endif
  EnsureCalendarPresenterRegistration();
  RegisterCalendarModel();
  RunAuthoredPrefabInstances();
  RunReminderDeliveryAcknowledgments();
  RunNativeSnapshotAndDecisionReplay();
  RunSessionWithoutNativeWindows();
  RunPersistentOfflineCalendar();
  RunCalendarPartitionTransfer();
  return EXIT_SUCCESS;
}
