#include <filesystem>
#include <set>
#include <vector>

#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/noninteractive_crt.h"
#include "windows_controls.h"

int main(int argc, char** argv) {
  if (argc != 2) {
    apptraverse::WriteFatalStderr("Usage: termemo_distill <header-path>\n");
    return 2;
  }
  using namespace apptraverse::example::termemo;
  RegisterWindowsCatalogTypes();
  ae::RamDomainStorage backing;
  BuildWindowsCatalogSupply(backing);
  std::vector<ae::ObjId> constants;
  for (auto const& [id, scope] : backing.object_scopes) {
    if (scope.is_constant) constants.push_back(id);
  }
  auto const present = apptraverse::CollectStoredObjectIds(backing);
  return apptraverse::WriteEmbeddedDistilledSupplyHeader(
      std::filesystem::path{argv[1]}, "termemo", "APPTRAVERSE_TERMEMO_SUPPLY_H_",
      kWindowsCatalogRootId, constants, backing, present) ? 0 : 1;
}
