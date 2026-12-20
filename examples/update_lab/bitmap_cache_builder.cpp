#include "bitmap_cache_builder.h"
#include "texture_codec.h"
#include "model.h"
#include "apptraverse/distill.h"
#include "apptraverse/single_file_user_storage.h"
#include <algorithm>
#include <limits>
#include <set>

namespace update_lab {
namespace {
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
bool DecodePreset(fs::path const& cache, TextureSelection const& choice, ae::ObjId source,
    CachedBitmap& bitmap) {
  ae::RamDomainStorage storage;
  unsigned revision = 0;
  if (!LoadCachedState(cache, choice.component, storage, revision) ||
      revision != choice.revision || !storage.state.contains(kTextureVariantId)) return false;
  ae::Domain domain{storage};
  auto texture = apptraverse::LoadApplication<TextureVariant>(domain, kTextureVariantId);
  if (texture->image != source || texture->revision != choice.revision ||
      texture->recipe != choice.recipe || choice.recipe != kTextureRecipe ||
      texture->format != choice.format || std::max(texture->width, texture->height) != choice.resolution ||
      !choice.target_resolution || choice.target_resolution > choice.resolution) return false;
  if (texture->format == TextureFormat::Jpeg) {
    if (texture->levels.size() != 1 || !DecodeTextureJpeg(texture->levels.front(), bitmap) ||
        bitmap.width != texture->width || bitmap.height != texture->height) return false;
  } else if (texture->format == TextureFormat::Bc1Srgb) {
    if (!ValidBc1Mipmaps(texture->width, texture->height, texture->levels) ||
        !DecodeBc1(texture->width, texture->height, texture->levels.front(), bitmap)) return false;
  } else return false;
  LimitTexture(bitmap, choice.target_resolution);
  return true;
}
bool SaveCompiledBc1(fs::path const& path, ae::ObjId image, TextureSelection const& choice,
    CachedBitmap const& bitmap) {
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto asset = TextureVariant::ptr::Create(ae::CreateWith{domain}.with_id(kTextureVariantId));
  asset->image = image;
  asset->revision = choice.revision;
  asset->width = bitmap.width;
  asset->height = bitmap.height;
  asset->recipe = choice.recipe;
  asset->format = TextureFormat::Bc1Srgb;
  asset->levels = EncodeBc1Mipmaps(bitmap);
  asset->SetObjectScope({kTextureVariantId, {}, true});
  asset.Save();
  Bytes bytes;
  return !asset->levels.empty() && apptraverse::SerializeNativeStorage(storage, bytes) && AtomicWrite(path, bytes);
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
    auto texture = id == kImageControlId && installed.texture ? &*installed.texture : nullptr;
    if (texture && (!ValidTextureComponent(texture->component, texture->preset) ||
        texture->revision != key.second || !HasCachedComponent(cache, texture->component)))
      return fail("texture preset descriptor does not match the installed image");
    auto path = texture ? TextureBitmapPath(profile, key.first, *texture)
                        : BitmapCachePath(profile, key.first, key.second);
    if (texture ? HasPreparedTexture(profile, key.first, *texture) : HasCachedBitmap(path)) {
      ++result.hits; continue;
    }
    CachedBitmap bitmap;
    if (texture ? !DecodePreset(cache, *texture, control->image.id(), bitmap)
                : !DecodeTextureJpeg(image->jpeg, bitmap)) return fail("image conversion failed");
    if (texture && NeedsCompiledBc1(*texture) &&
        !SaveCompiledBc1(CompiledTexturePath(profile, key.first, *texture), control->image.id(), *texture, bitmap))
      return fail("compiled BC1 publication failed");
    if (!AtomicWrite(path, Bmp(bitmap)))
      return fail("atomic bitmap cache publication failed");
    ++result.converted;
  }
  return true;
}
}
