#ifndef APPTRAVERSE_MANAGED_STATE_TREE_H_
#define APPTRAVERSE_MANAGED_STATE_TREE_H_

#include <cstdint>
#include <vector>

#include "aether-objects/domain_storage/ram_domain_storage.h"

namespace apptraverse::managed {

// Versioned IPC envelope for the two ordinary native archives. Failures leave
// the output bytes or the two destination stores unchanged.
bool SerializeStatePair(ae::RamDomainStorage const& user, ae::RamDomainStorage const& local,
                        std::vector<std::uint8_t>& bytes);
bool DeserializeStatePair(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
                          std::vector<std::uint8_t> const& bytes);

}  // namespace apptraverse::managed

#endif  // APPTRAVERSE_MANAGED_STATE_TREE_H_
