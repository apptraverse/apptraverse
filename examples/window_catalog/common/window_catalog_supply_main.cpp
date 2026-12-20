#include <filesystem>
#include <string_view>

#include "apptraverse/noninteractive_crt.h"
#include "window_catalog_distillation.h"
#include "window_catalog_graph.h"

// This developer tool authors the platform's supply without a UI or profile.
// Shipping and load-only executables only consume the resulting header.
int main(int argc, char** argv) {
  apptraverse::EnableNoninteractiveCrt();
  if (argc != 2 || std::string_view{argv[1]}.empty() ||
      std::string_view{argv[1]}.starts_with("--")) {
    apptraverse::WriteFatalStderr(
        "usage: window_catalog_supply_exporter <output-directory>\n");
    return 2;
  }
  std::error_code error;
  auto const output_directory = std::filesystem::absolute(argv[1], error);
  if (error) {
    apptraverse::WriteFatalStderr("fatal: cannot resolve supply output directory: ");
    apptraverse::WriteFatalStderr(error.message().c_str());
    apptraverse::WriteFatalStderr("\n");
    return 1;
  }
  apptraverse::EnsureWindowCatalogGraphRegistration();
  apptraverse::DistillWindowCatalog(output_directory);
  return 0;
}
