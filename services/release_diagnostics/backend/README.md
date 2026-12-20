# Native release/account service source

This source snapshot contains the native account and diagnostics service, CLI,
protocol, portable note graph dependency and browser console. It depends on the
public AppTraverse checkout containing this directory. The [distribution RPC guide](../DISTRIBUTION_RPC.md)
describes how the CLI connects to a distribution-enabled authority.

Use an existing compatible configured build when updating the test service, or
explicitly configure a new source build when the operator needs one:

```bash
cmake -S services/release_diagnostics/backend -B /path/to/backend-build \
  -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_C_COMPILER=clang -DAPPTRAVERSE_SOURCE=/path/to/AppTraverse
cmake --build /path/to/backend-build --target simplenote_service simplenote_cli simplenote_test
env -u SIMPLENOTE_TEST_ADMIN /path/to/backend-build/native/simplenote_test
```

The source retains the existing service UID/profile and wire compatibility.
Deployment, loader/runtime packaging, native SDK identity and crypto configuration
must match the existing test VM. Read `../README.md` for the authenticated
diagnostics/enrollment protocols, exporter permissions, source overlay and
account admission authority. Do not activate the historical prototype
test-admin login for the new acceptance flow.
