#include "minimal_app_lifecycle.h"

#include <iostream>
#include <utility>

#include "apptraverse/application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/client_local_state.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/ui/ui_presenters.h"
#ifdef APPTRAVERSE_DEBUG_FRESH_START
#include "apptraverse/distill.h"
#include "apptraverse/overlay_domain_storage.h"
#include "minimal_app_graph_linux.h"
#include "minimal_app_window_events.h"
#else
#include "apptraverse/embedded_application_model_session.h"
#include "embedded_distilled_minimal_app_supply.h"
#endif
#include "minimal_app_persistence.h"
#include "minimal_app_prepare.h"
#include "minimal_application.h"

namespace apptraverse::example::minimal {

int RunMinimalApplicationModel(
    DesktopProfileDirectories const& profile,
    ApplicationModelRuntime& runtime,
    ApplicationPublishedCallback on_published,
    ui::UiDeviceEnvironment environment) {
  ae::RamDomainStorage user, local;
#ifdef APPTRAVERSE_DEBUG_FRESH_START
  ae::RamDomainStorage backing;
  {
    ae::Domain producer{backing};
    auto application = BuildLinuxMinimalApplicationGraph(producer);
    FinalizeDistilledGraph(*application);
    SaveDistilledRoot(*application);
  }

#else
  if (!LoadUserStorageFile(user, profile.user)) {
    WriteFatalStderr("cannot read or decode MinimalApp Linux USER user.bin\n");
    return 1;
  }
  if (!LoadUserStorageFile(local, profile.local)) {
    WriteFatalStderr("cannot read or decode MinimalApp Linux LOCAL user.bin\n");
    return 1;
  }
  std::error_code error;
  bool const has_user = std::filesystem::exists(profile.user / "user.bin", error);
  if (error) {
    WriteFatalStderr("cannot inspect MinimalApp Linux USER user.bin\n");
    return 1;
  }
#endif
#ifdef APPTRAVERSE_DEBUG_FRESH_START
  std::cerr << "MINIMAL_APP_FRESH_DEBUG_GRAPH\n";
#else
  std::cerr << (has_user ? "MINIMAL_APP_LOADED_FROM_PROFILE\n"
                         : "MINIMAL_APP_LOADED_FROM_EMBEDDED_BACKING\n");
#endif

  if (!ValidateMinimalAppPersistedPartitions(user, local)) return 1;

  ApplicationModelSessionHooks<MinimalApplication> hooks;
  hooks.prepare = [environment](MinimalApplication& application) {
    PrepareMinimalApplicationForRun(application);
    application.main_window->device_state->ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
  };
  hooks.persist = [&user, &local, &profile](MinimalApplication& application) {
    int const saved = SaveMinimalApplicationEmbeddedUserState(application);
    if (saved != 0) return saved;
    bool const user_saved = SaveUserStorageFile(user, profile.user);
    bool const local_saved = SaveUserStorageFile(local, profile.local);
    if (!user_saved) WriteFatalStderr("cannot write MinimalApp Linux USER user.bin\n");
    if (!local_saved) WriteFatalStderr("cannot write MinimalApp Linux LOCAL user.bin\n");
    return user_saved && local_saved ? 0 : 1;
  };
#ifdef APPTRAVERSE_DEBUG_FRESH_START
  return RunClientLocalApplicationModelSession(user, local, backing,
      MinimalSupplyConstantIdSet(), MinimalApplicationRootId(), runtime,
      std::move(on_published), hooks);
#else
  return RunEmbeddedApplicationModelSession(
      user, local, embedded_distilled::minimal::kEmbeddedGraph, runtime,
      std::move(on_published), hooks);
#endif
}

}  // namespace apptraverse::example::minimal
