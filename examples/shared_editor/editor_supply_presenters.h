#pragma once
#include "editor_ui_model.h"
namespace apptraverse::example::shared_editor::gui {
// Offline producer and SwiftUI adapters share native presenter schemas. The
// offline executable links no native backend and creates no native resources.
void ConfigurePortableFactories(std::function<void(ui::UiDeviceState&)> prepare = {});
}
