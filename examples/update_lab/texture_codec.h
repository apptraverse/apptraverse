#pragma once

#include "bitmap_cache.h"

namespace update_lab {

inline constexpr unsigned kTextureRecipe = 1;
inline constexpr unsigned kTextureLow = 96, kTextureMedium = 160, kTextureHigh = 240;

bool DecodeTextureJpeg(Bytes const&, CachedBitmap&);
bool EncodeTextureJpeg(CachedBitmap const&, Bytes&);
void LimitTexture(CachedBitmap&, unsigned max_side);
std::vector<Bytes> EncodeBc1Mipmaps(CachedBitmap);
bool DecodeBc1(unsigned width, unsigned height, Bytes const&, CachedBitmap&);
bool ValidBc1Mipmaps(unsigned width, unsigned height, std::vector<Bytes> const&);

}
