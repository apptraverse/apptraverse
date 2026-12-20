#ifndef APPTRAVERSE_EXAMPLE_MINIMAL_LINUX_MINIMAL_APP_LIFECYCLE_H_
#define APPTRAVERSE_EXAMPLE_MINIMAL_LINUX_MINIMAL_APP_LIFECYCLE_H_

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/ui/ui_device_state.h"

namespace apptraverse::example::minimal {

int RunMinimalApplicationModel(
    DesktopProfileDirectories const& profile,
    ApplicationModelRuntime& runtime,
    ApplicationPublishedCallback on_published,
    ui::UiDeviceEnvironment environment);

}  // namespace apptraverse::example::minimal

#endif  // APPTRAVERSE_EXAMPLE_MINIMAL_LINUX_MINIMAL_APP_LIFECYCLE_H_
