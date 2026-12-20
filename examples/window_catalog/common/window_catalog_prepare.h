#ifndef APPTRAVERSE_WINDOW_CATALOG_PREPARE_H_
#define APPTRAVERSE_WINDOW_CATALOG_PREPARE_H_

#include "aether-objects/domain_storage/ram_domain_storage.h"

namespace apptraverse {

class WindowCatalog;

void PrepareWindowCatalogForRun(WindowCatalog& catalog);
// Validate the current prototype's native partitions before overlaying supply.
// Empty partitions are valid; earlier experimental shapes are not loaded.
bool ValidateWindowCatalogPersistedPartitions(ae::RamDomainStorage const& user,
                                               ae::RamDomainStorage const& local);

}  // namespace apptraverse

#endif  // APPTRAVERSE_WINDOW_CATALOG_PREPARE_H_
