#include "editor_cache.h"
#include "editor_update.h"
#include "apptraverse/single_file_user_storage.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace update_lab;
using namespace apptraverse::example::shared_editor;
#define CHECK(x) do { if (!(x)) { std::cerr << "cache line " << __LINE__ << "\n"; std::abort(); } } while(false)
int main(int argc, char** argv) {
  if (argc != 4) return 2;
  auto parent = fs::canonical(fs::temp_directory_path());
  auto root = parent / ("editor-cache-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(!fs::exists(root)); fs::create_directories(root);
  auto profile = root / "profile";
  auto graph = BuildEditorRelease(2, argv[1]);
  Bytes before; CHECK(apptraverse::SerializeNativeStorage(graph, before));
  InstalledImage r2{{2,1,"supply/2",{}},{}};
  CHECK(SaveCachedState(Cache(profile), r2.release.supply, graph, 2));
  CHECK(PrepareBitmapCache(profile, r2, fs::absolute(argv[3])));
  constexpr std::uint32_t image = 0x7e202002;
  CachedBitmap bitmap; CHECK(ReadCachedBitmap(profile, image, 1, bitmap));
  CHECK(bitmap.width && bitmap.height && bitmap.stride == bitmap.width * 4 && bitmap.pixels.size() == std::size_t{bitmap.width} * bitmap.height * 4);
  auto path = BitmapCachePath(profile, image, 1); auto stamp = fs::last_write_time(path);
  CHECK(PrepareBitmapCache(profile, r2, fs::absolute(argv[3])) && fs::last_write_time(path) == stamp);
  CHECK(PrepareBitmapCache(profile, r2, fs::absolute(argv[2]))); // Same native recipe1 is supported by both executable builds.
  CHECK(!HasCachedBitmap(profile, image, 0) && BitmapCachePath(profile, image, 1, kBitmapRecipe + 1) != path);
  auto original = BuildEditorRelease(0, argv[1]); InstalledImage r0{{0,0,"supply/0",{}},{}};
  CHECK(SaveCachedState(Cache(profile), r0.release.supply, original, 0));
  CHECK(PrepareBitmapCache(profile, r0, fs::absolute(argv[2])) && HasCachedBitmap(profile, image, 1));
  Bytes after; CHECK(apptraverse::SerializeNativeStorage(graph, after) && after == before);
  Bytes helper; CHECK(ReadFile(argv[3], helper));
  auto bundle = PackageRaw(Encode(ExecutableBundle{Bytes{'a','p','p'}, helper}), 3, 1, 1);
  auto slot = root / "slots/E1";
  CHECK(InstallExecutableFiles(slot, bundle, 1, "shared_editor"));
  CHECK(fs::is_regular_file(slot / BinaryName("shared_editor")) && fs::is_regular_file(slot / BitmapHelperName("shared_editor")));
  CHECK(PrepareBitmapCache(profile, r2, slot / BitmapHelperName("shared_editor")));
  InstalledImage missing = r2; missing.release.supply = "supply/missing";
  CHECK(!PrepareBitmapCache(profile, missing, slot / BitmapHelperName("shared_editor")));
  CHECK(root.is_absolute() && root.parent_path() == parent && root.filename().string().starts_with("editor-cache-test-"));
  fs::remove_all(root);
  std::cout << "PASS editor PNG/BMP helper pair/cache hit/recipe/revision/rollback/exact descriptor/source retained\n";
}
