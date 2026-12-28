#pragma once
#include "protocol.h"
#include <functional>

namespace note {
using SpaceRequest = std::function<bool(unsigned, Bytes, Bytes&)>;
int RunSpaceCommands(SpaceRequest request, std::vector<std::string> const& args);
int SpaceCli(std::string const& authority, fs::path const& profile,
             std::vector<std::string> const& args, std::string parent);
}
