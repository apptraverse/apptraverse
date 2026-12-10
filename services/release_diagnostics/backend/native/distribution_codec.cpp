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
}
