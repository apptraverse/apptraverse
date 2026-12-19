#import "window_catalog_composition.h"

#include <filesystem>
#include <cstdlib>
#include <memory>
#include <string>
#include <set>
#include <utility>

#include "apptraverse/application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/platform/ios/ios_application_bridge.h"
#include "apptraverse/single_file_user_storage.h"
#include "window_catalog_graph.h"
#include "window_catalog_menu.h"
#include "window_catalog_ids.h"
#include "window_catalog_prepare.h"
#include "window_catalog_settings_ios.h"
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
#include "apptraverse/distill.h"
#include "window_catalog_supply_constant_ids.h"
#else
#include "embedded_distilled_window_catalog_supply.h"
#endif

namespace {
NSString* CatalogMenuText(std::string const& text) {
  NSString* result = [[NSString alloc] initWithBytes:text.data()
      length:text.size() encoding:NSUTF8StringEncoding];
  if (result == nil) {
    apptraverse::WriteFatalStderr("cannot create native catalog menu text\n");
    std::abort();
  }
  return result;
}

struct CatalogProfile {
  explicit CatalogProfile(std::filesystem::path path)
      : directory{std::move(path)} {}

  std::filesystem::path directory;
  ae::RamDomainStorage backing;
  ae::RamDomainStorage user;
  ae::RamDomainStorage local;
  std::set<ae::ObjId> constants;
  bool prepared = false;

  int Persist(apptraverse::WindowCatalog& catalog) {
    apptraverse::SaveWindowCatalogPersistentSnapshot(catalog);
    bool const user_saved = apptraverse::SaveUserStorageFile(user, directory);
    bool const local_saved = apptraverse::SaveUserStorageFile(local, directory / "local");
    if (!user_saved) apptraverse::WriteFatalStderr("cannot write WindowCatalog iOS USER user.bin\n");
    if (!local_saved) apptraverse::WriteFatalStderr("cannot write WindowCatalog iOS LOCAL local/user.bin\n");
    return user_saved && local_saved ? 0 : 1;
  }

  int Run(apptraverse::ApplicationModelRuntime& runtime,
          apptraverse::ApplicationPublishedCallback on_published,
          apptraverse::ui::UiDeviceEnvironment const& environment) {
    if (!prepared) {
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
      // The producer owns independent RAM. Normal Debug execution writes only
      // this run's USER; exporting a supply is an explicit separate operation.
      directory /=
          ("debug-run-" + std::to_string(ae::ObjId::GenerateUnique().id()));
      {
        ae::Domain producer{backing};
        auto catalog = apptraverse::BuildWindowCatalogGraph(producer);
        apptraverse::FinalizeDistilledGraph(*catalog);
        apptraverse::SaveDistilledRoot(*catalog);
        auto ids = apptraverse::CollectWindowCatalogSupplyConstantIds(*catalog);
        constants.insert(ids.begin(), ids.end());
      }
#else
      auto const& graph = apptraverse::embedded_distilled::window_catalog::kEmbeddedGraph;
      apptraverse::InstallEmbeddedDistilledBacking(backing, graph);
      constants = apptraverse::EmbeddedSupplyConstantIdSet(graph);
      if (!apptraverse::LoadUserStorageFile(user, directory)) {
        apptraverse::WriteFatalStderr("cannot read or decode WindowCatalog iOS USER user.bin\n");
        return 1;
      }
      if (!apptraverse::LoadUserStorageFile(local, directory / "local")) {
        apptraverse::WriteFatalStderr("cannot read or decode WindowCatalog iOS LOCAL local/user.bin\n");
        return 1;
      }
#endif
      // The separate iOS prefab root is in both supplies, outside the common
      // Catalog graph's constant ID collection.
      constants.insert(apptraverse::kIosCatalogSettingsPrefabsId);
      constants.insert(apptraverse::kIosCatalogSettingsPresentedPrefabId);
      prepared = true;
    }
    apptraverse::ApplicationModelSessionHooks<apptraverse::WindowCatalog> hooks;
    hooks.prepare = [&environment](apptraverse::WindowCatalog& catalog) {
      apptraverse::PrepareWindowCatalogForRun(catalog);
      static_cast<apptraverse::IosCatalogUiState&>(
          *catalog.persisted.device_state).BindSettingsEventPrefab();
      catalog.EnableLocalWindowLifecycle();
      catalog.persisted.device_state->ObserveEnvironment(
          environment, apptraverse::ui::UiEnvironmentReason::kStartup);
      apptraverse::PrepareCatalogMenuForRun(catalog);
    };
    hooks.before_incremental = [](apptraverse::WindowCatalog& catalog) {
      catalog.pending_focus_window = {};
    };
    hooks.persist = [this](apptraverse::WindowCatalog& catalog) {
      return Persist(catalog);
    };
    return apptraverse::RunClientLocalApplicationModelSession(
        user, local, backing, constants,
        ae::ObjId{apptraverse::window_catalog_demo::ToObjId(
            apptraverse::window_catalog_demo::ObjId::Catalog)},
        runtime, std::move(on_published), hooks);
  }
};

}  // namespace

@interface ATWindowCatalogIosApplication () {
  std::shared_ptr<CatalogProfile> _profile;
}
@end

@implementation ATWindowCatalogIosApplication

- (instancetype)initWithUserDirectory:(NSString*)directory {
  if ((self = [super init])) {
    char const* native_path = directory.fileSystemRepresentation;
    if (!native_path || native_path[0] == '\0') {
      apptraverse::WriteFatalStderr("cannot resolve WindowCatalog USER directory\n");
      std::abort();
    }
    _profile = std::make_shared<CatalogProfile>(native_path);
  }
  return self;
}

- (ATIosApplicationBridge*)makeBridge:
    (id<ATIosApplicationBridgeDelegate>)delegate {
  auto profile = _profile;
  apptraverse::ui::ios::IosApplicationBridgeCallbacks callbacks;
  callbacks.run_model = [profile](apptraverse::ApplicationModelRuntime& runtime,
                                 apptraverse::ApplicationPublishedCallback published,
                                 apptraverse::ui::UiDeviceEnvironment const& environment) {
    return profile->Run(runtime, std::move(published), environment);
  };
  callbacks.persist_model = [profile](ae::Domain& domain) {
    auto catalog = domain.Find(ae::ObjId{
        apptraverse::window_catalog_demo::ToObjId(
            apptraverse::window_catalog_demo::ObjId::Catalog)})
                       .as<apptraverse::WindowCatalog>();
    return profile->Persist(*catalog);
  };
  callbacks.settings_state = [](ae::Obj& root) -> ATIosSettingsState* {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    auto& state = static_cast<apptraverse::IosCatalogUiState&>(
        *catalog.persisted.device_state);
    int const language = catalog.persisted.locale->language_index();
    NSMutableArray<ATIosMenuGroupState*>* groups = [NSMutableArray array];
    for (auto const& group : state.menu->groups) {
      NSMutableArray<ATIosMenuItemState*>* items = [NSMutableArray array];
      for (auto const& item : group.items) {
        auto const& text = item.label->Resolve(language);
        [items addObject:[[ATIosMenuItemState alloc]
            initWithTitle:CatalogMenuText(text)
            selected:state.MenuItemSelected(item)]];
      }
      auto const& title = group.label->Resolve(language);
      [groups addObject:[[ATIosMenuGroupState alloc]
          initWithTitle:CatalogMenuText(title) items:items]];
    }
    auto const& chrome = state.menu->shell_strings;
    return [[ATIosSettingsState alloc]
        initWithTitle:CatalogMenuText(chrome[0]->Resolve(language))
            doneTitle:CatalogMenuText(chrome[1]->Resolve(language))
               groups:groups
            presented:state.settings_presented];
  };
  callbacks.on_menu_command = [](ae::Obj& root,
      apptraverse::ModelObjectProxy& proxy, unsigned group, unsigned item) {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    proxy.Invoke(catalog.persisted.device_state.id(),
        &apptraverse::CatalogUiState::ExecuteMenuCommand, group, item);
  };
  callbacks.on_settings_presented = [](ae::Obj& root,
      apptraverse::ModelObjectProxy& proxy, bool presented) {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    proxy.Invoke(catalog.persisted.device_state.id(),
        &apptraverse::IosCatalogUiState::SetSettingsPresentedFromUi, presented);
  };
  callbacks.close_desktop_window =
      [](ae::Obj& root, ae::Obj& closed_window,
         apptraverse::ModelObjectProxy& proxy, std::function<void()> stop) {
        auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
        if (catalog.persisted.main_window.id() == closed_window.obj_id) {
          stop();
          return true;
        }
        proxy.Invoke(catalog.obj_id, &apptraverse::WindowCatalog::UserCloseWindow,
                     closed_window.obj_id);
        return false;
      };
  callbacks.mobile_presentation = [](ae::Obj& root) {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    apptraverse::ui::ios::IosMobilePresentation result;
    for (auto const& window : catalog.BuildWindowNavigationRing())
      result.windows.push_back(window.id());
    result.active_window = catalog.ResolveActiveWindow().id();
    return result;
  };
  callbacks.on_mobile_swipe = [](ae::Obj& root,
      apptraverse::ModelObjectProxy& proxy, int delta) {
    proxy.Invoke(root.obj_id, &apptraverse::WindowCatalog::SubmitWindowNavigationFromUi,
                 delta);
  };
  callbacks.on_mobile_page = [](ae::Obj& root,
      apptraverse::ModelObjectProxy& proxy, ae::ObjId window) {
    proxy.Invoke(root.obj_id, &apptraverse::WindowCatalog::SubmitActiveWindowFromUi,
                 window);
  };
  return apptraverse::ui::ios::MakeIosApplicationBridge(std::move(callbacks), delegate);
}
@end

void ATRegisterWindowCatalogIosApplication(void) {
  apptraverse::EnsureWindowCatalogGraphRegistration();
}
