#pragma once
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <string>
#include <thread>
#include "apptraverse/aether_connection.h"
#include "editor_telemetry_aether.h"

namespace apptraverse::example::shared_editor {
// Own the collector independently of reconnecting functional SDK contexts.
// This SDK never selects/registers a client. Destroy it after every borrower.
class EditorProcessTelemetryOwner {
 public:
  EditorProcessTelemetryOwner(std::filesystem::path profile, std::string parent) {
    if (!RegisterEditorTelemetryForAether()) std::abort();
    std::promise<bool> initialized; auto ready = initialized.get_future();
    worker_ = std::thread{[this, profile = std::move(profile), parent = std::move(parent),
        initialized = std::move(initialized)]() mutable {
      auto connection = OpenAetherConnection(profile, "shared-editor-process-telemetry", {}, true, false,
          std::make_shared<std::atomic<bool>>(false), std::move(parent));
      auto transport = MakeAetherTransport(connection);
      bool usable = transport->Phase() != TransportPhase::Failed;
      initialized.set_value(usable);
      if (!usable) return;
      while (!stopping_.load()) {
        transport->Service(ReadConnectionTime());
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
      }
    }};
    if (!ready.get()) std::abort();
  }
  ~EditorProcessTelemetryOwner() { stopping_ = true; if (worker_.joinable()) worker_.join(); }
 private:
  std::atomic<bool> stopping_{};
  std::thread worker_;
};
}
