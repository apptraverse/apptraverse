#pragma once
#include "bitmap_cache.h"
#include "install.h"

namespace update_lab {
struct BitmapPreparation {
  unsigned controls{}, images{}, hits{}, converted{};
};
// The descriptor is the exact candidate or installed image, never inferred from
// the current inventory. Embedded fallback is allowed only for its own release.
bool PrepareBitmapCache(fs::path const& profile, InstalledImage const&,
    Release const& embedded_release, ae::RamDomainStorage const& embedded,
    BitmapPreparation&, std::string& error);
}
