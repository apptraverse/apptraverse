#include "window_catalog_presenters.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifdef RegisterClass
#undef RegisterClass
#endif

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/windows/win_application_host.h"
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/ui/ui_presented_window.h"
#include "apptraverse/ui/ui_window_presenter.h"

#include "window_catalog_lifecycle.h"
#include "window_catalog_graph.h"
#include "window_catalog_model.h"
#include "window_catalog_menu.h"
#include "window_catalog_main_native_frame_queue.h"
#include "window_catalog_main_native_frame_wiring.h"

namespace {

apptraverse::ui::windows::WinDesktopWindowPresenter* CatalogWindowPresenter(
    apptraverse::CatalogWindow& window) {
  auto& presented =
      static_cast<apptraverse::ui::UiPresentedWindow&>(window);
  if (!presented.presenter.is_loaded()) {
    return nullptr;
  }
  return &static_cast<apptraverse::ui::windows::WinDesktopWindowPresenter&>(
      *presented.presenter);
}

void TryMapCatalogWindowHwnd(apptraverse::CatalogWindow::ptr const& window_ref,
                             std::unordered_map<HWND, ae::ObjId::Type>& out) {
  if (!window_ref.is_loaded()) {
    return;
  }
  apptraverse::ui::windows::WinDesktopWindowPresenter* presenter =
      CatalogWindowPresenter(*window_ref);
  if (presenter == nullptr) {
    return;
  }
  HWND const hwnd = presenter->hwnd();
  if (hwnd == nullptr) {
    return;
  }
  out[hwnd] = window_ref.id().id();
}

std::unordered_map<HWND, ae::ObjId::Type> BuildCatalogWindowHwndMap(
    apptraverse::WindowCatalog& catalog) {
  std::unordered_map<HWND, ae::ObjId::Type> map;
  TryMapCatalogWindowHwnd(catalog.persisted.main_window, map);
  {
    for (auto const& row : catalog.persisted.list->rows) {
      auto* holder = static_cast<apptraverse::WindowHolder*>(&*row);
      TryMapCatalogWindowHwnd(holder->window, map);
    }
  }
  return map;
}

std::vector<std::uint32_t> CaptureCatalogDesktopZOrderTopToBottom(
    apptraverse::WindowCatalog& catalog) {
  std::unordered_map<HWND, ae::ObjId::Type> const hwnd_map =
      BuildCatalogWindowHwndMap(catalog);
  if (hwnd_map.empty()) {
    return {};
  }
  struct Ctx {
    std::unordered_map<HWND, ae::ObjId::Type> const* map;
    std::vector<std::uint32_t>* out;
  };
  Ctx ctx{&hwnd_map, {} };
  std::vector<std::uint32_t> ordered;
  ctx.out = &ordered;
  BOOL const enumerated = EnumWindows(
      [](HWND hwnd, LPARAM lparam) -> BOOL {
        auto* c = reinterpret_cast<Ctx*>(lparam);
        auto const it = c->map->find(hwnd);
        if (it == c->map->end()) {
          return TRUE;
        }
        c->out->push_back(it->second);
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&ctx));
  if (enumerated == 0) {
    apptraverse::FatalWin32("EnumWindows catalog z-order capture", GetLastError());
  }
  return ordered;
}

void ApplyDesktopWindowsZOrderTopToBottom(std::vector<HWND> const& top_to_bottom) {
  for (auto it = top_to_bottom.rbegin(); it != top_to_bottom.rend(); ++it) {
    if (SetWindowPos(*it, HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) == 0) {
      apptraverse::WriteFatalStderr(
          "fatal: SetWindowPos desktop z-order restore failed\n");
      std::abort();
    }
  }
}

std::vector<HWND> HwndsForCatalogDesktopZOrder(
    apptraverse::WindowCatalog& catalog) {
  std::unordered_map<ae::ObjId::Type, HWND> id_to_hwnd;
  for (auto const& [hwnd, id] : BuildCatalogWindowHwndMap(catalog)) {
    id_to_hwnd[id] = hwnd;
  }
  std::vector<HWND> ordered;
  std::unordered_set<HWND> placed;
  for (auto const& window_ref : catalog.WindowOrder()) {
    auto const it = id_to_hwnd.find(window_ref.id().id());
    if (it == id_to_hwnd.end()) {
      continue;
    }
    HWND const hwnd = it->second;
    if (placed.insert(hwnd).second) {
      ordered.push_back(hwnd);
    }
  }
  for (auto const& [hwnd, id] : BuildCatalogWindowHwndMap(catalog)) {
    (void)id;
    if (placed.insert(hwnd).second) {
      ordered.push_back(hwnd);
    }
  }
  return ordered;
}

void RestoreCatalogDesktopZOrder(apptraverse::WindowCatalog& catalog) {
  if (catalog.WindowOrder().empty()) {
    return;
  }
  ApplyDesktopWindowsZOrderTopToBottom(HwndsForCatalogDesktopZOrder(catalog));
}

apptraverse::ui::windows::WinDesktopWindowPresenter& FindChildWindowPresenter(
    apptraverse::WindowCatalog& catalog, ae::ObjId window_id) {
  if (window_id == catalog.persisted.main_window.id()) {
    return *CatalogWindowPresenter(*catalog.persisted.main_window);
  }
  for (auto const& row : catalog.persisted.list->rows) {
    auto* holder = static_cast<apptraverse::WindowHolder*>(&*row);
    if (!holder->window.is_loaded()) {
      continue;
    }
    if (holder->window.id() != window_id) {
      continue;
    }
    auto& presented = static_cast<apptraverse::ui::UiPresentedWindow&>(
        *holder->window.operator->());
    return static_cast<apptraverse::ui::windows::WinDesktopWindowPresenter&>(
        *presented.presenter);
  }
  apptraverse::WriteFatalStderr(
      "fatal: pending focus window not found in UI catalog\n");
  std::abort();
}

}  // namespace

int main(int argc, char** argv) {
  apptraverse::EnableNoninteractiveCrt();
  apptraverse::WindowCatalogModelSession session;
  for (int i = 1; i < argc; ++i) {
    std::string_view const arg{argv[i]};
    if (arg != "--state-dir" && arg != "--local-seed-dir") {
      apptraverse::WriteFatalStderr("fatal: unknown WindowCatalog argument: ");
      apptraverse::WriteFatalStderr(argv[i]);
      apptraverse::WriteFatalStderr("\n");
      return 2;
    }
    if (i + 1 == argc || std::string_view{argv[i + 1]}.empty() ||
        std::string_view{argv[i + 1]}.starts_with("--")) {
      apptraverse::WriteFatalStderr("fatal: missing directory after ");
      apptraverse::WriteFatalStderr(argv[i]);
      apptraverse::WriteFatalStderr("\n");
      return 2;
    }
    if (arg == "--state-dir") {
      session.state_dir = argv[++i];
    } else {
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
      apptraverse::WriteFatalStderr("fatal: --local-seed-dir requires the load-only build\n");
      return 2;
#else
      session.local_seed_dir = argv[++i];
#endif
    }
  }

  FreeConsole();
  apptraverse::EnsureWindowCatalogGraphRegistration();
  if (session.state_dir.empty()) {
    auto profile = apptraverse::ResolveDesktopProfile("WindowCatalog");
    if (!profile) {
      apptraverse::WriteFatalStderr("fatal: cannot resolve WindowCatalog profile\n");
      return 1;
    }
    session.state_dir = std::move(profile->user);
    session.local_state_dir = std::move(profile->local);
  }
  apptraverse::ui::windows::EnsureWinProcessDpiAwareness();
  {
    // Sample on the UI thread, then compare/resolve on the model thread before
    // the first publication and before any application window is created.
    apptraverse::ui::windows::WinUiEnvironment reader{nullptr};
    session.prepare_local_state = [snapshot = reader.snapshot()](apptraverse::WindowCatalog& catalog) {
      catalog.persisted.device_state->ObserveEnvironment(
          snapshot, apptraverse::ui::UiEnvironmentReason::kStartup);
      catalog.EnableLocalWindowLifecycle();
      apptraverse::PrepareCatalogMenuForRun(catalog);
    };
  }

  ae::ObjId pending_focus{};
  int model_exit_status = 1;

  apptraverse::windows::WinApplicationHostCallbacks callbacks;
  callbacks.run_model =
      [&session, &model_exit_status](
          apptraverse::ApplicationPublishedCallback on_published) {
        model_exit_status = session.Run(std::move(on_published));
      };
  callbacks.request_stop = [&] { session.runtime.RequestStop(); };
  callbacks.on_desktop_window_close =
      [&session](ae::Obj& application_root, ae::Obj& closed_window,
                 apptraverse::ModelObjectProxy& proxy) {
        auto& catalog = static_cast<apptraverse::WindowCatalog&>(application_root);
        if (catalog.persisted.main_window.id() == closed_window.obj_id) {
          std::vector<std::uint32_t> const z_order =
              CaptureCatalogDesktopZOrderTopToBottom(catalog);
          proxy.Invoke(catalog.obj_id,
                       &apptraverse::WindowCatalog::SetWindowOrderFromObjIds,
                       z_order);
          session.runtime.RequestStop();
          return;
        }
        proxy.Invoke(catalog.obj_id, &apptraverse::WindowCatalog::UserCloseWindow,
                     closed_window.obj_id);
      };
  callbacks.take_incremental_sidecar = [&session, &pending_focus] {
    pending_focus = session.pending_focus_for_ui;
    session.pending_focus_for_ui = {};
  };
  callbacks.after_incremental = [&pending_focus](ae::Obj& application_root) {
    if (!pending_focus.is_valid()) {
      return;
    }
    auto& catalog =
        static_cast<apptraverse::WindowCatalog&>(application_root);
    apptraverse::ui::windows::WinDesktopWindowPresenter& presenter =
        FindChildWindowPresenter(catalog, pending_focus);
    RestoreCatalogDesktopZOrder(catalog);
    HWND const hwnd = presenter.hwnd();
    if (IsIconic(hwnd)) {
      ShowWindow(hwnd, SW_RESTORE);
    }
    SetForegroundWindow(hwnd);
    pending_focus = {};
  };
  callbacks.after_initial = [](ae::Obj& application_root) {
    auto& catalog =
        static_cast<apptraverse::WindowCatalog&>(application_root);
    RestoreCatalogDesktopZOrder(catalog);
    auto& active = FindChildWindowPresenter(catalog, catalog.WindowOrder().front().id());
    SetForegroundWindow(active.hwnd());
  };
  callbacks.prepare_ui_presenters = [&session](ae::Obj& ui_root) {
    apptraverse::PrepareWindowCatalogPresentation(ui_root);
    WireWindowCatalogMainNativeFrameQueue(ui_root,
                                          session.main_native_frame_queue);
  };
  callbacks.resolve_loading_text = [](ae::Obj& ui_root) {
    auto const& catalog = static_cast<apptraverse::WindowCatalog const&>(ui_root);
    auto const& state = static_cast<apptraverse::CatalogUiState const&>(
        *catalog.persisted.device_state);
    auto text = apptraverse::ui::windows::Utf8ToWide(
        state.DisplayMenu().LoadingText().Resolve(
            catalog.persisted.locale->language_index()));
    return apptraverse::windows::WinApplicationLoadingText{text, text};
  };
  apptraverse::windows::WinApplicationLoadingOptions loading{
      // Locale is known only after the model loads LOCAL. Keep this initial
      // shell neutral, then synchronously paint model-resolved startup text.
      L"AppTraverseWindowCatalogLoading", L"AppTraverse", L"",
      200, 200, 320, 120};

  apptraverse::windows::WinApplicationHost host(session.runtime, loading,
                                              std::move(callbacks));
  host.Run();
  session.main_native_frame_queue.ClosePosting();
  return model_exit_status;
}
