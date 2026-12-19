#pragma once

#include <set>

#include "aether-objects/domain_storage/ram_domain_storage.h"

namespace apptraverse::example::calendar {

void BuildCalendarSupply(ae::RamDomainStorage& storage);

inline std::set<ae::ObjId> CollectCalendarSupplyConstantIds(ae::RamDomainStorage const& storage) {
  std::set<ae::ObjId> ids;
  for (auto const& [id, scope] : storage.object_scopes) {
    if (scope.is_constant) ids.insert(id);
  }
  return ids;
}

}  // namespace apptraverse::example::calendar
