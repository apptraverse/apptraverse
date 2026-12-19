#include <filesystem>
#include <string_view>
#include <utility>

#include "window_catalog_graph.h"
#include "window_catalog_linux_application.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/noninteractive_crt.h"
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
#include "window_catalog_distillation.h"
#endif

int main(int argc, char** argv) {
  apptraverse::EnableNoninteractiveCrt();
  apptraverse::EnsureWindowCatalogGraphRegistration();
  std::filesystem::path state_dir, local_state_dir, local_seed_dir;
  for (int i = 1; i < argc; ++i) {
    std::string_view arg{argv[i]};
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
    // Supply preparation uses this Debug application without starting GTK.
    if (arg == "--distill-only" && i + 1 < argc) {
      apptraverse::DistillWindowCatalog(std::filesystem::absolute(argv[++i]));
      return 0;
    }
#endif
    if (arg == "--local-seed-dir" && i + 1 < argc) local_seed_dir = argv[++i];
    if (arg == "--state-dir" && i + 1 < argc) {
      state_dir = argv[++i];
    }
  }
  if (state_dir.empty()) {
    auto profile = apptraverse::ResolveDesktopProfile("WindowCatalog");
    if (!profile) {
      apptraverse::WriteFatalStderr("fatal: cannot resolve WindowCatalog profile\n");
      return 1;
    }
    state_dir = std::move(profile->user);
    local_state_dir = std::move(profile->local);
  }
  apptraverse::WindowCatalogLinuxApplication application{std::move(state_dir)};
  application.session().local_state_dir = std::move(local_state_dir);
  application.session().local_seed_dir = std::move(local_seed_dir);
  return application.Run(application.MakeHostCallbacks());
}
