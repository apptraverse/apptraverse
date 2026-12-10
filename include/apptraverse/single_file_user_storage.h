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
}
