#include <filesystem>
#include <iostream>

#include "apptraverse/distilled_domain_export.h"
#include "runtime_ui_supply.h"
#include "runtime_ui_windows_factories.h"

int main(int argc, char** argv) {
  namespace demo = apptraverse::example::runtime_ui;
  if (argc != 2 || argv[1][0] == '\0') {
    std::cerr << "Usage: " << argv[0] << " <output-directory>\n";
    return 2;
  }

  std::filesystem::path const directory = argv[1];
  std::error_code error;
  std::filesystem::create_directories(directory, error);
  if (error) {
    std::cerr << "Could not create the Runtime UI supply directory " << directory
              << " (" << error.message() << ")\n";
    return 1;
  }

  demo::EnsureWindowsRuntimeUiRegistration();
  ae::RamDomainStorage backing;
  demo::MakeRuntimeUiSupply(backing, demo::kDynamicRuntimeUi, demo::WindowsRuntimeUiFactories());
  auto const constants = demo::RuntimeUiSupplyConstants(backing);
  if (!apptraverse::WriteEmbeddedDistilledSupplyHeader(
          directory / "embedded_distilled_runtime_ui_supply.h", "runtime_ui",
          "APPTRAVERSE_EMBEDDED_RUNTIME_UI_SUPPLY_H_", demo::RuntimeApplicationId(),
          {constants.begin(), constants.end()}, backing, apptraverse::CollectStoredObjectIds(backing))) {
    std::cerr << "Could not export the Runtime UI supply to " << directory << '\n';
    return 1;
  }
  return 0;
}
