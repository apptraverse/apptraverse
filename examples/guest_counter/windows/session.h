#pragma once
#include "apptraverse/application_model_runtime.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/ui/ui_device_state.h"

namespace guest_counter {
int RunWindow(apptraverse::DesktopProfileDirectories const& profile);
int RunSession(apptraverse::DesktopProfileDirectories const& profile,
               apptraverse::ApplicationModelRuntime& runtime,
               apptraverse::ApplicationPublishedCallback published,
               apptraverse::ui::UiDeviceEnvironment environment);
}
