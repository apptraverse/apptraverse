#pragma once
#include "wire.h"

namespace update_lab {
// This module only reads prepared native BMPs. JPEG decoding belongs exclusively
// to the separately installed bitmap-cache builder executable.
inline constexpr unsigned kBitmapRecipe = 1;
struct CachedBitmap {
  unsigned width{}, height{}, stride{};
  Bytes pixels; // Top-down BGRA8, opaque alpha.
};
fs::path BitmapCachePath(fs::path const& profile, std::uint32_t image_id, unsigned revision,
    unsigned recipe = kBitmapRecipe);
bool HasCachedBitmap(fs::path const& profile, std::uint32_t image_id, unsigned revision);
bool ReadCachedBitmap(fs::path const& profile, std::uint32_t image_id, unsigned revision, CachedBitmap&);
}
