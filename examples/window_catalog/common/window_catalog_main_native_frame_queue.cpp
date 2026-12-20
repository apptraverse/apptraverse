#include "window_catalog_main_native_frame_queue.h"

#include <cassert>

#include "window_catalog_model.h"

#include "apptraverse/ui/ui_desktop_window.h"

namespace apptraverse {
void WindowCatalogMainNativeFrameQueue::BindPostWork(PostWork post) {
  std::lock_guard<std::mutex> lock{mu_};
  posting_closed_ = false;
  post_ = std::move(post);
}

void WindowCatalogMainNativeFrameQueue::ClosePosting() {
  std::lock_guard<std::mutex> lock{mu_};
  posting_closed_ = true;
}

void WindowCatalogMainNativeFrameQueue::EnsureDrainScheduled() {
  {
    std::lock_guard<std::mutex> lock{mu_};
    assert(post_);
    if (drain_scheduled_) {
      return;
    }
    drain_scheduled_ = true;
  }
  post_([this](ae::Domain& domain) { Drain(domain); });
}

void WindowCatalogMainNativeFrameQueue::Drain(ae::Domain& domain) {
  for (;;) {
    CatalogSlot slot;
    {
      std::lock_guard<std::mutex> lock{mu_};
      if (!slot_active_) {
        drain_scheduled_ = false;
        return;
      }
      slot = slot_;
      slot_active_ = false;
      slot_.restore_frame.reset();
    }

    auto catalog_obj = domain.Find(slot.catalog_id);
    assert(catalog_obj && "main window native frame catalog must exist");
    auto* catalog = catalog_obj.as<WindowCatalog>();
    auto const& live = slot.live_frame;
    catalog->SubmitWindowFrameFromUi(slot.main_window_id.id(), live.x, live.y,
        live.client_width, live.client_height, false);
    // Outer-frame placement and restore geometry are supplied independently by
    // the adapter's typed UiDeviceState observation, in device-local DIPs.

    // Keep this task scheduled while applying outside the lock. Reports that
    // arrive during Apply belong to the next snapshot of this same drain,
    // including when the runtime has already stopped accepting new tasks.
  }
}

void WindowCatalogMainNativeFrameQueue::Post(ModelObjectProxy* proxy,
                                             ae::ObjId catalog_id,
                                             ae::ObjId main_window_id,
                                             std::int32_t x, std::int32_t y,
                                             std::int32_t client_width,
                                             std::int32_t client_height,
                                             bool updates_restore_geometry) {
  assert(proxy != nullptr);
  {
    std::lock_guard<std::mutex> lock{mu_};
    assert(post_);
    assert(!posting_closed_);
    slot_active_ = true;
    slot_.catalog_id = catalog_id;
    slot_.main_window_id = main_window_id;
    slot_.live_frame = NativeFrame{x, y, client_width, client_height};
    if (updates_restore_geometry) {
      slot_.restore_frame = slot_.live_frame;
    }
  }
  EnsureDrainScheduled();
}

void PostWindowCatalogMainNativeFrame(
    WindowCatalogMainNativeFrameQueue& queue, ModelObjectProxy* proxy,
    ae::ObjId catalog_id, ae::ObjId main_window_id, std::int32_t x,
    std::int32_t y, std::int32_t client_width, std::int32_t client_height,
    bool updates_restore_geometry) {
  assert(proxy != nullptr);
  queue.Post(proxy, catalog_id, main_window_id, x, y, client_width,
             client_height, updates_restore_geometry);
}

}  // namespace apptraverse
