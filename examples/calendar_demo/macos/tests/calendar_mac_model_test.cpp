#include <chrono>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "apptraverse/application_ui_session.h"
#include "apptraverse/distill.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/single_file_user_storage.h"
#include "common/calendar_model.h"
#include "macos/calendar_app_graph.h"
#include "macos/calendar_presenters.h"

namespace {

using namespace apptraverse;
using namespace apptraverse::example::calendar;

constexpr char kOwner[] = "mac-headless-calendar-fixture";

void Require(bool condition, std::string_view description) {
  if (condition) return;
  std::cerr << "macOS Calendar model: " << description << '\n';
  std::exit(EXIT_FAILURE);
}

template <typename T>
void Save(ae::ObjPtr<T> const& root) {
  auto const result = ae::DomainGraph{root.domain()}.SaveRoot(root.cached(), root.id());
  Require(result.IsOk(), "save native root");
}

void ReloadNativeStore(ae::RamDomainStorage const& source, ae::RamDomainStorage& destination) {
  std::vector<std::uint8_t> bytes;
  Require(SerializeUserStorage(source, bytes) && !bytes.empty(), "encode native store");
  Require(DeserializeUserStorage(destination, bytes), "decode native store");
}

// Run on the model session thread without activating native presenters. UI
// commands traverse the same proxy and published mirror as the SwiftUI host.
class Session {
 public:
  void Run(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
           ae::RamDomainStorage& backing, auto const& on_projection) {
    ApplicationModelSessionHooks<CalendarApplication> hooks;
    hooks.prepare = [&](CalendarApplication& app) {
      app.Prepare([&](CalendarCommand command) { service_commands.push_back(command); });
    };
    hooks.persist = [&](CalendarApplication& app) {
      Save(app.user_state);
      Save(app.local.preferences);
      Save(app.local.view);
      Save(app.main_window->device_state);
      return 0;
    };
    auto publish = [&](ApplicationPublicationKind kind) {
      auto bytes = runtime.TakePublishedCopyForUiApply();
      if (kind == ApplicationPublicationKind::Initial) {
        mirror_.emplace(bytes, nullptr, proxy, nullptr, false);
      } else {
        Require(mirror_.has_value(), "incremental publication follows initial graph");
        mirror_->ApplyStructural(bytes);
      }
      runtime.NotifyPublicationConsumed();
      on_projection(static_cast<CalendarApplication&>(mirror_->root()));
    };
    auto const result = RunClientLocalApplicationModelSession(
        user, local, backing, CollectMacCalendarSupplyConstantIds(backing),
        kCalendarRootId, runtime, publish, hooks);
    Require(result == 0, "model session completed");
  }

  void Receive(CalendarSnapshot snapshot, std::int64_t now) {
    proxy.Invoke(kCalendarRootId, &CalendarApplication::ReceiveAt, std::move(snapshot), now);
  }

  ApplicationModelRuntime runtime;
  ModelObjectProxy proxy{[this](auto work) { runtime.Post(std::move(work)); }};
  std::vector<CalendarCommand> service_commands;

 private:
  std::optional<ApplicationUiSession> mirror_;
};

void ProduceProfile(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                    ae::RamDomainStorage& backing, std::int64_t now) {
  Session session;
  int step = 0;
  ae::ObjId local_preferences, local_view, device;
  session.Run(user, local, backing, [&](CalendarApplication& app) {
    switch (step++) {
      case 0:
        Require(app.main_window.id() != app.widget_window.id(), "distinct window identities");
        Require(!app.main_window->presenter->NativeChildParentHandle(), "no native windows in headless run");
        Require(app.user_state.id() == kCalendarUserStateId, "stable USER root identity");
        local_preferences = app.local.preferences.id();
        local_view = app.local.view.id();
        device = app.main_window->device_state.id();
        session.Receive({CalendarStatus::Ready,
            {{"ended", "Ended before read", {}, now - 300, now - 1, false},
             {"ongoing", "Ongoing at snapshot", {}, now - 120, now + 120, false},
             {"next", "Cached next meeting", {}, now + 3600, now + 5400, false}},
             false, kOwner}, now);
        break;
      case 1:
        Require(app.status == CalendarStatus::Ready && app.controls.meetings->rows.size() == 2,
                "successful snapshot publishes current items and drops expired input");
        Require(app.controls.next_meeting_text->text.find("Cached next meeting") != std::string::npos,
                "widget projects the upcoming timed meeting");
        session.proxy.Invoke(app.controls.theme.id(),
            &ui::UiListContainer::SubmitListRowSelectionChangedById, app.controls.theme->rows[3].id());
        session.proxy.Invoke(app.controls.horizon.id(),
            &ui::UiListContainer::SubmitListRowSelectionChangedById, app.controls.horizon->rows[0].id());
        session.proxy.Invoke(app.controls.period.id(),
            &ui::UiListContainer::SubmitListRowSelectionChangedById, app.controls.period->rows[1].id());
        session.proxy.Invoke(kCalendarRootId, &CalendarApplication::SetPreference,
                             CalendarSetting::PinWidget, 1);
        break;
      default:
        if (app.controls.theme->selection_index != 3 || app.controls.horizon->selection_index != 0 ||
            app.controls.period->selection_index != 1 || !app.local.preferences->value.pinned) return;
        Require(session.service_commands.empty(), "changing LOCAL view does not call the service");
        session.runtime.RequestStop();
        break;
    }
  });
  Require(step > 2 && user.state.contains(kCalendarUserStateId), "snapshot persisted as a distinct USER root");
  Require(local.state.contains(local_preferences) && local.state.contains(local_view) &&
              local.state.contains(device) && !local.state.contains(kCalendarUserStateId),
          "preferences, view and device are LOCAL");
  Require(!user.state.contains(local_preferences) && !user.state.contains(local_view) &&
              !user.state.contains(device) && !user.state.contains(kCalendarRootId),
          "USER has neither LOCAL state nor transient Calendar projection");
}

void VerifyOfflineRecovery(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                            ae::RamDomainStorage& backing, std::int64_t now) {
  Session session;
  int step = 0;
  session.Run(user, local, backing, [&](CalendarApplication& app) {
    switch (step++) {
      case 0:
        Require(app.controls.theme->selection_index == 3 && app.controls.horizon->selection_index == 0 &&
                    app.controls.period->selection_index == 1 && app.local.preferences->value.pinned,
                "cold session restores device preferences independently");
        session.Receive({CalendarStatus::Offline, {}, false, kOwner}, now + 10);
        break;
      case 1:
        Require(app.status == CalendarStatus::Offline && app.controls.meetings->rows.size() == 2 &&
                    app.controls.status_text->text.find("Last synced") != std::string::npos &&
                    app.controls.next_meeting_text->text.find("Cached next meeting") != std::string::npos,
                "offline startup publishes saved USER and freshness to both surfaces");
        session.proxy.Invoke(kCalendarRootId, &CalendarApplication::AdvanceClockAt, now + 120);
        break;
      case 2:
        Require(app.status == CalendarStatus::Offline && app.controls.meetings->rows.size() == 1 &&
                    app.session.meetings.size() == 1 && app.session.meetings.front().id == "next",
                "clock ingress expires the ongoing item at its exact endpoint while offline");
        Require(app.controls.refresh->enabled(), "users can retry from an offline profile");
        app.controls.refresh->QueueClickFromUi(session.proxy);
        session.Receive({CalendarStatus::Ready,
            {{"new", "Recovered meeting", {}, now + 7200, now + 9000, false}}, false, kOwner}, now + 121);
        break;
      case 3:
        Require(session.service_commands == std::vector{CalendarCommand::Refresh} &&
                    app.status == CalendarStatus::Ready && app.controls.meetings->rows.size() == 1 &&
                    app.session.meetings.front().id == "new",
                "the refresh action reaches the service and recovery replaces USER");
        session.runtime.RequestStop();
        break;
      default:
        Require(false, "unexpected publication after verification");
    }
  });
  Require(step == 4, "completed offline-to-online sequence");
}

}  // namespace

int main() {
  RegisterMacCalendar();
  ae::RamDomainStorage backing, user, local;
  BuildMacCalendarSupply(backing);
  auto const now = std::chrono::floor<std::chrono::seconds>(
      std::chrono::system_clock::now()).time_since_epoch().count();
  ProduceProfile(user, local, backing, now);
  ae::RamDomainStorage cold_user, cold_local;
  ReloadNativeStore(user, cold_user);
  ReloadNativeStore(local, cold_local);
  VerifyOfflineRecovery(cold_user, cold_local, backing, now);
  std::cout << "PASS: macOS Calendar model, native USER and LOCAL, offline expiration and refresh\n";
}
