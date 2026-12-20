#include "bitmap_cache_builder.h"
#include "model.h"
#include "seed.h"
#include <iostream>

int main(int argc, char** argv) {
  using namespace update_lab;
  fs::path profile, descriptor;
  for (int n = 1; n < argc; ++n) {
    std::string argument = argv[n];
    if (argument == "--profile" && n + 1 < argc) profile = fs::absolute(argv[++n]);
    else if (argument == "--descriptor" && n + 1 < argc) descriptor = fs::absolute(argv[++n]);
    else Fail("bitmap builder requires --profile PATH --descriptor FILE");
  }
  if (profile.empty() || descriptor.empty()) Fail("bitmap builder requires --profile PATH --descriptor FILE");
  RegisterModel();
  Bytes bytes; InstalledImage installed; Release seed; ae::RamDomainStorage embedded; unsigned revision = 0;
  if (!ReadFile(descriptor, bytes) || !DecodeInstalledImage(bytes, installed)) Fail("bitmap descriptor read failed");
  bool named_install = installed.release.supply.starts_with("supply-cache/");
  Bytes embedded_bytes = named_install
      ? Bytes{std::begin(kInstalledBootstrap), std::end(kInstalledBootstrap)}
      : Bytes{std::begin(kSeedSupply), std::end(kSeedSupply)};
  if (!Decode(Bytes{std::begin(kSeedRelease), std::end(kSeedRelease)}, seed) ||
      !ApplyStatePackage(embedded_bytes, embedded, revision))
    Fail("bitmap embedded state read failed");
  if (named_install) seed.supply.clear(); // Named install files are mandatory.
  else if (HasCachedComponent(Cache(profile), installed.release.supply)) {
    // Historical full supplies already contain their embedded partition. Never
    // mix the old R0 seed's semantic objects into a later exact full supply.
    embedded.state.clear(); embedded.object_scopes.clear();
  }
  BitmapPreparation result; std::string error;
  if (!PrepareBitmapCache(profile, installed, seed, embedded, result, error)) Fail(error);
  std::cout << "BITMAP_CACHE recipe=" << kBitmapRecipe << " controls=" << result.controls
            << " images=" << result.images << " hits=" << result.hits << " converted=" << result.converted << '\n';
}
