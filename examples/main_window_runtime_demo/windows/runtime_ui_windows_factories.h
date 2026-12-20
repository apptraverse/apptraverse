#pragma once

#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/platform/windows/win_ui_push_button_presenter.h"
#include "runtime_ui_model.h"

namespace apptraverse::example::runtime_ui {

#if defined(APPTRAVERSE_RUNTIME_UI_DYNAMIC)
inline constexpr bool kDynamicRuntimeUi = true;
#else
inline constexpr bool kDynamicRuntimeUi = false;
#endif

inline RuntimePresenterFactories WindowsRuntimeUiFactories() {
  return {
      [](ae::Domain& domain) {
        return ui::windows::WinDesktopWindowPresenter::ptr::Create(ae::CreateWith{domain});
      },
      [](ae::Domain& domain) {
        return ui::windows::WinPushButtonPresenter::ptr::Create(ae::CreateWith{domain});
      },
  };
}

inline void EnsureWindowsRuntimeUiRegistration() {
  EnsureCoreObjectRegistration();
  ui::windows::EnsureWinControlPresenterRegistration();
  EnsureRuntimeUiRegistration();
}

}  // namespace apptraverse::example::runtime_ui
