#include "minimal_app_lifecycle.h"
#include "minimal_application.h"
#include "minimal_app_persistence.h"
#include "minimal_app_prepare.h"
#include "apptraverse/application_model_session.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/single_file_user_storage.h"
#if defined(APPTRAVERSE_MINIMAL_APP_DEBUG_BOOTSTRAP)
#include "minimal_app_graph.h"
#include "minimal_app_window_events.h"
#include "apptraverse/distill.h"
#else
#include "embedded_distilled_minimal_app_supply.h"
#endif

namespace apptraverse::example::minimal {
int RunMinimalApplicationModel(DesktopProfileDirectories profile,
    ApplicationModelRuntime& runtime, ApplicationPublishedCallback on_published,
    ui::UiDeviceEnvironment startup_environment) {
  ae::RamDomainStorage user, local;

#if defined(APPTRAVERSE_MINIMAL_APP_DEBUG_BOOTSTRAP)
  bool const nested_local = profile.local == profile.user / "local";
  auto const run_directory = "debug-run-" + std::to_string(ae::ObjId::GenerateUnique().id());
  profile.user = profile.user / run_directory / "user";
  profile.local = nested_local ? profile.user / "local" : profile.local / run_directory;
  ae::RamDomainStorage backing;
  {
    ae::Domain producer{backing};
    auto application = BuildMinimalApplicationGraph(producer);
    FinalizeDistilledGraph(*application);
    SaveDistilledRoot(*application);
  }

#else
  if (!LoadUserStorageFile(user, profile.user)) {
    WriteFatalStderr("fatal: cannot load MinimalApp USER user.bin\n");
    return 1;
  }
  if (!LoadUserStorageFile(local, profile.local)) {
    WriteFatalStderr("fatal: cannot load MinimalApp LOCAL user.bin\n");
    return 1;
  }
#endif
  if (!ValidateMinimalAppPersistedPartitions(user, local)) return 1;

  ApplicationModelSessionHooks<MinimalApplication> hooks;
  hooks.prepare = [startup_environment](MinimalApplication& application) {
    PrepareMinimalApplicationForRun(application);
    application.main_window->device_state->ObserveEnvironment(
        startup_environment, ui::UiEnvironmentReason::kStartup);
  };
  hooks.persist = [&user, &local, &profile](MinimalApplication& application) {
    int const result = SaveMinimalApplicationEmbeddedUserState(application);
    if (result != 0) return result;
    bool const user_saved = SaveUserStorageFile(user, profile.user);
    bool const local_saved = SaveUserStorageFile(local, profile.local);
    if (!user_saved) WriteFatalStderr("fatal: cannot save MinimalApp USER user.bin\n");
    if (!local_saved) WriteFatalStderr("fatal: cannot save MinimalApp LOCAL user.bin\n");
    return user_saved && local_saved ? 0 : 1;
  };
#if defined(APPTRAVERSE_MINIMAL_APP_DEBUG_BOOTSTRAP)
  return RunClientLocalApplicationModelSession(user, local, backing,
      MinimalSupplyConstantIdSet(), MinimalApplicationRootId(), runtime,
      std::move(on_published), hooks);
#else
  return RunEmbeddedApplicationModelSession(user, local, embedded_distilled::minimal::kEmbeddedGraph,
                                            runtime, std::move(on_published), hooks);
#endif
}
}
