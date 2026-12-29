# Application profile

In a native 64-bit, single-configuration MinSizeRel consumer, load one trusted
CMake file after `project()` and before adding the SDK. Use a separate build
directory per product. The profile controls the SDK cache in that build tree.

```cmake
set(PROFILE_FILE "${CMAKE_CURRENT_SOURCE_DIR}/apptraverse.profile.cmake"
    CACHE FILEPATH "Application profile")
include("${APPTRAVERSE_SOURCE}/cmake/apptraverse_application_profile.cmake")
apptraverse_application_profile("${PROFILE_FILE}")
add_subdirectory("${APPTRAVERSE_SOURCE}" upstream EXCLUDE_FROM_ALL)
target_link_libraries(my_app PRIVATE apptraverse_application_profile)
```

The profile provides `<apptraverse/application_profile.h>` and CMake variables
for selecting application adapter sources. All switches default to `OFF` and
distribution defaults to `off`. See the two fixtures in
[tests/application_profile](../tests/application_profile).

- `AT_APPLICATION_ID` is an optional public application name (up to 48 lowercase
  letters, digits and hyphens, starting with a letter). It is exposed as
  `apptraverse::profile::kApplicationId` for service requests.
- `AT_SHARED_NODE` selects local SharedNode. `AT_HOSTING` requires SharedNode
  and `AT_APPLICATION_SERVICE_UID`. The networked profile selects TCP Relay
  with Sodium. A local SharedNode requires no network SDK.
- `AT_ACCOUNTS` requires exactly one of `AT_ACCOUNTS_URL` (HTTPS) and
  `AT_ACCOUNTS_SERVICE_UID`. Only the UID option selects Æther.
- `AT_SNAPSHOTS` requires `AT_SNAPSHOTS_SERVICE_UID`.
- `AT_DISTRIBUTION` accepts `off`, `download`, `data`, or `data_and_exe`.
  Download is external distribution. Both update modes require
  `AT_DISTRIBUTION_PROVIDER_UID`. They select `AT_UPDATE_LAB`, with
  `AT_UPDATE_EXECUTABLE` enabled only for `data_and_exe`.

The profile links the SDK transport or local SharedNode as applicable. A
consumer must supply its own Accounts, Snapshots and update adapters and reject
unsupported selections at configure time. The SDK examples and CLI tools
remain separate executables. Push, Offline Mailbox, Rendezvous and all three
telemetry switches are unavailable in this profile. Public service addresses
are compiled into `apptraverse::profile`. The profile has no runtime inputs.

Run the standalone tests with a native toolchain. No service access is needed.

```sh
cmake -S tests/application_profile -B build-profile -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build-profile
ctest --test-dir build-profile --output-on-failure
cmake -S tests/application_profile -B build-profile -DPROFILE_FILE=tests/application_profile/services.cmake
cmake --build build-profile
ctest --test-dir build-profile --output-on-failure
```
