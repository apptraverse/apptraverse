#include <filesystem>

#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "calendar_app_graph.h"
#include "calendar_presenters.h"
#include "common/calendar_model.h"

int wmain() {
  apptraverse::EnsureCoreObjectRegistration();
  apptraverse::ui::windows::EnsureWinControlPresenterRegistration();
  apptraverse::example::calendar::RegisterCalendarModel();
  apptraverse::example::calendar::EnsureCalendarPresenterRegistration();
  std::error_code error;
  auto const output_directory = std::filesystem::current_path(error);
  if (error) {
    apptraverse::WriteFatalStderr("Could not resolve the Calendar supply output directory\n");
    return 1;
  }
  ae::RamDomainStorage backing;
  apptraverse::example::calendar::BuildCalendarSupply(backing);
  auto const constants = apptraverse::example::calendar::CollectCalendarSupplyConstantIds(backing);
  return apptraverse::WriteEmbeddedDistilledSupplyHeader(
      output_directory / "embedded_calendar_supply.h", "calendar",
      "APPTRAVERSE_EMBEDDED_CALENDAR_SUPPLY_H_",
      apptraverse::example::calendar::kCalendarRootId, {constants.begin(), constants.end()}, backing,
      apptraverse::CollectStoredObjectIds(backing)) ? 0 : 1;
}
