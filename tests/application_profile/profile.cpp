#include <apptraverse/application_profile.h>
#include <string_view>

using namespace apptraverse::profile;
using std::string_view;

static_assert(kSharedNode);
#if AT_HOSTING
#ifndef WITH_apptraverse_shared_aether
#error Hosting must link the shared transport
#endif
static_assert(kAether && kHosting && kAccounts && kSnapshots);
static_assert(string_view{kApplicationId} == "guest-counter");
static_assert(kUpdateLab && kUpdateExecutable && kDistribution == Distribution::data_and_exe);
static_assert(string_view{kApplicationServiceUid} == "01234567-abcd-1234-9876-abcdef012345");
static_assert(string_view{kAccountsUrl} == "https://accounts.example");
static_assert(string_view{kSnapshotsServiceUid} == "11111111-2222-3333-4444-555555555555");
static_assert(string_view{kDistributionProviderUid} == "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee");
#else
#if !defined(WITH_apptraverse_shared_node) || defined(WITH_apptraverse_shared_aether) || defined(WITH_aether)
#error Local profile must link only the local shared node
#endif
static_assert(!kAether && !kHosting && !kAccounts && !kSnapshots);
static_assert(!*kApplicationId);
static_assert(!kUpdateLab && !kUpdateExecutable && kDistribution == Distribution::off);
static_assert(!*kApplicationServiceUid && !*kAccountsUrl && !*kSnapshotsServiceUid && !*kDistributionProviderUid);
#endif
static_assert(!*kAccountsServiceUid);

int main() { return 0; }
