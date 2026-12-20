#pragma once

#include "apptraverse/platform/linux/linux_ui_list_presenter.h"
#include "apptraverse/platform/linux/linux_ui_push_button_presenter.h"
#include "apptraverse/platform/linux/linux_ui_text_control_presenter.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "chat_ui_model.h"

namespace apptraverse::chat::gui {

inline UiFactories ChatLinuxUiFactories() {
  using namespace ui::linux;
  UiFactories factories;
  factories.create_window = [](ae::Domain& domain) {
    return LinuxDesktopWindowPresenter::ptr::Create(ae::CreateWith{domain});
  };
  factories.create_button = [](ae::Domain& domain) {
    return LinuxPushButtonPresenter::ptr::Create(ae::CreateWith{domain});
  };
  factories.create_text = [](ae::Domain& domain) {
    return LinuxTextControlPresenter::ptr::Create(ae::CreateWith{domain});
  };
  factories.create_list = [](ae::Domain& domain) {
    return LinuxListContainerPresenter::ptr::Create(ae::CreateWith{domain});
  };
  factories.prepare_device = [](ui::UiDeviceState&) {};
  return factories;
}

}  // namespace apptraverse::chat::gui
