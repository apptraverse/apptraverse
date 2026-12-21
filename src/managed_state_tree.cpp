#include "apptraverse/managed_state_tree.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include "apptraverse/managed_ipc.h"
#include "apptraverse/single_file_user_storage.h"

namespace apptraverse::managed {
namespace {

constexpr std::array<std::uint8_t, 4> kMagic{'A', 'T', 'S', 1};
constexpr std::size_t kHeaderSize = kMagic.size() + 2 * sizeof(std::uint32_t);

void AppendSize(std::vector<std::uint8_t>& bytes, std::size_t size) {
  for (unsigned shift = 0; shift < 32; shift += 8) {
    bytes.push_back(static_cast<std::uint8_t>(size >> shift));
  }
}

std::uint32_t ReadSize(std::uint8_t const* bytes) {
  return std::uint32_t{bytes[0]} | (std::uint32_t{bytes[1]} << 8) |
         (std::uint32_t{bytes[2]} << 16) | (std::uint32_t{bytes[3]} << 24);
}

}  // namespace

bool SerializeStatePair(ae::RamDomainStorage const& user, ae::RamDomainStorage const& local,
                        std::vector<std::uint8_t>& bytes) {
  std::vector<std::uint8_t> user_bytes, local_bytes;
  if (!SerializeUserStorage(user, user_bytes) || user_bytes.empty() ||
      user_bytes.size() > kMaxState - kHeaderSize ||
      !SerializeUserStorage(local, local_bytes) || local_bytes.empty() ||
      local_bytes.size() > kMaxState - kHeaderSize - user_bytes.size()) {
    return false;
  }
  std::vector<std::uint8_t> encoded;
  encoded.reserve(kHeaderSize + user_bytes.size() + local_bytes.size());
  encoded.insert(encoded.end(), kMagic.begin(), kMagic.end());
  AppendSize(encoded, user_bytes.size());
  AppendSize(encoded, local_bytes.size());
  encoded.insert(encoded.end(), user_bytes.begin(), user_bytes.end());
  encoded.insert(encoded.end(), local_bytes.begin(), local_bytes.end());
  bytes = std::move(encoded);
  return true;
}

bool DeserializeStatePair(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                          std::vector<std::uint8_t> const& bytes) {
  if (&user == &local || bytes.size() < kHeaderSize || bytes.size() > kMaxState ||
      !std::equal(kMagic.begin(), kMagic.end(), bytes.begin())) {
    return false;
  }
  auto const user_size = ReadSize(bytes.data() + kMagic.size());
  auto const local_size = ReadSize(bytes.data() + kMagic.size() + sizeof(std::uint32_t));
  auto const payload_size = bytes.size() - kHeaderSize;
  if (user_size == 0 || local_size == 0 || user_size > payload_size ||
      local_size != payload_size - user_size) {
    return false;
  }

  auto const user_begin = bytes.begin() + kHeaderSize;
  auto const local_begin = user_begin + user_size;
  ae::RamDomainStorage decoded_user, decoded_local;
  if (!DeserializeUserStorage(decoded_user, {user_begin, local_begin}) ||
      !DeserializeUserStorage(decoded_local, {local_begin, bytes.end()})) {
    return false;
  }
  user.state = std::move(decoded_user.state);
  user.object_scopes = std::move(decoded_user.object_scopes);
  local.state = std::move(decoded_local.state);
  local.object_scopes = std::move(decoded_local.object_scopes);
  return true;
}

}  // namespace apptraverse::managed
