#pragma once
#include <functional>
#include <cstdlib>
#include <thread>
#include "aether/tele_statistics.h"
#include "aether/telemetry_namespaces.h"
#include "aether/aether_tele.h"

namespace apptraverse {
// Explicit opt-in. Never feed an old SDK an unknown product or invent build
// metadata. A generated native manifest must be configured before SDK startup.
inline bool ConfigureEditorProductTelemetry(ae::TelemetryProductInfo const& source) {
#if defined(AE_SHARED_EDITOR_TELEMETRY_REQUEST_API) && AE_TELE_ENABLED && AE_TELE_LOG_TO_STATISTICS
  if (source.product != "shared-editor" || !ae::ValidTelemetrySourceInfo(source)) return false;
  ae::ConfigureProductTelemetry(source.product, source.commit, source.build_id, source.manifest_json);
  return true;
#else
  (void)source; return false;
#endif
}
// Owner-affine capture gate. An SDK OnRequestTelemetry command arms exactly one
// capture; native TeleStatistics preserves its immutable accepted batches/epochs.
// Persist is the real owning native Obj save, never an optimistic transport ACK.
class AetherProductTelemetryCapture {
 public:
  using Persist = std::function<bool()>;
  AetherProductTelemetryCapture(void const* context, ae::TeleStatistics::ptr statistics, Persist persist)
      : context_{context}, statistics_{std::move(statistics)}, persist_{std::move(persist)},
        thread_{std::this_thread::get_id()}, source_{ae::GetTelemetryProductInfo()} {
#if defined(AE_SHARED_EDITOR_TELEMETRY_REQUEST_API) && AE_TELE_ENABLED && AE_TELE_LOG_TO_STATISTICS
    if (!statistics_.is_valid() || !persist_ || ae::GetTelemetryProductInfo().product != "shared-editor" ||
        !ae::ValidTelemetrySourceInfo(source_) ||
        statistics_->backend() != ae::AetherTeleSink::Instance().GetBackend()) return;
    active_ = ae::RegisterProductTelemetryRequest(context_, [this] {
      RequireOwner(); requested_ = true;
    });
#endif
  }
  ~AetherProductTelemetryCapture() {
    RequireOwner();
#ifdef AE_SHARED_EDITOR_TELEMETRY_REQUEST_API
    if (active_) ae::UnregisterProductTelemetryRequest(context_);
#endif
  }
  AetherProductTelemetryCapture(AetherProductTelemetryCapture const&) = delete;
  AetherProductTelemetryCapture& operator=(AetherProductTelemetryCapture const&) = delete;
  bool active() const { return active_ && !source_changed_; }
  bool requested() const { return requested_; }
  bool Tick() {
    RequireOwner();
#if AE_TELE_ENABLED && AE_TELE_LOG_TO_STATISTICS
    if (!active()) return false;
    auto current = ae::GetTelemetryProductInfo();
    if (current.product != source_.product || current.commit != source_.commit ||
        current.build_id != source_.build_id || current.manifest_json != source_.manifest_json) {
      source_changed_ = true; return false; // Rebind only through a new native cold epoch.
    }
    if (!requested_) return true;
    if (!prepared_) {
      if (!statistics_->PrepareDelivery()) return false;
      prepared_ = true;
    }
    if (!persist_()) return false;
    prepared_ = false; requested_ = false; return true;
#else
    return false;
#endif
  }
 private:
  void RequireOwner() const { if (thread_ != std::this_thread::get_id()) std::abort(); }
  void const* context_;
  ae::TeleStatistics::ptr statistics_;
  Persist persist_;
  std::thread::id thread_;
  ae::TelemetryProductInfo source_;
  bool active_{false}, requested_{false}, prepared_{false}, source_changed_{false};
};
}
