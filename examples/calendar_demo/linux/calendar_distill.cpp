#include <filesystem>

#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "calendar_app_graph.h"
#include "calendar_presenters.h"
#include "common/calendar_model.h"

int main() {
  using namespace apptraverse;
  using namespace apptraverse::example::calendar;
  EnsureCoreObjectRegistration();
  ui::linux::EnsureLinuxUiPresenterRegistration();
  RegisterCalendarModel();
  EnsureCalendarPresenterRegistration();

  std::error_code error;
  auto const output_directory = std::filesystem::current_path(error);
  if (error) {
    WriteFatalStderr("Could not resolve the Calendar supply output directory\n");
    return 1;
  }
  ae::RamDomainStorage backing;
  BuildCalendarSupply(backing);
  auto const constants = CollectCalendarSupplyConstantIds(backing);
  return WriteEmbeddedDistilledSupplyHeader(output_directory / "embedded_calendar_supply.h",
      "calendar", "APPTRAVERSE_EMBEDDED_CALENDAR_SUPPLY_H_", kCalendarRootId,
      {constants.begin(), constants.end()}, backing, CollectStoredObjectIds(backing)) ? 0 : 1;
}
