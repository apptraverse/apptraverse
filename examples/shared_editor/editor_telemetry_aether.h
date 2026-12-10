#pragma once
#include "editor_telemetry.h"
#include "apptraverse/aether_telemetry.h"
namespace apptraverse::example::shared_editor {
// Register before constructing the process owner SDK. This is the existing
// native collector namespace registry, with the ordinary SDK delivery channel.
inline bool RegisterEditorTelemetryForAether(){
#ifdef APPTRAVERSE_TELEMETRY_DISABLED
  return true;
#elif defined(AE_PRODUCT_TELEMETRY_CATALOG)
  return RegisterAetherTelemetrySink<EditorTeleSink>(std::string{ae::telemetry_catalog::CatalogId(EditorTeleSink::kName)});
#else
  return RegisterAetherTelemetrySink<EditorTeleSink>("source-callsite-v1");
#endif
}
}
