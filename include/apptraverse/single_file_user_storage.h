#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>
#include "aether-objects/domain_storage/ram_domain_storage.h"
namespace apptraverse {
// The same USER representation used by user.bin, without filesystem access.
// Success replaces the output; a failed decode leaves storage unchanged.
bool SerializeUserStorage(ae::RamDomainStorage const& storage,
                          std::vector<std::uint8_t>& bytes);
bool DeserializeUserStorage(ae::RamDomainStorage& storage,
                            std::vector<std::uint8_t> const& bytes);

// Native payload for callers that already wrap the archive in their own format.
bool SerializeNativeStorage(ae::RamDomainStorage const& storage,
                            std::vector<std::uint8_t>& bytes);
bool DeserializeNativeStorage(ae::RamDomainStorage& storage,
                              std::vector<std::uint8_t> const& bytes);

// The storage itself is always RamDomainStorage. These explicit file operations
// are called only at startup and the platform's persistence lifecycle boundary.
bool LoadUserStorageFile(ae::RamDomainStorage& storage,
                         std::filesystem::path const& profile);
bool SaveUserStorageFile(ae::RamDomainStorage const& storage,
                         std::filesystem::path const& profile);

// Opt-in history for ordinary, application-owned USER state. user0.bin is a
// native full image. Later generations contain only overrides and removals.
// With no numbered files, loading the latest uses the legacy user.bin.
bool LoadUserStorageSnapshot(
    ae::RamDomainStorage& storage, std::filesystem::path const& profile,
    std::optional<std::uint64_t> generation = std::nullopt);

// Commit or refresh the latest generation under the application's exclusive
// profile writer. A new generation must immediately follow the current one.
// Historical generations remain readable.
bool SaveUserStorageSnapshot(ae::RamDomainStorage const& storage,
                             std::filesystem::path const& profile,
                             std::uint64_t generation);

struct StateSnapshotInfo {
  std::uint64_t id;
  std::optional<std::uint64_t> parent;
  std::uint64_t bytes;
};

// Device-local tree of paired ordinary USER and LOCAL states. Entries are
// returned in numeric ID order. SharedNode state is outside this contract.
bool ListStateSnapshots(std::filesystem::path const& profile,
                        std::vector<StateSnapshotInfo>& snapshots);

// Open a node or the last committed node. Failure leaves both stores unchanged.
bool LoadStateSnapshot(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                       std::filesystem::path const& profile,
                       std::optional<std::uint64_t> id = std::nullopt);

// Under the application's exclusive profile writer, commit one immutable
// node. Only the first node has no parent. Any existing node can be a parent.
bool SaveStateSnapshot(ae::RamDomainStorage const& user,
                       ae::RamDomainStorage const& local,
                       std::filesystem::path const& profile,
                       std::optional<std::uint64_t> parent, std::uint64_t& id);

// Like SaveStateSnapshot, with a bound on the encoded node size. Exceeding
// the bound leaves the tree and caller's result unchanged.
bool SaveStateSnapshotBounded(ae::RamDomainStorage const& user,
                              ae::RamDomainStorage const& local,
                              std::filesystem::path const& profile,
                              std::optional<std::uint64_t> parent,
                              std::uint64_t maximum_bytes, StateSnapshotInfo& snapshot);
}
