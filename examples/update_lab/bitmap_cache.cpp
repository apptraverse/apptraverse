#include "bitmap_cache.h"
#include "device_texture_profile.h"
#include "install.h"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <thread>

namespace update_lab {
namespace {
std::uint32_t U32(Bytes const& b, std::size_t n) {
  return std::uint32_t{b[n]} | (std::uint32_t{b[n + 1]} << 8) |
      (std::uint32_t{b[n + 2]} << 16) | (std::uint32_t{b[n + 3]} << 24);
}
bool Header(Bytes const& b, std::uint64_t file_size, unsigned& w, unsigned& h) {
  if (b.size() < 54 || b[0] != 'B' || b[1] != 'M' || U32(b, 10) != 54 ||
      U32(b, 14) != 40 || b[26] != 1 || b[27] != 0 || b[28] != 32 ||
      b[29] != 0 || U32(b, 30) != 0) return false;
  w = U32(b, 18); h = U32(b, 22);
  auto size = std::uint64_t{w} * h * 4;
  return w && h && w <= 32768 && h <= 32768 && size <= kMaxBlobSize - 54 &&
      U32(b, 2) == size + 54 && U32(b, 34) == size && file_size == size + 54;
}
}
fs::path BitmapCachePath(fs::path const& profile, std::uint32_t image_id, unsigned revision, unsigned recipe) {
  return profile / "local" / ("bitmap-cache-v" + std::to_string(recipe)) /
      Platform() / "bgra32-native" /
      (std::to_string(image_id) + "-r" + std::to_string(revision) + ".bmp");
}
fs::path TextureBitmapPath(fs::path const& profile, std::uint32_t id, TextureSelection const& texture) {
  return profile / "local" / "texture-preview" / Platform() / texture.preset /
      (std::to_string(id) + "-r" + std::to_string(texture.revision) + "-v" +
       std::to_string(texture.recipe) + "-f" + std::to_string(static_cast<unsigned>(texture.format)) +
       "-out" + std::to_string(static_cast<unsigned>(texture.target_format)) +
       "-" + std::to_string(texture.resolution) + "-" + std::to_string(texture.target_resolution) + ".bmp");
}
fs::path CompiledTexturePath(fs::path const& profile, std::uint32_t id, TextureSelection const& texture) {
  return TextureBitmapPath(profile, id, texture).replace_extension(".native");
}
bool NeedsCompiledBc1(TextureSelection const& texture) {
  return texture.target_format == TextureFormat::Bc1Srgb &&
      (texture.format != TextureFormat::Bc1Srgb || texture.resolution != texture.target_resolution);
}
bool HasPreparedTexture(fs::path const& profile, std::uint32_t id, TextureSelection const& texture) {
  return HasCachedBitmap(TextureBitmapPath(profile, id, texture)) &&
      (!NeedsCompiledBc1(texture) || fs::is_regular_file(CompiledTexturePath(profile, id, texture)));
}
bool HasCachedBitmap(fs::path const& path) {
  std::error_code error;
  auto size = fs::file_size(path, error);
  if (error) return false;
  Bytes header(54); unsigned width = 0, height = 0;
  std::ifstream file{path, std::ios::binary};
  if (!file.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()))) return false;
  return Header(header, size, width, height);
}
bool HasCachedBitmap(fs::path const& profile, std::uint32_t id, unsigned revision) {
  return HasCachedBitmap(BitmapCachePath(profile, id, revision));
}
bool ReadCachedBitmap(fs::path const& profile, std::uint32_t id, unsigned revision, CachedBitmap& bitmap) {
  Bytes bytes; unsigned width = 0, height = 0;
  if (!ReadFile(BitmapCachePath(profile, id, revision), bytes) || !Header(bytes, bytes.size(), width, height)) return false;
  CachedBitmap result{width, height, width * 4, Bytes(bytes.size() - 54)};
  for (unsigned y = 0; y < height; ++y)
    std::copy_n(bytes.begin() + 54 + std::size_t{height - 1 - y} * result.stride,
                result.stride, result.pixels.begin() + std::size_t{y} * result.stride);
  bitmap = std::move(result);
  return true;
}
std::optional<TextureQuality> ParseTextureQuality(std::string_view value) {
  if (value == "auto") return TextureQuality::Auto;
  if (value == "low") return TextureQuality::Low;
  if (value == "medium") return TextureQuality::Medium;
  if (value == "high") return TextureQuality::High;
  return {};
}
bool ApplyTextureProfileOption(DeviceProfile& profile, std::string_view option, std::string_view value) {
  if (option == "--texture-quality") {
    auto quality = ParseTextureQuality(value);
    if (!quality) return false;
    profile.quality = *quality;
  } else if (option == "--texture-max-size") {
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), profile.max_texture_size);
    if (error != std::errc{} || end != value.data() + value.size() ||
        !profile.max_texture_size || profile.max_texture_size > 32768) return false;
  } else if (option == "--texture-budget") {
    if (value == "prepared") profile.prefer_prepared = true;
    else if (value == "portable") profile.prefer_prepared = false;
    else return false;
  } else if (option == "--texture-formats") {
    if (value == "jpeg") profile.formats = {TextureFormat::Jpeg};
    else if (value == "jpeg,bc1") profile.formats = {TextureFormat::Jpeg, TextureFormat::Bc1Srgb};
    else return false;
  } else return false;
  return true;
}
DeviceProfile LauncherTextureProfile(std::vector<std::string> const& arguments) {
  auto caps = ProbeNativeTextureCaps();
  auto cores = std::thread::hardware_concurrency();
  DeviceProfile profile{{TextureFormat::Jpeg}, caps.max_texture_size, cores > 0 && cores <= 4};
  if (caps.bc1_srgb) profile.formats.push_back(TextureFormat::Bc1Srgb);
  for (std::size_t i = 0; i < arguments.size(); ++i) {
    auto const& option = arguments[i];
    if (option != "--texture-quality" && option != "--texture-max-size" &&
        option != "--texture-budget" && option != "--texture-formats") continue;
    if (i + 1 == arguments.size() || !ApplyTextureProfileOption(profile, option, arguments[i + 1]))
      Fail("invalid texture profile option " + option);
    ++i;
  }
  return profile;
}
bool InstallTexturePreset(fs::path const& image, fs::path const& profile,
    DeviceProfile const& device, InstalledImage& installed) {
  auto manifest = image / "presets.bin";
  if (!fs::exists(manifest)) return true;
  Bytes bytes;
  std::vector<TextureSelection> definitions;
  if (!ReadFile(manifest, bytes) || !Decode(bytes, definitions)) return false;
  auto selection = FindTexturePreset(definitions, device);
  if (!selection || !ValidTextureComponent(selection->component, selection->preset)) return false;
  auto source = image / "presets" / selection->preset / "texture.ats";
  if (!CopyAtomic(source, Cache(profile) / FileId(selection->component))) return false;
  installed.texture = *selection;
  installed.texture->target_resolution =
      std::min({selection->resolution, device.max_texture_size, TextureQualityLimit(device.quality)});
  installed.texture->target_format = TextureOutputFormat(device);
  return true;
}
}
