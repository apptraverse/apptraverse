#pragma once
#include "protocol.h"

namespace note {
// Upload descriptors contain paths and lengths, never checksums/signatures.
struct DistributionFile { std::string path; std::uint64_t size{}; };
bool DistributionPath(std::string const&);
Bytes EncodeDistributionFiles(std::vector<DistributionFile> const&);
bool DecodeDistributionFiles(Bytes const&, std::vector<DistributionFile>&);

inline constexpr std::uint64_t managed_upload_limit = 512ULL * 1024 * 1024;
struct ManagedUpload { std::uint64_t size{}; std::string digest, beta_check; };
bool ManagedReleaseId(std::string_view);
Bytes EncodeManagedUpload(ManagedUpload const&);
bool DecodeManagedUpload(Bytes const&, ManagedUpload&);

struct DistributionService { std::string kind, uid; };
bool DistributionUid(std::string_view);
bool SpaceId(std::string_view);
bool SpaceDigest(std::string_view);
inline constexpr std::uint64_t space_artifact_limit = 128ULL * 1024 * 1024;
inline constexpr std::uint64_t space_page_size = 64;
Bytes EncodeDistributionServices(std::vector<DistributionService> const&);
bool DecodeDistributionServices(Bytes const&, std::vector<DistributionService>&);
}
