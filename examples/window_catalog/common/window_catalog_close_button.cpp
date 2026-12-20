#include "window_catalog_close_button.h"
#include "window_catalog_event_prefabs.h"
#include "window_catalog_chrome_layout.h"

#include "apptraverse/object_macros.h"
#include "apptraverse/model_object_proxy.h"

namespace apptraverse {

namespace {
CatalogWindow* LiveWindowForNativeInput(WindowCatalog& catalog, ae::ObjId id) {
  if (id == catalog.persisted.main_window.id()) {
    return catalog.persisted.main_window.is_loaded()
        ? catalog.persisted.main_window.operator->() : nullptr;
  }
  auto* holder = catalog.FindHolderForWindow(id);
  return holder != nullptr && catalog.IsHolderWindowOpen(*holder) &&
      holder->window.is_loaded() ? holder->window.operator->() : nullptr;
}
}  // namespace

void WindowCatalog::NotifyChildCloseButtonFromUi(std::uint32_t window_obj_id) {
  ae::ObjId const id{window_obj_id};
  if (id == persisted.main_window.id()) { return; }
  auto* window = LiveWindowForNativeInput(*this, id);
  if (window == nullptr) { return; }
  ae::Ptr<example::surfaces::CatalogCloseButton> button = window->close_button.Load();
  button->NotifyClicked();
}

void WindowCatalog::SubmitWindowFrameFromUi(std::uint32_t window_obj_id,
    std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height,
    bool updates_restore_geometry) {
  if (LiveWindowForNativeInput(*this, ae::ObjId{window_obj_id}) == nullptr) return;
  // Native adapters report monitor, DPI and outer-frame DIPs through the
  // ordinary UiDeviceState observation path. These client-pixel reports own
  // only the viewport; they must not overwrite that precise LOCAL placement.
  if (ae::ObjId{window_obj_id} == persisted.main_window.id())
    SubmitMainClientViewportFromUi(width, height);
  else SubmitHolderChildWindowClientSizeFromUi(window_obj_id, width, height);
}
void WindowCatalog::SubmitHolderChildWindowFrameFromUi(
    std::uint32_t window_obj_id, std::int32_t x, std::int32_t y,
    std::int32_t width, std::int32_t height, bool updates_restore_geometry) {
  SubmitWindowFrameFromUi(window_obj_id, x, y, width, height, updates_restore_geometry);
}
void WindowCatalog::SubmitWindowScreenFromUi(
    std::uint32_t window_obj_id, std::int32_t x, std::int32_t y,
    std::int32_t width, std::int32_t height) {
  // Monitor/work-area topology is owned by UiDeviceState::ObserveEnvironment.
  // The old screen callback no longer duplicates it on the portable window.
}
void WindowCatalog::SubmitHolderChildWindowClientSizeFromUi(
    std::uint32_t window_obj_id, std::int32_t width, std::int32_t height,
    std::int32_t density_dpi) {
  auto const id = ae::ObjId{window_obj_id};
  if (width <= 0 || height <= 0 || id == persisted.main_window.id() ||
      LiveWindowForNativeInput(*this, id) == nullptr) return;
  auto& state = PresentationState();
  auto const dpi = density_dpi > 0 ? density_dpi : 160;
  for (auto const& value : state.child_viewports)
    if (value.window_id == id && value.viewport.width == width &&
        value.viewport.height == height && value.viewport.density_dpi == dpi) return;
  auto event = CloneCatalogEvent(*this, &CatalogEventPrefabs::child_viewport);
  event->window_id = id;
  event->width = width;
  event->height = height;
  event->density_dpi = dpi;
  state.CommitPresentation(std::move(event));
}

}  // namespace apptraverse

namespace apptraverse::example::surfaces {
namespace {

WindowCatalog& LoadedCatalog(WindowCatalog::ptr& catalog) {
  if (!catalog.is_loaded()) {
    catalog.Load();
  }
  return *catalog;
}

}  // namespace

void CatalogCloseButton::QueueClickFromUi(ModelObjectProxy& proxy) const {
  // The button can disappear before an already queued click reaches the model.
  // The catalog owns this action's lifetime and checks current window membership.
  proxy.Invoke(catalog.id(), &WindowCatalog::NotifyChildCloseButtonFromUi,
               window.id().id());
}

void CatalogCloseButton::HandlePushButtonClicked() {
  WindowCatalog& cat = LoadedCatalog(catalog);
  cat.UserCloseWindow(window.id());
}

APPTRAVERSE_REGISTER(CatalogCloseButton);

void EnsureCatalogCloseButtonRegistration() {
  (void)&g_apptraverse_registrar_CatalogCloseButton;
}

}  // namespace apptraverse::example::surfaces
