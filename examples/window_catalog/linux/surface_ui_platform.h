#ifndef APPTRAVERSE_EXAMPLES_SURFACE_UI_LINUX_PLATFORM_H_
#define APPTRAVERSE_EXAMPLES_SURFACE_UI_LINUX_PLATFORM_H_
#include "surface_ui_model.h"
namespace apptraverse::example::surface_ui {
void EnsureSurfaceUiNativeRegistration();
SurfaceFactories SurfaceUiNativeFactories();
}
#endif
