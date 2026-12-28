#pragma once
#include "protocol.h"
#include <functional>
namespace note {
using DistributionCall = std::function<bool(unsigned, Writer)>;
int DistributionCli(std::string const& command, std::vector<std::string> const& arguments,
    std::function<Writer()> const& authenticated, DistributionCall const&, Bytes const& response);
int DiscoverDistributionServices(std::string const& uid, fs::path const& profile, std::string const& kind,
                                 std::string registration_parent);
}
