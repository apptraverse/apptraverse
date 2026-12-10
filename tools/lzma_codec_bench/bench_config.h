#pragma once
// Unused object-store policy branches need no LZ4 link in this standalone tool.
// CompressLzma/ExpandLzma are the unchanged production implementation.
#define AE_OBJECTS_EMBEDDED_COMPRESSION AE_OBJECTS_CODEC_NONE
#define AE_OBJECTS_PERSISTENCE_COMPRESSION AE_OBJECTS_CODEC_NONE
