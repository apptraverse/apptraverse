#include "minimal_app_desktop_close.h"

#include "minimal_application.h"

#include "apptraverse/model_object_proxy.h"
#include "apptraverse/ui/ui_desktop_window.h"

namespace apptraverse::example::minimal {

void HandleMinimalAppDesktopWindowClose(
    ae::Obj& application_root, ae::Obj& closed_desktop_window,
    ModelObjectProxy& proxy, std::function<void()> request_application_stop) {
  auto& application = static_cast<MinimalApplication&>(application_root);
  if (closed_desktop_window.obj_id == MinimalMainWindowId()) {
    request_application_stop();
    return;
  }

  if (application.auxiliary.window.id() == closed_desktop_window.obj_id) {
    proxy.Invoke(application.obj_id, &MinimalApplication::NotifyAuxiliaryCloseFromUi,
                 closed_desktop_window.obj_id.id());
  }
}

}  // namespace apptraverse::example::minimal
