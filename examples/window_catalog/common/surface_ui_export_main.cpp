#include <iostream>
#include "surface_ui_platform.h"
#include "surface_ui_session.h"
namespace demo = apptraverse::example::surface_ui;
int main(int argc, char** argv) {
  if (argc != 2 || argv[1][0] == '\0' || argv[1][0] == '-') {
    std::cerr << "Usage: " << argv[0] << " <output-directory>\n";
    return 2;
  }
  std::error_code directory_error;
  std::filesystem::create_directories(argv[1], directory_error);
  if (directory_error) {
    std::cerr << "Failed to create Surface UI supply directory: " << argv[1]
              << ": " << directory_error.message() << '\n';
    return 1;
  }
  apptraverse::EnsureCoreObjectRegistration();
  demo::EnsureSurfaceUiNativeRegistration();
  demo::EnsureSurfaceUiRegistration();
  if (!demo::ExportSurfaceSupply(argv[1], demo::SurfaceUiNativeFactories(),
#if defined(APPTRAVERSE_SURFACE_UI_V1)
                                true
#else
                                false
#endif
      )) {
    std::cerr << "Surface UI supply export failed: " << argv[1] << '\n';
    return 1;
  }
  return 0;
}
