#pragma once

#include <filesystem>

#include "aether-objects/domain_storage/ram_domain_storage.h"

namespace apptraverse::example::calendar {

void BuildCalendarSupply(ae::RamDomainStorage& storage);
bool WriteCalendarSupply(std::filesystem::path const& output_directory);

}  // namespace apptraverse::example::calendar
