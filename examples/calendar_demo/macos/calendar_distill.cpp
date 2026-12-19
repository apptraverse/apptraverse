#include <filesystem>

#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/noninteractive_crt.h"
#include "calendar_app_graph.h"
#include "calendar_presenters.h"

int main(int argc, char** argv) {
  if (argc != 2) {
    apptraverse::WriteFatalStderr("Calendar supply exporter requires an output header path\n");
    return 2;
  }

  using namespace apptraverse::example::calendar;
  RegisterMacCalendar();
  ae::RamDomainStorage backing;
  BuildMacCalendarSupply(backing);
  auto const constants = CollectMacCalendarSupplyConstantIds(backing);
  return apptraverse::WriteEmbeddedDistilledSupplyHeader(
      std::filesystem::path{argv[1]}, "calendar",
      "APPTRAVERSE_EMBEDDED_CALENDAR_MACOS_SUPPLY_H_",
      kCalendarRootId, {constants.begin(), constants.end()}, backing,
      apptraverse::CollectStoredObjectIds(backing)) ? 0 : 1;
}
