#ifndef APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APP_PREPARE_H_
#define APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APP_PREPARE_H_

namespace ae {
class RamDomainStorage;
}

namespace apptraverse::example::minimal {

class MinimalApplication;

bool ValidateMinimalAppPersistedPartitions(ae::RamDomainStorage const& user,
                                           ae::RamDomainStorage const& local);
void PrepareMinimalApplicationForRun(MinimalApplication& application);

}  // namespace apptraverse::example::minimal

#endif  // APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APP_PREPARE_H_
