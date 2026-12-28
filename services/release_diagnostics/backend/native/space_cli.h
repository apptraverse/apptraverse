#pragma once
#include "protocol.h"

namespace note {
int SpaceCli(std::string const& authority, fs::path const& profile,
             std::vector<std::string> const& args, std::string parent);
}
