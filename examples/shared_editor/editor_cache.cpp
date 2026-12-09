#include "editor_cache.h"
#include "editor_update.h"
#include <algorithm>
#include <set>
#ifdef _WIN32
#include <windows.h>
#include <wincodec.h>
#else
#include <gdk-pixbuf/gdk-pixbuf.h>
#endif
namespace apptraverse::example::shared_editor {
using namespace update_lab;
namespace {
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
bool DecodePng(Bytes const& jpeg, CachedBitmap& bitmap) {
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
        FAILED(decoder->GetContainerFormat(&format)) || format != GUID_ContainerFormatPng ||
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
bool DecodePng(Bytes const& jpeg, CachedBitmap& bitmap) {
  GError* error = nullptr;
  auto* loader = gdk_pixbuf_loader_new_with_type("png", &error);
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
        destination[2] = source[0]; destination[3] = channels == 4 ? source[3] : 255;
      }
      bitmap = std::move(next); ok = true;
    }
  }
  g_object_unref(loader);
  return ok;
}
#endif
void Put32(Bytes& bytes, std::size_t offset, std::uint32_t value) {
  for (unsigned n = 0; n < 4; ++n) bytes[offset + n] = static_cast<std::uint8_t>(value >> (n * 8));
}
Bytes Bmp(CachedBitmap const& bitmap) {
  Bytes bytes(54 + bitmap.pixels.size());
  bytes[0] = 'B'; bytes[1] = 'M';
  Put32(bytes, 2, static_cast<std::uint32_t>(bytes.size())); Put32(bytes, 10, 54); Put32(bytes, 14, 40);
  Put32(bytes, 18, bitmap.width); Put32(bytes, 22, bitmap.height);
  bytes[26] = 1; bytes[28] = 32; Put32(bytes, 34, static_cast<std::uint32_t>(bitmap.pixels.size()));
  for (unsigned y = 0; y < bitmap.height; ++y)
    std::copy_n(bitmap.pixels.begin() + std::size_t{y} * bitmap.stride, bitmap.stride,
                bytes.begin() + 54 + std::size_t{bitmap.height - 1 - y} * bitmap.stride);
  return bytes;
}
}
bool PrepareEditorBitmapCache(fs::path const& profile, InstalledImage const& installed,
                              BitmapPreparation& result, std::string& error) {
  result = {}; error.clear();
  auto fail = [&](char const* message) { error = message; return false; };
  FileLock lock{profile / "local/editor-bitmap-cache-builder.lock"};
  if (!lock.acquired()) return fail("editor bitmap builder is already running");
  ae::RamDomainStorage graph; unsigned revision{};
  if (!LoadCachedState(Cache(profile), installed.release.supply, graph, revision) || revision != installed.release.id)
    return fail("exact installed editor supply is unavailable");
  EnsureEditorReleaseRegistration(); ae::Domain domain{graph};
  std::set<std::pair<std::uint32_t, unsigned>> seen;
  for (auto const& [id, classes] : graph.state) {
    if (!classes || !classes->contains(ReleaseImageControl::kClassId)) continue;
    ++result.controls;
    auto control = ReleaseImageControl::ptr::Declare(ae::CreateWith{domain}.with_id(id)).Load();
    if (!control || !control->image.id().is_valid() || !graph.state.contains(control->image.id()))
      return fail("editor ImageControl has no exact installed native Image");
    auto image = control->image.Load();
    if (!image) return fail("editor Image could not load");
    auto key = std::make_pair(image->obj_id.id(), image->revision);
    if (!seen.insert(key).second) continue;
    ++result.images;
    if (HasCachedBitmap(profile, key.first, key.second)) { ++result.hits; continue; }
    CachedBitmap bitmap;
    if (!DecodePng(image->png, bitmap)) return fail("native editor PNG conversion failed");
    if (!AtomicWrite(BitmapCachePath(profile, key.first, key.second), Bmp(bitmap)))
      return fail("editor bitmap cache publication failed");
    ++result.converted;
  }
  return true;
}
}
