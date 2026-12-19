#include <filesystem>
#include <cstdio>
#include "window_catalog_graph.h"
#include "window_catalog_distillation.h"

int main(int argc, char** argv) {
  if (argc != 2) {
    std::fputs("Usage: export_window_catalog <output-directory>\n", stderr);
    return 2;
  }
  apptraverse::EnsureWindowCatalogGraphRegistration();
  apptraverse::DistillWindowCatalog(std::filesystem::absolute(argv[1]));
  return 0;
}
