#pragma once
#include "protocol.h"

namespace note {
// Upload descriptors contain paths and lengths, never checksums/signatures.
struct DistributionFile { std::string path; std::uint64_t size{}; };
bool DistributionPath(std::string const&);
Bytes EncodeDistributionFiles(std::vector<DistributionFile> const&);
bool DecodeDistributionFiles(Bytes const&, std::vector<DistributionFile>&);
}
