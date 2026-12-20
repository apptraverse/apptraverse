#pragma once

#include <cstdint>

#if defined(__ANDROID__)
#include <android/log.h>
#include <atomic>
#include <cinttypes>
#endif

namespace apptraverse::example::shared_editor {

#if defined(__ANDROID__)
inline std::atomic_bool editor_input_audit{};
#endif

inline void TraceEditorInput([[maybe_unused]] char const* stage,
                             [[maybe_unused]] std::uint64_t revision = 0,
                             [[maybe_unused]] std::uint64_t sequence = 0,
                             [[maybe_unused]] bool ok = true) {
#if defined(__ANDROID__)
  if (editor_input_audit.load(std::memory_order_relaxed)) {
    __android_log_print(ANDROID_LOG_INFO, "SharedEditorAudit",
                        "%s revision=%" PRIu64 " sequence=%" PRIu64 " ok=%d",
                        stage, revision, sequence, static_cast<int>(ok));
  }
#endif
}

}  // namespace apptraverse::example::shared_editor
