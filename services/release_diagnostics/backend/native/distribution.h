#pragma once
#include "editor_access.h"

namespace note {
// Upload descriptors contain paths and lengths, never checksums/signatures.
struct DistributionFile { std::string path; std::uint64_t size{}; };
bool DistributionPath(std::string const&);
Bytes EncodeDistributionFiles(std::vector<DistributionFile> const&);
bool DecodeDistributionFiles(Bytes const&, std::vector<DistributionFile>&);
struct DistributionProvision { std::string creator; fs::path store; };
bool ReadDistributionProvisioning(fs::path const&, std::map<std::string, DistributionProvision>&, std::string& error);
bool DistributionWorkspaceMatches(fs::path const& authority, std::string const& app,
                                  std::string const& expected_creator);
bool IsDistributionCommand(unsigned);
EditorAccountResult HandleDistributionCommand(unsigned, std::string const& app,
    std::string const& email, std::string const& uid, std::string const& role,
    Reader&, fs::path const& provisioned_app_store);
}
