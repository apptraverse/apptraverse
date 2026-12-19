#pragma once

#include <set>

#include "aether-objects/domain_storage/ram_domain_storage.h"

namespace apptraverse::example::calendar {

inline constexpr unsigned kMacCalendarStatusControl = 101;
inline constexpr unsigned kMacCalendarConnectControl = 102;
inline constexpr unsigned kMacCalendarRefreshControl = 103;
inline constexpr unsigned kMacCalendarDisconnectControl = 104;
inline constexpr unsigned kMacCalendarMeetingsControl = 105;
inline constexpr unsigned kMacCalendarClockControl = 106;
inline constexpr unsigned kMacCalendarNextMeetingControl = 107;

void BuildMacCalendarSupply(ae::RamDomainStorage& storage);

inline std::set<ae::ObjId> CollectMacCalendarSupplyConstantIds(ae::RamDomainStorage const& storage) {
  std::set<ae::ObjId> ids;
  for (auto const& [id, scope] : storage.object_scopes) {
    if (scope.is_constant) ids.insert(id);
  }
  return ids;
}

}  // namespace apptraverse::example::calendar
