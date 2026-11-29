#include "bitmap_cache.h"
#include <algorithm>
#include <fstream>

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
bool HasCachedBitmap(fs::path const& profile, std::uint32_t id, unsigned revision) {
  auto path = BitmapCachePath(profile, id, revision);
  std::error_code error;
  auto size = fs::file_size(path, error);
  if (error) return false;
  Bytes header(54); unsigned width = 0, height = 0;
  std::ifstream file{path, std::ios::binary};
  if (!file.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()))) return false;
  return Header(header, size, width, height);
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
}
