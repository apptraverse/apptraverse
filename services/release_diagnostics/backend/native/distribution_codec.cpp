#include "distribution.h"
#include <algorithm>
#include <set>
namespace note {
namespace { constexpr std::uint64_t kTotalLimit = 2ULL * 1024 * 1024 * 1024; }
bool DistributionPath(std::string const& path) {
  if (path == "catalog.bin") return true;
  if (path.size() > 256 || (!path.starts_with("images/") && !path.starts_with("fixtures/"))) return false;
  std::size_t begin = 0;
  while (begin < path.size()) {
    auto end = path.find('/', begin);
    if (end == path.npos) end = path.size();
    auto part = std::string_view{path}.substr(begin, end - begin);
    if (part.empty() || part.front() == '.' || !std::all_of(part.begin(), part.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
    })) return false;
    if (end == path.size()) return true;
    begin = end + 1;
  }
  return false;
}
Bytes EncodeDistributionFiles(std::vector<DistributionFile> const& files) {
  Writer out; out.Number(1); out.Number(files.size());
  for (auto const& file : files) { out.Text(file.path); out.Number(file.size); }
  return std::move(out.bytes);
}
bool DecodeDistributionFiles(Bytes const& bytes, std::vector<DistributionFile>& files) {
  if (bytes.size() > artifact_chunk) return false;
  Reader in{bytes}; auto schema = in.Number(), count = in.Number();
  if (schema != 1 || !count || count > 512) return false;
  std::set<std::string> paths; std::uint64_t total = 0;
  std::vector<DistributionFile> parsed;
  for (std::uint64_t n = 0; n < count; ++n) {
    DistributionFile file{in.Text(256), in.Number()};
    if (!DistributionPath(file.path) || !paths.insert(file.path).second || !file.size ||
        file.size > update_lab::kMaxBlobSize || file.size > kTotalLimit - total) return false;
    total += file.size; parsed.push_back(std::move(file));
  }
  if (!in.Done() || !paths.count("catalog.bin")) return false;
  files = std::move(parsed); return true;
}

bool ManagedReleaseId(std::string_view name) {
  auto alpha = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); };
  return !name.empty() && name.size() <= 64 && alpha(name.front()) && name.back() != '.' &&
      std::all_of(name.begin(), name.end(), [&](char c) { return alpha(c) || c == '.' || c == '_' || c == '-'; });
}

Bytes EncodeManagedUpload(ManagedUpload const& upload) {
  Writer out;
  out.Number(upload.size);
  out.Text(upload.digest);
  out.Text(upload.beta_check);
  return std::move(out.bytes);
}

bool DecodeManagedUpload(Bytes const& bytes, ManagedUpload& upload) {
  Reader in{bytes};
  ManagedUpload value{in.Number(), in.Text(64), in.Text(64)};
  if (!in.Done() || !value.size || value.size > managed_upload_limit || value.digest.size() != 64 ||
      (!value.beta_check.empty() && !ManagedReleaseId(value.beta_check)) ||
      !std::all_of(value.digest.begin(), value.digest.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
      })) return false;
  upload = std::move(value);
  return true;
}

bool DistributionUid(std::string_view uid) {
  if (uid.size() != 36 || uid == "00000000-0000-0000-0000-000000000000") return false;
  for (std::size_t position = 0; position < uid.size(); ++position) {
    char const c = uid[position];
    bool const separator = position == 8 || position == 13 || position == 18 || position == 23;
    if (separator ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}

bool SpaceId(std::string_view id) {
  return id.size() > 37 && id[36] == '/' && DistributionUid(id.substr(0, 36)) &&
      Identifier(id.substr(37));
}

bool SpaceDigest(std::string_view value) {
  return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == value.npos;
}

Bytes EncodeDistributionServices(std::vector<DistributionService> const& services) {
  Writer out;
  out.Number(1);
  out.Number(services.size());
  for (auto const& service : services) {
    out.Text(service.kind);
    out.Text(service.uid);
  }
  return std::move(out.bytes);
}

bool DecodeDistributionServices(Bytes const& bytes, std::vector<DistributionService>& services) {
  Reader in{bytes};
  auto const version = in.Number(), count = in.Number();
  if (version != 1 || count > 16) return false;
  std::vector<DistributionService> parsed;
  std::set<std::pair<std::string, std::string>> endpoints;
  for (std::uint64_t index = 0; index < count; ++index) {
    DistributionService service{in.Text(64), in.Text(36)};
    if (!Identifier(service.kind) || !DistributionUid(service.uid) || !endpoints.emplace(service.kind, service.uid).second) return false;
    parsed.push_back(std::move(service));
  }
  if (!in.Done()) return false;
  services = std::move(parsed);
  return true;
}
}
