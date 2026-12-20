#ifndef APPTRAVERSE_PLATFORM_WEB_WEB_PRESENTATION_HOST_H_
#define APPTRAVERSE_PLATFORM_WEB_WEB_PRESENTATION_HOST_H_

#include <emscripten/val.h>

namespace apptraverse::ui::web {

// Passed as Presenter::presentation_host for Web UI. Not serialized.
// mount is set on the browser main thread before initial publication.
struct WebPresentationHost {
  emscripten::EM_VAL mount{nullptr};
  // Main-thread notifications stop at save/shutdown lifecycle barriers.
  bool accepts_runtime_observations{true};
  // Keep the newest native edit while a model acknowledgement is in flight.
  bool coalesce_native_text_edits{};
};

}  // namespace apptraverse::ui::web

#endif  // APPTRAVERSE_PLATFORM_WEB_WEB_PRESENTATION_HOST_H_
