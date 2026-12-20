#include "texture_codec.h"
#include <algorithm>
#include <array>
#ifdef _WIN32
#include <windows.h>
#include <wincodec.h>
#else
#include <gdk-pixbuf/gdk-pixbuf.h>
#endif

namespace update_lab {
bool Dimensions(unsigned width, unsigned height) {
  return width && height && width <= 32768 && height <= 32768 &&
      std::uint64_t{width} * height * 4 <= kMaxBlobSize - 54;
}
#ifdef _WIN32
template<class T> class Com {
 public:
  ~Com() { if (value_) value_->Release(); }
  T** out() { return &value_; }
  T* operator->() const { return value_; }
  T* get() const { return value_; }
 private:
  T* value_{nullptr};
};
bool DecodeTextureJpeg(Bytes const& jpeg, CachedBitmap& bitmap) {
  auto initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  if (FAILED(initialized)) return false;
  bool result = [&] {
    Com<IWICImagingFactory> factory;
    Com<IWICStream> stream;
    Com<IWICBitmapDecoder> decoder;
    Com<IWICBitmapFrameDecode> frame;
    Com<IWICFormatConverter> converter;
    GUID format{};
    if (jpeg.empty() || jpeg.size() > MAXDWORD ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.out()))) ||
        FAILED(factory->CreateStream(stream.out())) ||
        FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(jpeg.data()), static_cast<DWORD>(jpeg.size()))) ||
        FAILED(factory->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnLoad, decoder.out())) ||
        FAILED(decoder->GetContainerFormat(&format)) || format != GUID_ContainerFormatJpeg ||
        FAILED(decoder->GetFrame(0, frame.out()))) return false;
    UINT width = 0, height = 0;
    if (FAILED(frame->GetSize(&width, &height)) || !Dimensions(width, height) ||
        FAILED(factory->CreateFormatConverter(converter.out())) ||
        FAILED(converter->Initialize(frame.get(), GUID_WICPixelFormat32bppBGRA,
            WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    CachedBitmap next{width, height, width * 4, Bytes(std::size_t{width} * height * 4)};
    if (FAILED(converter->CopyPixels(nullptr, next.stride,
        static_cast<UINT>(next.pixels.size()), next.pixels.data()))) return false;
    bitmap = std::move(next);
    return true;
  }();
  CoUninitialize();
  return result;
}
#else
bool DecodeTextureJpeg(Bytes const& jpeg, CachedBitmap& bitmap) {
  GError* error = nullptr;
  auto* loader = gdk_pixbuf_loader_new_with_type("jpeg", &error);
  if (!loader) { if (error) g_error_free(error); return false; }
  bool loaded = gdk_pixbuf_loader_write(loader, jpeg.data(), jpeg.size(), &error) != FALSE;
  if (error) { g_error_free(error); error = nullptr; }
  bool closed = gdk_pixbuf_loader_close(loader, &error) != FALSE;
  if (error) g_error_free(error);
  auto* pixbuf = loaded && closed ? gdk_pixbuf_loader_get_pixbuf(loader) : nullptr;
  bool ok = false;
  if (pixbuf) {
    auto width = static_cast<unsigned>(gdk_pixbuf_get_width(pixbuf));
    auto height = static_cast<unsigned>(gdk_pixbuf_get_height(pixbuf));
    auto channels = gdk_pixbuf_get_n_channels(pixbuf);
    if (Dimensions(width, height) && gdk_pixbuf_get_bits_per_sample(pixbuf) == 8 && channels >= 3) {
      CachedBitmap next{width, height, width * 4, Bytes(std::size_t{width} * height * 4)};
      auto const* pixels = gdk_pixbuf_get_pixels(pixbuf);
      auto stride = gdk_pixbuf_get_rowstride(pixbuf);
      for (unsigned y = 0; y < height; ++y) for (unsigned x = 0; x < width; ++x) {
        auto const* source = pixels + std::size_t{y} * stride + std::size_t{x} * channels;
        auto* destination = next.pixels.data() + std::size_t{y} * next.stride + x * 4;
        destination[0] = source[2]; destination[1] = source[1];
        destination[2] = source[0]; destination[3] = 255;
      }
      bitmap = std::move(next); ok = true;
    }
  }
  g_object_unref(loader);
  return ok;
}
#endif

bool EncodeTextureJpeg(CachedBitmap const& bitmap, Bytes& result) {
  if (!Dimensions(bitmap.width, bitmap.height)) return false;
  Bytes rgb(std::size_t{bitmap.width} * bitmap.height * 3);
  for (std::size_t pixel = 0; pixel < rgb.size() / 3; ++pixel) {
#ifdef _WIN32
    std::copy_n(bitmap.pixels.data() + pixel * 4, 3, rgb.data() + pixel * 3);
#else
    auto src = bitmap.pixels.data() + pixel * 4;
    auto dst = rgb.data() + pixel * 3;
    dst[0] = src[2]; dst[1] = src[1]; dst[2] = src[0];
#endif
  }
#ifdef _WIN32
  if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return false;
  bool encoded = [&] {
    Com<IWICImagingFactory> factory;
    Com<IStream> stream;
    Com<IWICBitmapEncoder> encoder;
    Com<IWICBitmapFrameEncode> frame;
    Com<IPropertyBag2> properties;
    auto format = GUID_WICPixelFormat24bppBGR;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(factory.out()))) ||
        FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.out())) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, encoder.out())) ||
        FAILED(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(frame.out(), properties.out())) ||
        FAILED(frame->Initialize(properties.get())) ||
        FAILED(frame->SetSize(bitmap.width, bitmap.height)) ||
        FAILED(frame->SetPixelFormat(&format)) || format != GUID_WICPixelFormat24bppBGR ||
        FAILED(frame->WritePixels(bitmap.height, bitmap.width * 3, static_cast<UINT>(rgb.size()), rgb.data())) ||
        FAILED(frame->Commit()) || FAILED(encoder->Commit())) return false;
    STATSTG info{};
    LARGE_INTEGER offset{};
    if (FAILED(stream->Stat(&info, STATFLAG_NONAME)) || info.cbSize.QuadPart > kMaxBlobSize ||
        FAILED(stream->Seek(offset, STREAM_SEEK_SET, nullptr))) return false;
    Bytes bytes(static_cast<std::size_t>(info.cbSize.QuadPart));
    ULONG received = 0;
    if (bytes.empty() || FAILED(stream->Read(bytes.data(), static_cast<ULONG>(bytes.size()), &received)) ||
        received != bytes.size()) return false;
    result = std::move(bytes);
    return true;
  }();
  CoUninitialize();
  return encoded;
#else
  auto* pixbuf = gdk_pixbuf_new_from_data(rgb.data(), GDK_COLORSPACE_RGB, FALSE, 8,
      static_cast<int>(bitmap.width), static_cast<int>(bitmap.height),
      static_cast<int>(bitmap.width * 3), nullptr, nullptr);
  if (!pixbuf) return false;
  gchar* data = nullptr;
  gsize size = 0;
  GError* error = nullptr;
  bool encoded = gdk_pixbuf_save_to_buffer(pixbuf, &data, &size, "jpeg", &error, "quality", "85", nullptr) != FALSE;
  if (encoded) result.assign(reinterpret_cast<std::uint8_t*>(data),
      reinterpret_cast<std::uint8_t*>(data) + size);
  g_free(data);
  if (error) g_error_free(error);
  g_object_unref(pixbuf);
  return encoded;
#endif
}

namespace {
using Color = std::array<unsigned, 3>;

CachedBitmap Resize(CachedBitmap const& source, unsigned width, unsigned height) {
  CachedBitmap next{width, height, width * 4, Bytes(std::size_t{width} * height * 4)};
  for (unsigned y = 0; y < height; ++y) for (unsigned x = 0; x < width; ++x) {
    auto left = x * source.width / width;
    auto right = std::max(left + 1, (x + 1) * source.width / width);
    auto top = y * source.height / height;
    auto bottom = std::max(top + 1, (y + 1) * source.height / height);
    std::array<std::uint64_t, 3> sum{};
    for (auto sy = top; sy < bottom; ++sy) for (auto sx = left; sx < right; ++sx) {
      auto pixel = source.pixels.data() + std::size_t{sy} * source.stride + sx * 4;
      for (unsigned channel = 0; channel < 3; ++channel) sum[channel] += pixel[channel];
    }
    auto pixel = next.pixels.data() + std::size_t{y} * next.stride + x * 4;
    auto count = (right - left) * (bottom - top);
    for (unsigned channel = 0; channel < 3; ++channel)
      pixel[channel] = static_cast<std::uint8_t>(sum[channel] / count);
    pixel[3] = 255;
  }
  return next;
}

unsigned Rgb565(Color const& bgra) {
  return ((bgra[2] >> 3) << 11) | ((bgra[1] >> 2) << 5) | (bgra[0] >> 3);
}
Color From565(unsigned value) {
  return {(value & 31) * 255 / 31, ((value >> 5) & 63) * 255 / 63, (value >> 11) * 255 / 31};
}
std::array<Color, 4> Palette(unsigned first, unsigned second) {
  std::array<Color, 4> colors{From565(first), From565(second), {}, {}};
  for (unsigned c = 0; c < 3; ++c) {
    if (first > second) {
      colors[2][c] = (2 * colors[0][c] + colors[1][c]) / 3;
      colors[3][c] = (colors[0][c] + 2 * colors[1][c]) / 3;
    } else {
      colors[2][c] = (colors[0][c] + colors[1][c]) / 2;
    }
  }
  return colors;
}
unsigned Distance(Color const& a, Color const& b) {
  unsigned distance = 0;
  for (unsigned c = 0; c < 3; ++c) {
    int delta = static_cast<int>(a[c]) - static_cast<int>(b[c]);
    distance += static_cast<unsigned>(delta * delta);
  }
  return distance;
}
std::size_t BlockBytes(unsigned width, unsigned height) {
  return std::size_t{(width + 3) / 4} * ((height + 3) / 4) * 8;
}
Bytes EncodeBlocks(CachedBitmap const& bitmap) {
  Bytes blocks;
  blocks.reserve(BlockBytes(bitmap.width, bitmap.height));
  for (unsigned y = 0; y < bitmap.height; y += 4) for (unsigned x = 0; x < bitmap.width; x += 4) {
    std::array<Color, 16> pixels;
    for (unsigned i = 0; i < pixels.size(); ++i) {
      auto px = std::min(bitmap.width - 1, x + i % 4);
      auto py = std::min(bitmap.height - 1, y + i / 4);
      auto p = bitmap.pixels.data() + std::size_t{py} * bitmap.stride + px * 4;
      pixels[i] = {p[0], p[1], p[2]};
    }
    unsigned first = 0, second = 0, furthest = 0;
    for (unsigned i = 0; i < pixels.size(); ++i) for (unsigned j = i + 1; j < pixels.size(); ++j) {
      auto distance = Distance(pixels[i], pixels[j]);
      if (distance > furthest) { first = i; second = j; furthest = distance; }
    }
    first = Rgb565(pixels[first]);
    second = Rgb565(pixels[second]);
    if (first < second) std::swap(first, second);
    auto colors = Palette(first, second);
    std::uint32_t indices = 0;
    for (unsigned i = 0; i < pixels.size(); ++i) {
      unsigned best = 0;
      for (unsigned c = 1; c < (first == second ? 3U : 4U); ++c)
        if (Distance(pixels[i], colors[c]) < Distance(pixels[i], colors[best])) best = c;
      indices |= best << (i * 2);
    }
    for (auto endpoint : {first, second}) {
      blocks.push_back(static_cast<std::uint8_t>(endpoint));
      blocks.push_back(static_cast<std::uint8_t>(endpoint >> 8));
    }
    for (unsigned b = 0; b < 4; ++b) blocks.push_back(static_cast<std::uint8_t>(indices >> (b * 8)));
  }
  return blocks;
}
}

void LimitTexture(CachedBitmap& bitmap, unsigned max_side) {
  auto longest = std::max(bitmap.width, bitmap.height);
  if (!max_side || longest <= max_side) return;
  bitmap = Resize(bitmap, std::max(1U, bitmap.width * max_side / longest),
      std::max(1U, bitmap.height * max_side / longest));
}
std::vector<Bytes> EncodeBc1Mipmaps(CachedBitmap bitmap) {
  std::vector<Bytes> levels;
  if (!Dimensions(bitmap.width, bitmap.height)) return levels;
  for (;;) {
    levels.push_back(EncodeBlocks(bitmap));
    if (bitmap.width == 1 && bitmap.height == 1) return levels;
    bitmap = Resize(bitmap, std::max(1U, bitmap.width / 2), std::max(1U, bitmap.height / 2));
  }
}
bool ValidBc1Mipmaps(unsigned width, unsigned height, std::vector<Bytes> const& levels) {
  if (!Dimensions(width, height)) return false;
  for (std::size_t i = 0; i < levels.size(); ++i) {
    if (levels[i].size() != BlockBytes(width, height)) return false;
    if (width == 1 && height == 1) return i + 1 == levels.size();
    width = std::max(1U, width / 2);
    height = std::max(1U, height / 2);
  }
  return false;
}
bool DecodeBc1(unsigned width, unsigned height, Bytes const& blocks, CachedBitmap& bitmap) {
  if (!Dimensions(width, height) || blocks.size() != BlockBytes(width, height)) return false;
  bitmap = {width, height, width * 4, Bytes(std::size_t{width} * height * 4)};
  std::size_t offset = 0;
  for (unsigned y = 0; y < height; y += 4) for (unsigned x = 0; x < width; x += 4, offset += 8) {
    auto first = unsigned{blocks[offset]} | (unsigned{blocks[offset + 1]} << 8);
    auto second = unsigned{blocks[offset + 2]} | (unsigned{blocks[offset + 3]} << 8);
    auto colors = Palette(first, second);
    for (unsigned dy = 0; dy < 4 && y + dy < height; ++dy)
      for (unsigned dx = 0; dx < 4 && x + dx < width; ++dx) {
        auto index = (blocks[offset + 4 + dy] >> (dx * 2)) & 3;
        auto p = bitmap.pixels.data() + std::size_t{y + dy} * bitmap.stride + (x + dx) * 4;
        for (unsigned c = 0; c < 3; ++c) p[c] = static_cast<std::uint8_t>(colors[index][c]);
        p[3] = (first <= second && index == 3) ? 0 : 255;
      }
  }
  return true;
}

}
