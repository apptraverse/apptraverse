# Native release/account service source

This source-only snapshot contains the complete native service, CLI, protocol,
portable note graph dependency and browser console sources. No private identity,
account database, credential, compiled binary or generated WASM is included.
It is staged from the authorized standalone SimpleNote tree by
`../stage_backend.py` and depends on the AppTraverse checkout containing this
directory.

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
