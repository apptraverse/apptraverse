#include "minimal_application.h"
#include "minimal_app_window_events.h"

namespace apptraverse::example::minimal {

void MinimalApplication::SubmitViewport(int width, int height, int dpi,
                                         bool requires_single_page) {
  if (width <= 0 || height <= 0 || dpi <= 0) return; // Native view not laid out yet.
  auto& presentation = PresentationState();
  auto const& viewport = presentation.viewport;
  bool const pages = requires_single_page || static_cast<std::int64_t>(width) * 160 < 600ll * dpi;
  if (viewport.hosted && viewport.width == width && viewport.height == height &&
      viewport.density_dpi == dpi && viewport.single_page == pages) return;
  auto event = CloneMinimalEvent(*domain, &MinimalEventPrefabs::viewport);
  event->width = width;
  event->height = height;
  event->dpi = dpi;
  event->requires_single_page = requires_single_page;
  presentation.CommitPresentation(std::move(event));
}

void MinimalPresentationState::Apply(MinimalViewportEvent const& event) {
  viewport.width = event.width;
  viewport.height = event.height;
  viewport.density_dpi = event.dpi;
  viewport.hosted = true;
  viewport.single_page = event.requires_single_page ||
      static_cast<std::int64_t>(event.width) * 160 < 600ll * event.dpi;
  NoteMaterializedChange();
}

void MinimalApplication::SubmitDesktopEnvironment(int dpi) {
  if (dpi <= 0) return;
  auto& presentation = PresentationState();
  auto const& viewport = presentation.viewport;
  if (!viewport.hosted && !viewport.single_page && viewport.density_dpi == dpi) return;
  auto event = CloneMinimalEvent(*domain, &MinimalEventPrefabs::desktop_environment);
  event->dpi = dpi;
  presentation.CommitPresentation(std::move(event));
}

void MinimalPresentationState::Apply(MinimalDesktopEnvironmentEvent const& event) {
  viewport.density_dpi = event.dpi;
  viewport.hosted = false;
  viewport.single_page = false;
  NoteMaterializedChange();
}
}  // namespace apptraverse::example::minimal
