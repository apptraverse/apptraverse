#include "bitmap_cache_builder.h"
#include "model.h"
#include "image_fixtures.h"
#include <chrono>
#include <iostream>

using namespace update_lab;
namespace {
void Require(bool condition, char const* message) { if (!condition) Fail(message); }
}
int main(int argc, char** argv) {
  if (argc != 2) Fail("bitmap test requires an artifact parent directory");
  RegisterModel();
  auto profile = fs::absolute(argv[1]) / ("bitmap-test-" +
      std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count()));
  auto embedded = BuildInstalledBootstrap();
  Release invariant{}; // No fallback base image in the new installed mode.
  auto prepare = [&](unsigned release, bool russian, unsigned expected_hits, unsigned expected_converted) {
    auto graph = DistillRelease(release, "bitmap-test", true);
    Require(!graph.install_file.state.empty() && graph.install_file.state.contains(kImageControlId),
        "native candidate install partition includes ImageControl");
    Require(SaveCachedState(Cache(profile), graph.definition.supply, graph.install_file, release), "save candidate base");
    InstalledImage descriptor{graph.definition, {}};
    if (russian) {
      auto const* resource = FindLanguage(descriptor.release, "ru");
      Require(resource != nullptr, "Russian resource definition");
      descriptor.resources["ru"] = resource->revision;
      Require(SaveCachedState(Cache(profile), resource->full, graph.downloads.at("ru"), resource->revision), "save candidate Russian");
    }
    BitmapPreparation result; std::string error;
    bool prepared = PrepareBitmapCache(profile, descriptor, invariant, embedded, result, error);
    Require(prepared, error.c_str());
    std::cout << "R" << release << " ru=" << russian << " controls=" << result.controls
              << " images=" << result.images << " hits=" << result.hits << " converted=" << result.converted << '\n';
    Require(result.controls == (russian ? 2U : 1U) && result.images == result.controls &&
        result.hits == expected_hits && result.converted == expected_converted, "cache hit/conversion counts");
    return descriptor;
  };
  auto original = prepare(0, false, 0, 1);
  CachedBitmap initial;
  constexpr std::uint32_t installed_id = 0x7b500001, russian_id = 0x7b500002;
  Require(ReadCachedBitmap(profile, installed_id, 0, initial) && initial.width == 240 && initial.height == 88 &&
      initial.stride == 960 && initial.pixels.size() == 240 * 88 * 4, "actual JPEG converts to native BMP dimensions");
  Require(initial.pixels[0] > 120 && initial.pixels[2] < 45 && initial.pixels[3] == 255,
      "BMP pixel channel order is opaque BGRA");
  Require(!HasCachedBitmap(profile, russian_id, 0), "absent optional graph is not decoded");
  auto first_path = BitmapCachePath(profile, installed_id, 0);
  auto first_time = fs::last_write_time(first_path);
  prepare(0, true, 1, 1);
  prepare(1, true, 2, 0);
  Require(fs::last_write_time(first_path) == first_time, "cache hits preserve files across text-only releases");
  prepare(2, true, 1, 1);
  CachedBitmap changed;
  Require(ReadCachedBitmap(profile, installed_id, 1, changed) && changed.pixels != initial.pixels &&
      HasCachedBitmap(profile, installed_id, 0), "image revision changes pixels and retains rollback cache");
  prepare(3, true, 1, 1);
  Require(HasCachedBitmap(profile, russian_id, 0) && HasCachedBitmap(profile, russian_id, 1),
      "optional image revisions coexist");
  prepare(0, true, 2, 0);
  Require(BitmapCachePath(profile, installed_id, 0, kBitmapRecipe + 1) != first_path &&
      !fs::exists(BitmapCachePath(profile, installed_id, 0, kBitmapRecipe + 1)), "recipe versions have separate cache keys");
  Require(BitmapCachePath(profile / "other-profile", installed_id, 0) != first_path,
      "profiles have separate cache keys");
  BitmapPreparation result; std::string error;
  InstalledImage absent = original; absent.release.supply = "supply-cache/missing";
  Require(!PrepareBitmapCache(profile, absent, invariant, embedded, result, error), "missing exact candidate fails");
  // An existing ready marker may describe another release: explicit descriptor wins.
  Require(WriteInstalled(profile, absent), "write unrelated current inventory");
  Require(PrepareBitmapCache(profile, original, invariant, embedded, result, error) && result.hits == 1,
      "exact supplied descriptor is independent of installed marker");
  {
    FileLock locked{profile / "local/bitmap-cache-builder.lock"};
    Require(locked.acquired() && !PrepareBitmapCache(profile, original, invariant, embedded, result, error),
        "concurrent preparation cannot share pending outputs");
  }
  {
    // Native direct pointers survive partitioning: the second control is in an
    // optional store while both controls refer to the one installed Image.
    ae::RamDomainStorage complete;
    ae::Domain domain{complete};
    auto image = Image::ptr::Create(ae::CreateWith{domain}.with_id(ae::ObjId{0x7b550001}));
    image->revision = 7;
    image->jpeg = Bytes{std::begin(fixtures::kInstalled0), std::end(fixtures::kInstalled0)};
    image.Save();
    auto first = ImageControl::ptr::Create(ae::CreateWith{domain}.with_id(ae::ObjId{0x7b450001}));
    first->image = image; first.Save();
    auto second = ImageControl::ptr::Create(ae::CreateWith{domain}.with_id(ae::ObjId{0x7b450002}));
    second->image = image; second.Save();
    ae::RamDomainStorage base, optional;
    for (auto const& [id, layers] : complete.state)
      (id == second.id() ? optional : base).state[id] = layers;
    Require(!optional.state.contains(image.id()) && base.state.contains(image.id()), "shared Image lives only in installed store");
    auto shared_profile = profile / "shared-image";
    Require(SaveCachedState(Cache(shared_profile), "supply-cache/shared", base, 0) &&
        SaveCachedState(Cache(shared_profile), "optional/shared", optional, 0), "save split direct-reference graph");
    InstalledImage descriptor{{0, 0, "supply-cache/shared", {{"optional", "optional/shared", second.id().id(), 0}}}, {{"optional", 0}}};
    Require(PrepareBitmapCache(shared_profile, descriptor, invariant, embedded, result, error) &&
        result.controls == 2 && result.images == 1 && result.converted == 1 && result.hits == 0,
        "two controls across stores prepare their shared direct Image only once");
  }
  Require(!fs::exists(fs::path{first_path.string() + ".pending"}), "atomic preparation leaves no pending output");
  std::cout << "BITMAP_CACHE_TEST PASS native JPEG, dimensions/pixels, optional graph, hits, revisions, rollback, recipe, descriptor, lock\n"
            << "artifacts=" << profile.string() << '\n';
}
