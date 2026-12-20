#ifndef APPTRAVERSE_EXAMPLE_SURFACES_WINDOW_CATALOG_ANDROID_EMBEDDED_PROFILE_H_
#define APPTRAVERSE_EXAMPLE_SURFACES_WINDOW_CATALOG_ANDROID_EMBEDDED_PROFILE_H_

#include <filesystem>

#include "aether-objects/domain_storage/ram_domain_storage.h"

namespace apptraverse::example::surfaces {

struct WindowCatalogAndroidEmbeddedProfile {
  // files_dir is Android's private getFilesDir(); both selectors are relative.
  // The optional seed is resolved only when no LOCAL snapshot exists.
  explicit WindowCatalogAndroidEmbeddedProfile(
      std::filesystem::path const& files_dir,
      std::filesystem::path const& state_subdir,
      std::filesystem::path const& local_seed_subdir = {});

  std::filesystem::path state_dir;
  std::filesystem::path local_dir;
  ae::RamDomainStorage user;
  ae::RamDomainStorage local;
};

}  // namespace apptraverse::example::surfaces

#endif  // APPTRAVERSE_EXAMPLE_SURFACES_WINDOW_CATALOG_ANDROID_EMBEDDED_PROFILE_H_
