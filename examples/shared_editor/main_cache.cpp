#include "editor_cache.h"
#include <iostream>
int main(int argc, char** argv) {
  using namespace update_lab;
  fs::path profile, descriptor;
  for (int at = 1; at < argc; ++at) {
    std::string option{argv[at]};
    if (at + 1 == argc) return 2;
    if (option == "--profile") profile = fs::absolute(argv[++at]);
    else if (option == "--descriptor") descriptor = fs::absolute(argv[++at]);
    else return 2;
  }
  if (profile.empty() || descriptor.empty()) return 2;
  Bytes bytes; InstalledImage installed;
  if (!ReadFile(descriptor, bytes) || !DecodeInstalledImage(bytes, installed)) return 3;
  BitmapPreparation result; std::string error;
  if (!apptraverse::example::shared_editor::PrepareEditorBitmapCache(profile, installed, result, error)) {
    std::cerr << error << '\n'; return 4;
  }
  std::cout << "EDITOR_BITMAP_CACHE E=" << APPTRAVERSE_EDITOR_EXECUTABLE_VERSION << " recipe=" << kBitmapRecipe << " controls=" << result.controls
            << " images=" << result.images << " hits=" << result.hits << " converted=" << result.converted << '\n';
}
