#include "counter.h"

#include "apptraverse/distill.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"

int main(int argc, char** argv) {
  using namespace apptraverse;
  using namespace guest_counter;
  if (argc != 2) return 2;
  RegisterModel();
  ui::windows::EnsureWinControlPresenterRegistration();
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto application = BuildGraph(domain);
  FinalizeDistilledGraph(*application);
  SaveDistilledRoot(*application);
  return WriteEmbeddedDistilledSupplyHeader(
      argv[1], "guest_counter", "GUEST_COUNTER_SUPPLY_H_", application.id(),
      {ae::ObjId{kChangePrefab}, ae::ObjId{kAttachPrefab}, ae::ObjId{kJoinPrefab},
       ae::ObjId{kLeavePrefab}, ae::ObjId{kStatusPrefab}}, storage,
       CollectStoredObjectIds(storage)) ? 0 : 1;
}
