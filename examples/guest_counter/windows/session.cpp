#include "session.h"
#include "../common/counter.h"
#include "counter_supply.h"
#include "apptraverse/application_profile.h"
#if GUEST_COUNTER_HOSTING
#include "client.h"
#include "apptraverse/aether_connection.h"
#include <thread>
#endif

#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"

namespace guest_counter {
int RunSession(DesktopProfileDirectories const& profile, ApplicationModelRuntime& runtime,
               ApplicationPublishedCallback published, ui::UiDeviceEnvironment environment) {
  ae::RamDomainStorage user, local;
  if (!LoadUserStorageFile(user, profile.user) || !LoadUserStorageFile(local, profile.local))
    return 1;
  if (!user.state.empty() && !user.state.contains(ae::ObjId{kApplication})) return 1;
  if (local.state.contains(ae::ObjId{kApplication})) return 1;
  ae::RamDomainStorage backing;
  auto const& supply = embedded_distilled::guest_counter::kEmbeddedGraph;
  InstallEmbeddedDistilledBacking(backing, supply);
  ApplicationModelSessionHooks<Application> hooks;
#if GUEST_COUNTER_HOSTING
  std::unique_ptr<Client> client;
  std::jthread clock;
#endif
  auto persist = [&](Application& app) {
    ui::SavePresentedWindow(app.window);
    ae::DomainGraph graph{app.domain};
    auto root = Application::ptr::MakeFromThis(&app);
    if (graph.SaveRoot(root.cached(), root.id()).IsErr()) return 1;
    if (!graph.SaveRoot(app.window->device_state.cached(), app.window->device_state.id()).IsOk())
      return 1;
    auto room = app.ActiveRoom();
    if (room.is_valid()) {
      auto& delivery = room->local_state;
      if (delivery.is_valid() && graph.SaveRoot(delivery.as_obj_ptr().cached(), delivery.id()).IsErr()) return 1;
    }
    return SaveUserStorageFile(user, profile.user) && SaveUserStorageFile(local, profile.local)
        ? 0 : 1;
  };
  hooks.prepare = [&](Application& app) {
    app.Prepare();
    app.window->device_state->ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
    app.ConfigureSharing(apptraverse::profile::kApplicationService, apptraverse::profile::kAccounts);
#if GUEST_COUNTER_HOSTING
    auto service = apptraverse::profile::kApplicationServiceUid;
    auto connection = OpenAetherConnection(profile.local / "aether", "Guest Counter", {},
        false, true, {}, service, {}, AetherStreamRouting::CloudRelay);
    auto transport = apptraverse::profile::kLocalWorker
        ? MakeAetherServiceTransport(connection) : MakeDirectAetherTransport(connection);
    client = std::make_unique<Client>(runtime, app, backing, std::move(transport),
        service, [&] { return persist(app) == 0; }, [connection, service](std::string_view command) {
          return SendAetherServiceMessage(*connection, service, command, [](bool) {});
        });
    // Only the transport needs a service clock. It never polls the UI or the count.
    clock = std::jthread([&](std::stop_token stop) {
      while (!stop.stop_requested()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        if (!runtime.TryPost([&](ae::Domain&) { client->Tick(); })) break;
      }
    });
#endif
  };
  hooks.persist = [&](Application& app) {
#if GUEST_COUNTER_HOSTING
    clock.request_stop();
    clock.join();
    client.reset();
#endif
    return persist(app);
  };
  return RunClientLocalApplicationModelSession(user, local, backing, EmbeddedSupplyConstantIdSet(supply),
      ae::ObjId{kApplication}, runtime, std::move(published), hooks);
}
}
