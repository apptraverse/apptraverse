#include <filesystem>
#include <string_view>
#include <utility>

#include "window_catalog_graph.h"
#include "window_catalog_linux_application.h"
#include "apptraverse/desktop_profile.h"
#include "apptraverse/noninteractive_crt.h"

int main(int argc, char** argv) {
  apptraverse::EnableNoninteractiveCrt();
  std::filesystem::path state_dir, local_state_dir, local_seed_dir;
  for (int i = 1; i < argc; ++i) {
    std::string_view const arg{argv[i]};
    if (arg != "--state-dir" && arg != "--local-seed-dir") {
      apptraverse::WriteFatalStderr("fatal: unknown WindowCatalog argument: ");
      apptraverse::WriteFatalStderr(argv[i]);
      apptraverse::WriteFatalStderr("\n");
      return 2;
    }
    if (i + 1 == argc || std::string_view{argv[i + 1]}.empty() ||
        std::string_view{argv[i + 1]}.starts_with("--")) {
      apptraverse::WriteFatalStderr("fatal: missing directory after ");
      apptraverse::WriteFatalStderr(argv[i]);
      apptraverse::WriteFatalStderr("\n");
      return 2;
    }
    if (arg == "--state-dir") {
      state_dir = argv[++i];
    } else {
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_BOOTSTRAP)
      apptraverse::WriteFatalStderr("fatal: --local-seed-dir requires the load-only build\n");
      return 2;
#else
      local_seed_dir = argv[++i];
#endif
    }
  }
  apptraverse::EnsureWindowCatalogGraphRegistration();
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
