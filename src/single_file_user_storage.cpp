#include "apptraverse/single_file_user_storage.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <io.h>
#  include <windows.h>
#elif !defined(__EMSCRIPTEN__)
#  include <fcntl.h>
#  include <unistd.h>
#endif
#include "aether-miscpp/serialization/binary_archive.h"
#include "object_storage_compression.h"
#include "object_storage_config.h"
#include "user_snapshot_delta.h"

namespace apptraverse {
namespace {
using Scopes = std::map<ae::ObjId, std::array<std::uint32_t, 3>>;
using ae::Error;
using ae::Ok;
using namespace ae::seri;
using storage_compression::Input;
using storage_compression::Output;
constexpr std::size_t kBlockSize = 16 * 1024;
using storage_compression::kCompressSnapshots;
using user_snapshot_internal::ApplyDelta;
using user_snapshot_internal::BuildDelta;
using user_snapshot_internal::Delta;

template <class Archive, class Finish>
bool ReadArchive(ae::RamDomainStorage& storage, Archive& archive, Finish finish) {
  ae::RamDomainStorage::ObjClassData loaded;
  Scopes scopes;
  if (archive.Load(loaded).IsErr() || archive.Load(scopes).IsErr() || !finish())
    return false;
  std::map<ae::ObjId, ae::ObjectScope> metadata;
  for (auto const& [id, fields] : scopes) {
    metadata.emplace(id, ae::ObjectScope{ae::ObjId{fields[0]},
                                         ae::ObjId{fields[1]}, fields[2] != 0});
  }
  storage.state = std::move(loaded);
  storage.object_scopes = std::move(metadata);
  return true;
}

template <class Archive>
bool WriteArchive(ae::RamDomainStorage const& storage, Archive& archive) {
  Scopes scopes;
  for (auto const& [id, scope] : storage.object_scopes) {
    scopes.emplace(id, std::array<std::uint32_t, 3>{
                           scope.root_id.id(), scope.parent_root_id.id(),
                           scope.is_constant ? 1U : 0U});
  }
  return archive.Save(storage.state).IsOk() && archive.Save(scopes).IsOk();
}

// Supplies the same archive bytes as BinaryVectorBuffer, incrementally. Each
// compressed block starts with its uncompressed and compressed lengths.
template <class ReadBytes, class WriteBytes>
class SnapshotBuffer {
 public:
  SnapshotBuffer(ReadBytes read, WriteBytes write)
      : read_(std::move(read)), write_(std::move(write)) {}

  SeriResult Read(SizeReadTag tag) {
    std::uint32_t size{};
    TRY_RESULT(Read(DataReadTag{&size, sizeof(size)}));
    tag.size = size;
    return Ok{good};
  }

  SeriResult Read(DataReadTag tag) {
    auto remaining = Output{static_cast<std::uint8_t*>(tag.data), tag.size};
    if constexpr (!kCompressSnapshots) {
      if (!remaining.empty() && !read_(remaining)) return Error{read_eof};
      return Ok{good};
    }
    while (!remaining.empty()) {
      if (position_ == size_ && !ReadBlock()) return Error{read_eof};
      auto const count = std::min(remaining.size(), size_ - position_);
      std::memcpy(remaining.data(), block_.data() + position_, count);
      position_ += count;
      remaining = remaining.subspan(count);
    }
    return Ok{good};
  }

  SeriResult Write(SizeWriteTag tag) {
    auto const size = static_cast<std::uint32_t>(tag.size);
    return Write(DataWriteTag{&size, sizeof(size)});
  }

  SeriResult Write(DataWriteTag tag) {
    auto remaining = Input{static_cast<std::uint8_t const*>(tag.data), tag.size};
    if constexpr (!kCompressSnapshots) {
      if (!remaining.empty() && !write_(remaining)) return Error{write_eof};
      return Ok{good};
    }
    while (!remaining.empty()) {
      auto const count = std::min(remaining.size(), block_.size() - size_);
      std::memcpy(block_.data() + size_, remaining.data(), count);
      size_ += count;
      remaining = remaining.subspan(count);
      if (size_ == block_.size() && !WriteBlock()) return Error{write_eof};
    }
    return Ok{good};
  }

  bool FinishWriting() { return size_ == 0 || WriteBlock(); }
  bool FinishReading() const { return position_ == size_; }

 private:
  bool WriteBlock() {
    auto const raw = Input{block_}.first(size_);
    if (!storage_compression::CompressPersistence(raw, packed_)) return false;
    auto const stored = packed_.size();
    if (stored == 0 || stored > UINT16_MAX) return false;
    lengths_ = {static_cast<std::uint8_t>(size_), static_cast<std::uint8_t>(size_ >> 8),
                static_cast<std::uint8_t>(stored), static_cast<std::uint8_t>(stored >> 8)};
    size_ = 0;
    return write_(lengths_) && write_(packed_);
  }

  bool ReadBlock() {
    if (!read_(lengths_)) return false;
    auto const expanded = std::size_t{lengths_[0]} + (std::size_t{lengths_[1]} << 8);
    auto const stored = std::size_t{lengths_[2]} + (std::size_t{lengths_[3]} << 8);
    if (stored == 0 || expanded == 0 || expanded > block_.size()) return false;
    size_ = expanded;
    position_ = 0;
    auto const output = Output{block_}.first(size_);
    packed_.resize(stored);
    return read_(packed_) && storage_compression::ExpandPersistence(packed_, output);
  }

  ReadBytes read_;
  WriteBytes write_;
  std::vector<std::uint8_t> block_ = std::vector<std::uint8_t>(kCompressSnapshots ? kBlockSize : 0);
  std::array<std::uint8_t, 4> lengths_{};
  std::vector<std::uint8_t> packed_;
  std::size_t size_{};
  std::size_t position_{};
};

template <class Sink>
bool WriteSnapshot(ae::RamDomainStorage const& storage, Sink sink) {
  BinaryArchive archive{SnapshotBuffer{[](Output) { return false; }, sink}};
  return WriteArchive(storage, archive) &&
         archive.buffer().FinishWriting();
}

template <class Source, class AtEnd>
bool ReadSnapshot(ae::RamDomainStorage& storage, Source source, AtEnd at_end) {
  BinaryArchive archive{SnapshotBuffer{source, [](Input) { return false; }}};
  return ReadArchive(storage, archive, [&] {
    return archive.buffer().FinishReading() && at_end();
  });
}

bool ReadFrom(std::istream& input, Output bytes) {
  return static_cast<bool>(input.read(reinterpret_cast<char*>(bytes.data()),
                                     bytes.size()));
}

bool AtEndOf(std::istream& input) {
  return input.peek() == std::char_traits<char>::eof() && !input.bad();
}

std::FILE* OpenPendingSnapshot(std::filesystem::path const& file) {
#ifdef _MSC_VER
  std::FILE* stream = nullptr;
  return _wfopen_s(&stream, file.c_str(), L"wb") == 0 ? stream : nullptr;
#elif defined(_WIN32)
  return _wfopen(file.c_str(), L"wb");
#else
  return std::fopen(file.c_str(), "wb");
#endif
}

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
bool SyncDirectory(std::filesystem::path const& directory) {
  auto const fd = ::open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (fd == -1) return false;
  int synced;
  do {
    synced = ::fsync(fd);
  } while (synced == -1 && errno == EINTR);
  auto const closed = ::close(fd);
  return synced == 0 && closed == 0;
}
#endif

bool PrepareSnapshotDirectory(std::filesystem::path const& directory) {
  std::error_code ec;
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
  if (std::filesystem::is_directory(directory, ec)) return true;
  if (ec && ec != std::errc::no_such_file_or_directory) return false;
  auto const parent = directory.has_parent_path() ? directory.parent_path()
                                                  : std::filesystem::path{"."};
  if (parent == directory || !PrepareSnapshotDirectory(parent)) return false;
  // Make new directory entries durable before committing a file inside them.
  std::filesystem::create_directory(directory, ec);
  return !ec && SyncDirectory(parent);
#else
  std::filesystem::create_directories(directory, ec);
  return !ec;
#endif
}

bool SyncSnapshotFile(std::FILE* stream) {
#ifdef _WIN32
  auto const handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stream)));
  return handle != INVALID_HANDLE_VALUE && FlushFileBuffers(handle) != 0;
#elif defined(__EMSCRIPTEN__)
  // The browser host owns the virtual filesystem's persistence operation.
  (void)stream;
  return true;
#else
  auto const fd = ::fileno(stream);
  int synced;
  do {
#  ifdef __APPLE__
    synced = ::fcntl(fd, F_FULLFSYNC, 0);
#  else
    synced = ::fsync(fd);
#  endif
  } while (synced == -1 && errno == EINTR);
  return synced == 0;
#endif
}

template <class WriteState>
bool WriteStateFile(std::filesystem::path const& file, WriteState write_state) {
  auto const directory = file.has_parent_path() ? file.parent_path()
                                                : std::filesystem::path{"."};
  if (!PrepareSnapshotDirectory(directory)) return false;
  auto pending = file;
  pending += ".pending";
  auto const close_on_failure = [](std::FILE* stream) { std::fclose(stream); };
  std::unique_ptr<std::FILE, decltype(close_on_failure)> output{
      OpenPendingSnapshot(pending), close_on_failure};
  if (!output || !write_state([&](Input bytes) {
        return std::fwrite(bytes.data(), 1, bytes.size(), output.get()) == bytes.size();
      }) || std::fflush(output.get()) != 0 || !SyncSnapshotFile(output.get())) {
    return false;
  }
  // Readers only see committed files.
#ifdef _WIN32
  if (std::fclose(output.release()) != 0) return false;
  return MoveFileExW(pending.c_str(), file.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  std::error_code ec;
  std::filesystem::rename(pending, file, ec);
  if (ec) return false;
#  ifndef __EMSCRIPTEN__
  if (!SyncDirectory(directory)) return false;
#  endif
#  ifdef __APPLE__
  // Flush the device again after the directory entry was synchronized.
  if (!SyncSnapshotFile(output.get())) return false;
#  endif
  return std::fclose(output.release()) == 0;
#endif
}

std::filesystem::path SnapshotPath(std::filesystem::path const& profile,
                                   std::uint64_t generation) {
  return profile / ("user" + std::to_string(generation) + ".bin");
}

std::optional<std::uint64_t> ParseSnapshotId(std::filesystem::path const& path,
                                             std::u8string_view prefix) {
  constexpr std::u8string_view suffix = u8".bin";
  auto const name = path.filename().generic_u8string();
  if (!name.starts_with(prefix) || !name.ends_with(suffix) ||
      name.size() <= prefix.size() + suffix.size())
    return std::nullopt;
  auto const digits = std::u8string_view{name}.substr(
      prefix.size(), name.size() - prefix.size() - suffix.size());
  if (digits.size() > 1 && digits.front() == u8'0') return std::nullopt;
  std::uint64_t generation = 0;
  for (auto digit : digits) {
    if (digit < u8'0' || digit > u8'9') return std::nullopt;
    auto const value = static_cast<std::uint64_t>(digit - u8'0');
    if (generation > (std::numeric_limits<std::uint64_t>::max() - value) / 10)
      return std::nullopt;
    generation = generation * 10 + value;
  }
  return generation;
}

bool FindSnapshotIds(std::filesystem::path const& directory,
                     std::u8string_view prefix, std::vector<std::uint64_t>& ids) {
  std::error_code ec;
  std::filesystem::directory_iterator entries{directory, ec};
  if (ec == std::errc::no_such_file_or_directory) return true;
  for (; !ec && entries != std::filesystem::directory_iterator{}; entries.increment(ec)) {
    if (auto const id = ParseSnapshotId(entries->path(), prefix)) ids.push_back(*id);
  }
  return !ec;
}

bool FindLatestSnapshot(std::filesystem::path const& directory,
                        std::u8string_view prefix, std::optional<std::uint64_t>& latest) {
  std::vector<std::uint64_t> ids;
  if (!FindSnapshotIds(directory, prefix, ids)) return false;
  if (!ids.empty()) latest = *std::max_element(ids.begin(), ids.end());
  return true;
}

template <class ReadRecord>
bool ReadStateRecord(std::filesystem::path const& file, bool complete, ReadRecord read) {
  std::ifstream input{file, std::ios::binary};
  if (!input) return false;
  BinaryArchive archive{SnapshotBuffer{[&](Output bytes) {
    return ReadFrom(input, bytes);
  }, [](Input) { return false; }}};
  return read(archive) && (!complete || (archive.buffer().FinishReading() && AtEndOf(input)));
}

template <class Sink, class... Records>
bool EncodeStateRecord(Sink sink, Records const&... records) {
  BinaryArchive archive{SnapshotBuffer{[](Output) { return false; }, sink}};
  return (archive.Save(records).IsOk() && ...) && archive.buffer().FinishWriting();
}

template <class... Records>
bool WriteStateRecord(std::filesystem::path const& file, Records const&... records) {
  return WriteStateFile(file, [&](auto sink) { return EncodeStateRecord(sink, records...); });
}

bool ReadDeltaFile(std::filesystem::path const& file, Delta& delta) {
  return ReadStateRecord(file, true, [&](auto& archive) { return archive.Load(delta).IsOk(); });
}

// Open the selected generation first, then follow its predecessors. Applying
// the overrides in reverse read order gives the newest record precedence.
bool ReadSnapshotChain(ae::RamDomainStorage& storage,
                       std::filesystem::path const& profile, std::uint64_t generation) {
  std::vector<Delta> deltas;
  for (; generation > 0; --generation) {
    if (!ReadDeltaFile(SnapshotPath(profile, generation), deltas.emplace_back()))
      return false;
  }
  std::ifstream full{SnapshotPath(profile, 0), std::ios::binary};
  if (!full || !ReadSnapshot(storage, [&](Output bytes) { return ReadFrom(full, bytes); },
                            [&] { return AtEndOf(full); })) return false;
  for (auto delta = deltas.rbegin(); delta != deltas.rend(); ++delta) {
    if (!ApplyDelta(*delta, storage)) return false;
  }
  return true;
}

bool SameState(ae::RamDomainStorage const& lhs, ae::RamDomainStorage const& rhs) {
  return lhs.state == rhs.state && lhs.object_scopes == rhs.object_scopes;
}

std::filesystem::path TreeDirectory(std::filesystem::path const& profile) {
  return profile / "local" / "snapshots";
}

std::filesystem::path TreeNodePath(std::filesystem::path const& directory, std::uint64_t id) {
  return directory / ("snapshot" + std::to_string(id) + ".bin");
}

struct TreeNode {
  std::optional<std::uint64_t> parent;
  Delta user;
  Delta local;
};

bool ValidParent(std::uint64_t id, std::optional<std::uint64_t> parent) {
  return parent ? *parent < id : id == 0;
}

bool ReadTreeBranch(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                    std::filesystem::path const& directory, std::optional<std::uint64_t> id) {
  std::vector<TreeNode> branch;
  while (id) {
    auto& node = branch.emplace_back();
    if (!ReadStateRecord(TreeNodePath(directory, *id), true, [&](auto& archive) {
          return archive.Load(node.parent).IsOk() && archive.Load(node.user).IsOk() &&
                 archive.Load(node.local).IsOk();
        }) || !ValidParent(*id, node.parent)) return false;
    id = node.parent;
  }
  for (auto it = branch.rbegin(); it != branch.rend(); ++it) {
    if (!ApplyDelta(it->user, user) || !ApplyDelta(it->local, local)) return false;
  }
  return true;
}

bool SaveTreeNode(ae::RamDomainStorage const& user, ae::RamDomainStorage const& local,
                  std::filesystem::path const& profile, std::optional<std::uint64_t> parent,
                  std::optional<std::uint64_t> maximum_bytes, StateSnapshotInfo& snapshot) {
  auto const directory = TreeDirectory(profile);
  std::optional<std::uint64_t> latest;
  if (!FindLatestSnapshot(directory, u8"snapshot", latest) ||
      latest.has_value() != parent.has_value() ||
      latest == std::numeric_limits<std::uint64_t>::max()) return false;
  auto const next = latest ? *latest + 1 : 0;
  ae::RamDomainStorage previous_user, previous_local;
  if (!ValidParent(next, parent) || !ReadTreeBranch(previous_user, previous_local, directory, parent))
    return false;

  auto const user_delta = BuildDelta(previous_user, user);
  auto const local_delta = BuildDelta(previous_local, local);
  auto const path = TreeNodePath(directory, next);
  std::uint64_t bytes = 0;
  if (maximum_bytes) {
    // Detached from the filesystem until the exact compressed size is known.
    std::vector<std::uint8_t> encoded;
    if (!EncodeStateRecord([&](Input block) {
          if (block.size() > *maximum_bytes - encoded.size()) return false;
          encoded.insert(encoded.end(), block.begin(), block.end());
          return true;
        }, parent, user_delta, local_delta) ||
        !WriteStateFile(path, [&](auto sink) { return sink(encoded); })) {
      return false;
    }
    bytes = encoded.size();
  } else if (!WriteStateRecord(path, parent, user_delta, local_delta)) {
    return false;
  }
  snapshot = {next, parent, bytes};
  return true;
}
}  // namespace

bool SerializeNativeStorage(ae::RamDomainStorage const& storage,
                            std::vector<std::uint8_t>& bytes) {
  std::vector<std::uint8_t> encoded;
  BinaryArchive archive{BinaryVectorBuffer{encoded}};
  if (!WriteArchive(storage, archive)) return false;
  bytes = std::move(encoded);
  return true;
}

bool DeserializeNativeStorage(ae::RamDomainStorage& storage,
                              std::vector<std::uint8_t> const& bytes) {
  auto input = bytes;
  BinaryArchive archive{BinaryVectorBuffer{input}};
  return ReadArchive(storage, archive, [] { return true; });
}

bool SerializeUserStorage(ae::RamDomainStorage const& storage,
                          std::vector<std::uint8_t>& bytes) {
  std::vector<std::uint8_t> encoded;
  if (!WriteSnapshot(storage, [&](Input data) {
        encoded.insert(encoded.end(), data.begin(), data.end());
        return true;
      })) return false;
  bytes = std::move(encoded);
  return true;
}

bool DeserializeUserStorage(ae::RamDomainStorage& storage,
                            std::vector<std::uint8_t> const& bytes) {
  Input remaining{bytes};
  return ReadSnapshot(storage, [&](Output data) {
    if (data.size() > remaining.size()) return false;
    std::copy_n(remaining.begin(), data.size(), data.begin());
    remaining = remaining.subspan(data.size());
    return true;
  }, [&] { return remaining.empty(); });
}

bool LoadUserStorageFile(ae::RamDomainStorage& storage,
                         std::filesystem::path const& profile) {
  auto const file_ = profile / "user.bin";
  errno = 0;
  std::ifstream input{file_, std::ios::binary};
  if (!input && errno == ENOENT) {
    storage.state.clear();
    storage.object_scopes.clear();
    return true;
  }
  if (!input) return false;
  return ReadSnapshot(storage, [&](Output bytes) { return ReadFrom(input, bytes); },
                      [&] { return AtEndOf(input); });
}

bool SaveUserStorageFile(ae::RamDomainStorage const& storage,
                         std::filesystem::path const& profile) {
  return WriteStateFile(profile / "user.bin", [&](auto sink) {
    return WriteSnapshot(storage, sink);
  });
}

bool LoadUserStorageSnapshot(ae::RamDomainStorage& storage,
                             std::filesystem::path const& profile,
                             std::optional<std::uint64_t> generation) {
  if (!generation) {
    if (!FindLatestSnapshot(profile, u8"user", generation)) return false;
    if (!generation) return LoadUserStorageFile(storage, profile);
  }
  ae::RamDomainStorage candidate;
  if (!ReadSnapshotChain(candidate, profile, *generation)) return false;
  storage.state = std::move(candidate.state);
  storage.object_scopes = std::move(candidate.object_scopes);
  return true;
}

bool SaveUserStorageSnapshot(ae::RamDomainStorage const& storage,
                             std::filesystem::path const& profile,
                             std::uint64_t generation) {
  std::optional<std::uint64_t> latest;
  if (!FindLatestSnapshot(profile, u8"user", latest)) return false;
  if (latest ? generation < *latest || generation - *latest > 1 : generation != 0)
    return false;
  auto const file = SnapshotPath(profile, generation);
  if (generation == 0) {
    if (latest) {
      ae::RamDomainStorage current;
      if (!ReadSnapshotChain(current, profile, 0)) return false;
      if (SameState(storage, current)) return true;
    }
    return WriteStateFile(file, [&](auto sink) { return WriteSnapshot(storage, sink); });
  }
  auto const refresh_latest = latest == generation;
  Delta current_delta;
  if (refresh_latest && !ReadDeltaFile(file, current_delta)) return false;
  ae::RamDomainStorage previous;
  if (!ReadSnapshotChain(previous, profile, generation - 1)) return false;
  if (refresh_latest) {
    ae::RamDomainStorage current{previous};
    if (!ApplyDelta(current_delta, current)) return false;
    if (SameState(storage, current)) return true;
  }
  return WriteStateRecord(file, BuildDelta(previous, storage));
}

bool ListStateSnapshots(std::filesystem::path const& profile,
                        std::vector<StateSnapshotInfo>& snapshots) {
  auto const directory = TreeDirectory(profile);
  std::vector<std::uint64_t> ids;
  if (!FindSnapshotIds(directory, u8"snapshot", ids)) return false;
  std::sort(ids.begin(), ids.end());
  std::vector<StateSnapshotInfo> found;
  found.reserve(ids.size());
  for (auto id : ids) {
    auto const path = TreeNodePath(directory, id);
    std::optional<std::uint64_t> parent;
    if (!ReadStateRecord(path, false, [&](auto& archive) { return archive.Load(parent).IsOk(); }) ||
        !ValidParent(id, parent) ||
        (parent && !std::binary_search(ids.begin(), ids.end(), *parent))) return false;
    std::error_code ec;
    auto const bytes = std::filesystem::file_size(path, ec);
    if (ec) return false;
    found.push_back({id, parent, bytes});
  }
  snapshots = std::move(found);
  return true;
}

bool LoadStateSnapshot(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                       std::filesystem::path const& profile,
                       std::optional<std::uint64_t> id) {
  if (&user == &local) return false;
  auto const directory = TreeDirectory(profile);
  if (!id && !FindLatestSnapshot(directory, u8"snapshot", id)) return false;
  ae::RamDomainStorage candidate_user, candidate_local;
  if (!id || !ReadTreeBranch(candidate_user, candidate_local, directory, id)) return false;
  user.state = std::move(candidate_user.state);
  user.object_scopes = std::move(candidate_user.object_scopes);
  local.state = std::move(candidate_local.state);
  local.object_scopes = std::move(candidate_local.object_scopes);
  return true;
}

bool SaveStateSnapshot(ae::RamDomainStorage const& user,
                       ae::RamDomainStorage const& local,
                       std::filesystem::path const& profile,
                       std::optional<std::uint64_t> parent, std::uint64_t& id) {
  StateSnapshotInfo snapshot{};
  if (!SaveTreeNode(user, local, profile, parent, std::nullopt, snapshot)) return false;
  id = snapshot.id;
  return true;
}

bool SaveStateSnapshotBounded(ae::RamDomainStorage const& user,
                              ae::RamDomainStorage const& local,
                              std::filesystem::path const& profile,
                              std::optional<std::uint64_t> parent,
                              std::uint64_t maximum_bytes, StateSnapshotInfo& snapshot) {
  return SaveTreeNode(user, local, profile, parent, maximum_bytes, snapshot);
}
}  // namespace apptraverse
