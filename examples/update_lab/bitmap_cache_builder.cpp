#include "bitmap_cache_builder.h"
#include "model.h"
#include "apptraverse/distill.h"
#include <algorithm>
#include <limits>
#include <set>
#ifdef _WIN32
#include <windows.h>
#include <wincodec.h>
#else
#include <gdk-pixbuf/gdk-pixbuf.h>
#endif

namespace update_lab {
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
bool DecodeJpeg(Bytes const& jpeg, CachedBitmap& bitmap) {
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
bool DecodeJpeg(Bytes const& jpeg, CachedBitmap& bitmap) {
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
bool Merge(ae::RamDomainStorage& destination, ae::RamDomainStorage const& source) {
  for (auto const& [id, classes] : source.state) {
    if (destination.state.contains(id)) {
      if (destination.state.at(id) != classes) return false;
      continue;
    }
    destination.state[id] = classes;
  }
  destination.object_scopes.insert(source.object_scopes.begin(), source.object_scopes.end());
  return true;
}
}
bool PrepareBitmapCache(fs::path const& profile, InstalledImage const& installed,
    Release const& embedded_release, ae::RamDomainStorage const& embedded,
    BitmapPreparation& result, std::string& error) {
  result = {}; error.clear();
  auto fail = [&](std::string message) { error = std::move(message); return false; };
  FileLock lock{profile / "local" / "bitmap-cache-builder.lock"};
  if (!lock.acquired()) return fail("bitmap cache builder is already running");
  ae::RamDomainStorage graph;
  unsigned revision = 0;
  auto cache = Cache(profile);
  if (HasCachedComponent(cache, installed.release.supply)) {
    if (!LoadCachedState(cache, installed.release.supply, graph, revision) || revision != installed.release.id)
      return fail("bitmap supply state does not match descriptor");
  } else if (installed.release.supply == embedded_release.supply && installed.release.id == embedded_release.id) {
    graph.state = embedded.state; graph.object_scopes = embedded.object_scopes;
  } else return fail("bitmap supply state is unavailable");
  if (!Merge(graph, embedded)) return fail("bitmap embedded and installed state overlap");
  for (auto const& [locale, installed_revision] : installed.resources) {
    auto const* resource = FindLanguage(installed.release, locale);
    if (!resource || resource->revision != installed_revision) return fail("bitmap resource descriptor mismatch");
    if (resource->full.empty()) continue;
    ae::RamDomainStorage resource_store;
    if (!LoadCachedState(cache, resource->full, resource_store, revision) || revision != installed_revision ||
        !Merge(graph, resource_store)) return fail("bitmap resource state is unavailable or overlaps the supply");
  }
  ae::Domain domain{graph};
  std::set<std::pair<std::uint32_t, unsigned>> images;
  for (auto const& [id, classes] : graph.state) {
    if (!classes || !classes->contains(ImageControl::kClassId)) continue;
    ++result.controls;
    auto control = apptraverse::LoadApplication<ImageControl>(domain, id);
    if (!control->image.id().is_valid() || !graph.state.contains(control->image.id()))
      return fail("ImageControl has no installed direct Image object");
    auto image = control->image.Load();
    auto key = std::make_pair(control->image.id().id(), image->revision);
    if (!images.insert(key).second) continue;
    ++result.images;
    if (HasCachedBitmap(profile, key.first, key.second)) { ++result.hits; continue; }
    CachedBitmap bitmap;
    if (!DecodeJpeg(image->jpeg, bitmap)) return fail("native JPEG conversion failed");
    if (!AtomicWrite(BitmapCachePath(profile, key.first, key.second), Bmp(bitmap)))
      return fail("atomic bitmap cache publication failed");
    ++result.converted;
  }
  return true;
}
}
