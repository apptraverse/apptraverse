#include <array>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

#include <sys/resource.h>

#include "apptraverse/managed_ipc.h"
#include "apptraverse/managed_state_tree.h"
#include "apptraverse/single_file_user_storage.h"

namespace {

bool LimitAddressSpace() {
  constexpr rlim_t kAddressSpaceLimit = 1024ULL * 1024 * 1024;
  rlimit limit{};
  rlimit core{};
  if (getrlimit(RLIMIT_CORE, &core) != 0) return false;
  core.rlim_cur = 0;
  if (setrlimit(RLIMIT_CORE, &core) != 0) return false;
  if (getrlimit(RLIMIT_AS, &limit) != 0) return false;
  if (limit.rlim_cur <= kAddressSpaceLimit) return true;
  limit.rlim_cur = kAddressSpaceLimit;
  return setrlimit(RLIMIT_AS, &limit) == 0;
}

bool ParseNumber(std::string_view value, std::uint64_t& number) {
  auto const end = value.data() + value.size();
  auto const result = std::from_chars(value.data(), end, number);
  return result.ec == std::errc{} && result.ptr == end;
}

bool ReadSnapshot(std::vector<std::uint8_t>& bytes) {
  std::array<std::uint8_t, 16384> block{};
  for (;;) {
    auto const size = std::fread(block.data(), 1, block.size(), stdin);
    if (size > apptraverse::managed::kMaxState - bytes.size()) return false;
    bytes.insert(bytes.end(), block.begin(), block.begin() + size);
    if (size < block.size()) return std::feof(stdin) && !std::ferror(stdin);
  }
}

bool Save(std::filesystem::path const& profile, std::optional<std::uint64_t> parent,
          std::uint64_t limit) {
  ae::RamDomainStorage user, local;
  std::vector<std::uint8_t> bytes;
  apptraverse::StateSnapshotInfo node{};
  if (!ReadSnapshot(bytes) || !apptraverse::managed::DeserializeStatePair(user, local, bytes) ||
      !apptraverse::SaveStateSnapshotBounded(user, local, profile, parent, limit, node)) {
    return false;
  }
  return static_cast<bool>(std::cout << "{\"id\":" << node.id << ",\"bytes\":" << node.bytes << "}\n"
                                   << std::flush);
}

bool Load(std::filesystem::path const& profile, std::uint64_t id) {
  ae::RamDomainStorage user, local;
  std::vector<std::uint8_t> bytes;
  if (!apptraverse::LoadStateSnapshot(user, local, profile, id) ||
      !apptraverse::managed::SerializeStatePair(user, local, bytes)) {
    return false;
  }
  return std::fwrite(bytes.data(), 1, bytes.size(), stdout) == bytes.size() &&
         std::fflush(stdout) == 0;
}

bool List(std::filesystem::path const& profile) {
  std::vector<apptraverse::StateSnapshotInfo> nodes;
  if (!apptraverse::ListStateSnapshots(profile, nodes)) return false;
  std::cout << '[';
  for (std::size_t index = 0; index < nodes.size(); ++index) {
    auto const& node = nodes[index];
    if (index != 0) std::cout << ',';
    std::cout << "{\"id\":" << node.id << ",\"parent\":";
    if (node.parent) std::cout << *node.parent;
    else std::cout << "null";
    std::cout << ",\"bytes\":" << node.bytes << '}';
  }
  return static_cast<bool>(std::cout << "]\n" << std::flush);
}

int Usage() {
  std::cerr << "usage: managed_state_tree save PROFILE PARENT MAX_BYTES | "
               "load PROFILE ID | list PROFILE\n";
  return 2;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return Usage();
  if (!LimitAddressSpace()) {
    std::cerr << "Could not bound state tree helper memory\n";
    return 1;
  }
  std::string_view const operation{argv[1]};
  std::filesystem::path const profile{argv[2]};
  if (profile.empty()) return Usage();

  bool success = false;
  if (operation == "save" && argc == 5) {
    std::optional<std::uint64_t> parent;
    std::string_view const parent_argument{argv[3]};
    if (parent_argument != "-") {
      std::uint64_t value = 0;
      if (!ParseNumber(parent_argument, value)) return Usage();
      parent = value;
    }
    std::uint64_t limit = 0;
    if (!ParseNumber(argv[4], limit)) return Usage();
    success = Save(profile, parent, limit);
  } else if (operation == "load" && argc == 4) {
    std::uint64_t id = 0;
    if (!ParseNumber(argv[3], id)) return Usage();
    success = Load(profile, id);
  } else if (operation == "list" && argc == 3) {
    success = List(profile);
  } else {
    return Usage();
  }
  if (!success) {
    std::cerr << "Could not " << operation << " the managed state tree\n";
    return 1;
  }
  return 0;
}
