#import "window_catalog_composition.h"

#include <filesystem>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "apptraverse/desktop_profile.h"
#include "apptraverse/platform/macos/macos_application_bridge.h"
#include "apptraverse/platform/macos/macos_ui_presenters.h"
#include "apptraverse/platform/apple/apple_window_layout.h"
#include "apptraverse/noninteractive_crt.h"
#include "window_catalog_graph.h"
#include "window_catalog_menu.h"
#include "window_catalog_lifecycle.h"
#include "window_catalog_main_native_frame_wiring.h"
#include "window_catalog_model.h"
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
#include "window_catalog_distillation.h"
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
std::filesystem::path NativeDirectory(NSString* directory) {
  char const* native_path = directory.fileSystemRepresentation;
  if (!native_path || native_path[0] == '\0') {
    apptraverse::WriteFatalStderr("cannot resolve WindowCatalog directory\n");
    std::abort();
  }
  return native_path;
}
struct CatalogApplication {
  apptraverse::WindowCatalogModelSession session;
  ae::ObjId pending_focus{};
};
}  // namespace

void ATRegisterWindowCatalogApplication(void) {
  apptraverse::EnsureWindowCatalogGraphRegistration();
}

BOOL ATDistillWindowCatalogApplication(NSString* directory) {
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
  apptraverse::DistillWindowCatalog(
      std::filesystem::absolute(NativeDirectory(directory)));
  return YES;
#else
  return NO;
#endif
}

ATMacApplicationBridge* ATCreateWindowCatalogApplicationBridge(
    NSString* userDirectory, id<ATMacApplicationBridgeDelegate> delegate) {
  auto application = std::make_shared<CatalogApplication>();
  if (userDirectory) {
    application->session.state_dir = NativeDirectory(userDirectory);
  } else {
    auto profile = apptraverse::ResolveDesktopProfile("WindowCatalog");
    if (!profile) {
      apptraverse::WriteFatalStderr("fatal: cannot resolve WindowCatalog profile\n");
      std::exit(1);
    }
    application->session.state_dir = std::move(profile->user);
    application->session.local_state_dir = std::move(profile->local);
  }
  application->session.prepare_local_state =
      [environment = apptraverse::ui::macos::ReadMacDeviceEnvironment()](apptraverse::WindowCatalog& catalog) {
        catalog.EnableLocalWindowLifecycle();
        catalog.persisted.device_state->ObserveEnvironment(
            environment, apptraverse::ui::UiEnvironmentReason::kStartup);
        apptraverse::PrepareCatalogMenuForRun(catalog);
      };
  apptraverse::ui::macos::MacApplicationBridgeCallbacks callbacks;
  callbacks.runtime = &application->session.runtime;
  callbacks.main_window_id = [](ae::Obj& root) {
    return static_cast<apptraverse::WindowCatalog&>(root).persisted.main_window.id();
  };
  callbacks.run_model =
      [application](apptraverse::ApplicationModelRuntime&,
                    apptraverse::ApplicationPublishedCallback on_published) {
        return application->session.Run(std::move(on_published));
      };
  callbacks.prepare_ui_presenters = [application](ae::Obj& ui_root) {
    apptraverse::PrepareWindowCatalogPresentation(ui_root);
    apptraverse::WireWindowCatalogMainNativeFrameQueue(
        ui_root, application->session.main_native_frame_queue);
  };
  callbacks.on_application_quit =
      [](ae::Obj& root, apptraverse::ModelObjectProxy& proxy,
         std::function<void()> request_stop) {
        auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
        proxy.Invoke(catalog.obj_id,
                     &apptraverse::WindowCatalog::SetWindowOrderFromObjIds,
                     apptraverse::ui::macos::CaptureMacDesktopZOrder(root));
        request_stop();
      };
  callbacks.menu_state = [](ae::Obj& root) -> NSArray<ATMacMenuGroupState*>* {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    auto& state = static_cast<apptraverse::CatalogUiState&>(
        *catalog.persisted.device_state);
    int const language = catalog.persisted.locale->language_index();
    NSMutableArray<ATMacMenuGroupState*>* groups = [NSMutableArray array];
    for (auto const& group : state.menu->groups) {
      NSMutableArray<ATMacMenuItemState*>* items = [NSMutableArray array];
      for (auto const& item : group.items) {
        auto const& text = item.label->Resolve(language);
        [items addObject:[[ATMacMenuItemState alloc]
            initWithTitle:CatalogMenuText(text)
            selected:state.MenuItemSelected(item)]];
      }
      auto const& title = group.label->Resolve(language);
      [groups addObject:[[ATMacMenuGroupState alloc]
          initWithTitle:CatalogMenuText(title) items:items]];
    }
    return [groups copy];
  };
  callbacks.on_menu_command = [](ae::Obj& root,
      apptraverse::ModelObjectProxy& proxy, unsigned group, unsigned item) {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    proxy.Invoke(catalog.persisted.device_state.id(),
        &apptraverse::CatalogUiState::ExecuteMenuCommand, group, item);
  };
  callbacks.context_menu_state = [](ae::Obj& root) -> NSArray<ATMacMenuItemState*>* {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    auto& state = static_cast<apptraverse::CatalogUiState&>(
        *catalog.persisted.device_state);
    int const language = catalog.persisted.locale->language_index();
    NSMutableArray<ATMacMenuItemState*>* items = [NSMutableArray array];
    for (auto const& item : state.menu->layout_items) {
      [items addObject:[[ATMacMenuItemState alloc]
          initWithTitle:CatalogMenuText(item.label->Resolve(language))
          selected:state.MenuItemSelected(item)
          startsSection:item.action == apptraverse::CatalogMenuAction::kResetLayout]];
    }
    return [items copy];
  };
  callbacks.on_context_menu_command = [](ae::Obj& root,
      apptraverse::ModelObjectProxy& proxy, unsigned item) {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    proxy.Invoke(catalog.persisted.device_state.id(),
        &apptraverse::CatalogUiState::ExecuteLayoutCommand, item);
  };
  callbacks.window_display_state = [](apptraverse::ui::UiDeviceState const& device,
                                     ae::ObjId window, int language) {
    auto const& state = static_cast<apptraverse::CatalogUiState const&>(device);
    auto const& display = state.DisplayMenu();
    bool const fullscreen = state.IsWindowFullscreen(window);
    auto const& action = display.fullscreen_items[fullscreen ? 1 : 0];
    return [[ATMacWindowDisplayState alloc]
        initWithFullscreen:fullscreen
               actionTitle:CatalogMenuText(action.label->Resolve(language))
             toolbarLayout:[[ATAppleWindowLayout alloc] initWithRoot:display.fullscreen_toolbar]
            actionControlID:display.fullscreen_toolbar.children.front().control_id];
  };
  callbacks.on_window_fullscreen = [](apptraverse::ModelObjectProxy& proxy,
      ae::ObjId state, ae::ObjId window, bool fullscreen) {
    proxy.Invoke(state, &apptraverse::CatalogUiState::RequestWindowFullscreenFromUi,
                 window, fullscreen);
  };
  callbacks.close_desktop_window =
      [](ae::Obj& root, ae::Obj& closed_window,
                    apptraverse::ModelObjectProxy& proxy,
                    std::function<void()> request_stop) {
        auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
        bool const closes_application =
            catalog.persisted.main_window.id() == closed_window.obj_id;
        if (closes_application) {
          proxy.Invoke(catalog.obj_id,
                       &apptraverse::WindowCatalog::SetWindowOrderFromObjIds,
                       apptraverse::ui::macos::CaptureMacDesktopZOrder(root));
          request_stop();
        } else {
          proxy.Invoke(catalog.obj_id,
                       &apptraverse::WindowCatalog::UserCloseWindow,
                       closed_window.obj_id);
        }
        return closes_application;
      };
  callbacks.take_incremental_sidecar = [application] {
    application->pending_focus = application->session.pending_focus_for_ui;
    application->session.pending_focus_for_ui = {};
  };
  callbacks.after_incremental = [application](ae::Obj& root) {
    if (application->pending_focus.is_valid()) {
      apptraverse::ui::macos::FocusMacDesktopWindow(root,
                                                  application->pending_focus);
      application->pending_focus = {};
    }
  };
  callbacks.after_initial = [](ae::Obj& root) {
    auto& catalog = static_cast<apptraverse::WindowCatalog&>(root);
    std::vector<std::uint32_t> ids;
    for (auto const& window : catalog.WindowOrder()) {
      ids.push_back(window.id().id());
    }
    apptraverse::ui::macos::RestoreMacDesktopZOrder(root, ids);
    apptraverse::ui::macos::FocusMacDesktopWindow(
        root, catalog.ResolveActiveWindow().id());
  };
  return apptraverse::ui::macos::MakeMacApplicationBridge(
      std::move(callbacks), delegate);
}
