#pragma once
#include <string>
#include "aether-tele/raw/sink.h"
#include "aether-tele/tele.h"
#ifdef AE_PRODUCT_TELEMETRY_CATALOG
#include "telemetry_catalog.h"
#endif
namespace apptraverse::example::shared_editor {
struct EditorTeleIdentity {
  static constexpr std::string_view kName="product.shared-editor";
#ifdef AE_PRODUCT_TELEMETRY_CATALOG
  static std::uint32_t ResolveIndex(std::string_view file,std::uint32_t line,ae::tele::Tag const&){
    return ae::telemetry_catalog::ResolveIndex(kName,file,line);
  }
#endif
};
struct EditorTeleConfig:ae::tele::AllEnabledConfig{};
using EditorTeleSink=ae::tele::RawTeleSink<EditorTeleIdentity,EditorTeleConfig,4096,1024>;
struct EditorTelemetryBuild {
  std::string platform,release,product,commit,build_id;
  bool operator==(EditorTelemetryBuild const&)const=default;
};
}
#ifdef APPTRAVERSE_TELEMETRY_DISABLED
#define EDITOR_TELE_INFO(...) ((void)0)
#else
#define EDITOR_TELE_INFO(TAG,...) AE_TELE_INFO_TO(::apptraverse::example::shared_editor::EditorTeleSink,TAG,__VA_ARGS__)
#endif
AE_TELE_MODULE(kSharedEditorTelemetry,42,0,65535);
AE_TAG(EditorWorkerStarted,kSharedEditorTelemetry)
AE_TAG(EditorWorkerStopped,kSharedEditorTelemetry)
AE_TAG(EditorReplaceCommitted,kSharedEditorTelemetry)
AE_TAG(EditorToggleCommitted,kSharedEditorTelemetry)
AE_TAG(EditorPeerAdmitted,kSharedEditorTelemetry)
AE_TAG(EditorReplicaCheckpoint,kSharedEditorTelemetry)
AE_TAG(EditorReconnectScheduled,kSharedEditorTelemetry)
AE_TAG(EditorPushAccepted,kSharedEditorTelemetry)
AE_TAG(EditorDebugAccepted,kSharedEditorTelemetry)
AE_TAG(EditorBuildEnrolled,kSharedEditorTelemetry)
