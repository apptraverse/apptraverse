#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "apptraverse/distill.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/noninteractive_crt.h"

#include "minimal_app_graph.h"
#include "minimal_app_registration.h"
#include "minimal_app_window_events.h"

int main(int argc, char** argv) {
  using namespace apptraverse;
  using namespace apptraverse::example::minimal;

  if (argc != 2) {
    WriteFatalStderr("usage: apptraverse_export_minimal_distilled_graph_windows <output-header>\n");
    return 2;
  }
  RegisterMinimalApplicationTypes();

  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto application = BuildMinimalApplicationGraph(domain);
  FinalizeDistilledGraph(*application);
  SaveDistilledRoot(*application);
  if (!WriteEmbeddedDistilledSupplyHeader(
          argv[1], "minimal", "APPTRAVERSE_EMBEDDED_DISTILLED_MINIMAL_APP_SUPPLY_H_",
          MinimalApplicationRootId(), MinimalSupplyConstantIds(), storage,
          CollectStoredObjectIds(storage))) {
    WriteFatalStderr("fatal: cannot write the distilled MinimalApp supply header\n");
    return 1;
  }
  return 0;
}
