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
fs::path TextureBitmapPath(fs::path const& profile, std::uint32_t image_id, TextureSelection const&);
fs::path CompiledTexturePath(fs::path const& profile, std::uint32_t image_id, TextureSelection const&);
bool NeedsCompiledBc1(TextureSelection const&);
bool HasPreparedTexture(fs::path const& profile, std::uint32_t image_id, TextureSelection const&);
bool HasCachedBitmap(fs::path const& path);
bool HasCachedBitmap(fs::path const& profile, std::uint32_t image_id, unsigned revision);
bool ReadCachedBitmap(fs::path const& profile, std::uint32_t image_id, unsigned revision, CachedBitmap&);
std::optional<TextureQuality> ParseTextureQuality(std::string_view);
bool ApplyTextureProfileOption(DeviceProfile&, std::string_view option, std::string_view value);
DeviceProfile LauncherTextureProfile(std::vector<std::string> const& arguments);
bool InstallTexturePreset(fs::path const& image, fs::path const& profile,
    DeviceProfile const&, InstalledImage&);
}
