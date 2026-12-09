#pragma once
#include "../update_lab/bitmap_cache_builder.h"
namespace apptraverse::example::shared_editor {
bool PrepareEditorBitmapCache(update_lab::fs::path const&, update_lab::InstalledImage const&,
    update_lab::BitmapPreparation&, std::string& error);
}
