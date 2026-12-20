#include "model.h"
#include "publish.h"
#include "texture_codec.h"
#include "apptraverse/distill.h"
#include <algorithm>

namespace update_lab {
namespace {
PublishedTexture Package(ImageData const& image, std::string preset, TextureFormat format,
    unsigned width, unsigned height, std::vector<Bytes> levels) {
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto asset = TextureVariant::ptr::Create(ae::CreateWith{domain}.with_id(kTextureVariantId));
  asset->image = ae::ObjId{image.id};
  asset->revision = image.revision;
  asset->width = width;
  asset->height = height;
  asset->recipe = kTextureRecipe;
  asset->format = format;
  asset->levels = std::move(levels);
  asset->SetObjectScope({kTextureVariantId, {}, true});
  asset.Save();
  return {{std::move(preset), {}, image.revision, std::max(width, height), format, kTextureRecipe},
      FullState(storage, image.revision)};
}
}

std::vector<PublishedTexture> BuildTexturePresets(unsigned, ae::RamDomainStorage& install_file) {
  ImageData source;
  CachedBitmap bitmap;
  if (!ReadImage(install_file, kImageControlId, source) || !DecodeTextureJpeg(source.jpeg, bitmap))
    Fail("preset image has no readable canonical JPEG");
  std::vector<PublishedTexture> presets;
  presets.push_back(Package(source, "full-source", TextureFormat::Jpeg,
      bitmap.width, bitmap.height, {source.jpeg}));
  LimitTexture(bitmap, kTextureLow);
  Bytes compact;
  if (!EncodeTextureJpeg(bitmap, compact)) Fail("compact JPEG preparation failed");
  presets.push_back(Package(source, "compact-source", TextureFormat::Jpeg,
      bitmap.width, bitmap.height, {std::move(compact)}));
  presets.push_back(Package(source, "ready-bc1", TextureFormat::Bc1Srgb,
      bitmap.width, bitmap.height, EncodeBc1Mipmaps(bitmap)));
  ae::Domain domain{install_file};
  auto image = apptraverse::LoadApplication<Image>(domain, ae::ObjId{source.id});
  image->jpeg.clear();
  image.Save();
  return presets;
}

}
