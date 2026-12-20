#include "minimal_application.h"

#include "minimal_app_controls.h"
#include "minimal_app_window_events.h"

#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_macros.h"

#include <cstdlib>

namespace apptraverse::example::minimal {

ae::ObjId MinimalApplicationRootId() { return ae::ObjId{0x07A10001u}; }

ae::ObjId MinimalMainWindowId() { return ae::ObjId{0x07A10002u}; }

ae::ObjId MinimalPresenterId() { return ae::ObjId{0x07A10003u}; }

ae::ObjId MinimalPresentationStateId() { return ae::ObjId{0x07A10015u}; }

void RequireMinimalAppS0Shape(std::uint32_t shape) {
  if (shape != MinimalApplication::kS0Shape) {
    WriteFatalStderr("fatal: unsupported MinimalApp profile shape; preserve the profile and use a fresh S0 profile\n");
    std::abort();
  }
}

MinimalPresentationState& MinimalApplication::PresentationState() {
  if (presentation_state.id() != MinimalPresentationStateId() || !presentation_state.Load()) {
    WriteFatalStderr("fatal: MinimalApp S0 requires its LOCAL presentation root\n");
    std::abort();
  }
  return *presentation_state;
}

MinimalPresentationState const& MinimalApplication::PresentationState() const {
  return const_cast<MinimalApplication*>(this)->PresentationState();
}

APPTRAVERSE_REGISTER(MinimalApplication);
APPTRAVERSE_REGISTER(MinimalPresentationState);

void EnsureMinimalApplicationRegistration() {
  EnsureMinimalAppControlsRegistration();
  EnsureMinimalAppWindowEventsRegistration();
  (void)&g_apptraverse_registrar_MinimalApplication;
  (void)&g_apptraverse_registrar_MinimalPresentationState;
}

}  // namespace apptraverse::example::minimal
