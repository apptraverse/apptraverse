# Apple SharedNode Chat S0 audit

The baseline is AppTraverse `16c18d55c71e931e13c3284232bc6da3bac9fee5`.
The scope covers the SharedNode example chat on Apple platforms and the
available Shared Editor targets. The contracts are
[ApplicationCanon](../architecture/ApplicationCanon.md),
[UIBehaviorContracts](../architecture/UIBehaviorContracts.md),
[PrefabAndClone](../architecture/PrefabAndClone.md), and the applicability
section of [DistributionCanon](../architecture/DistributionCanon.md).
Both examples use isolated fixture data. The S0 run uses the matching
authored graph and independent profile directories.

## Ownership and declared behavior

The chat session authors BACKING and uses a distinct LOCAL store for device
state. The chat editing state, pending delivery and message history live in
RAM. The LOCAL checkpoint persists device state and does not flush the
business graph. The editor draft remains in RAM through ordinary
deactivation. A cold client starts with a fresh draft and conversation.
Transport identities belong to the independent SDK profile used in product
builds. The socket-free acceptance targets replace the adapter with an
in-process peer and use synthetic endpoints.

SharedNode Chat exports an empty USER store in this revision, so the
portable USER transfer case has no payload. The native fixture checks for
the absence of a persisted chat USER file. The model has no unread state or
read cursor. The Apple transcript can be scrolled in the native UI, but at
this baseline the application does not author a persisted scroll-position and
message-ID root in LOCAL. The current S0 case therefore cannot demonstrate
scroll restoration after a cold restart. Chat command Events are also still
created directly in the shared model. Both gaps require changes to the
shared Chat graph and matching supplies.

The earlier Apple scroll experiment used the shared owner handoff
`82044fd213a0c01e4f6557ba6d51f7e2641ffc15`. It separates scroll into a
LOCAL node and sends native observations through an Event. Its Chat schemas
and compatibility reader differ from the current S0 assignment. That
experiment has a separate checkout, build evidence and profiles.

## Reproducing the checks

Use macOS 13.7.8, Xcode 15.2 and MacPorts Clang 20. The successful existing
CMake configuration uses Debug, `BUILD_TESTING=ON`,
`APPTRAVERSE_BUILD_SHARED_NODE_CHAT=ON`,
`APPTRAVERSE_BUILD_AETHER_LINK=ON` and
`APPTRAVERSE_BUILD_SHARED_EDITOR=ON`. The physical Chat fixture uses
`cmake/toolchains/ios-device.cmake` with the iPhoneOS SDK and arm64.
The simulator fixture uses the simulator toolchain and its separate build.

```sh
cmake --build "$mac_build" --parallel 2 --target \
  apptraverse_shared_chat_ui_model_test apptraverse_shared_chat_ram_test \
  apptraverse_shared_chat_ui_checkpoint_local_test \
  apptraverse_shared_editor_model_test apptraverse_shared_editor_ui_model_test \
  apptraverse_shared_editor_session_test
ctest --test-dir "$mac_build" -C Debug --output-on-failure -R \
  '^apptraverse_shared_(chat_(ui_model|ram)|editor_(model|ui_model|session))_test$'
cmake --build "$mac_build" --parallel 2 --target apptraverse_shared_chat_macos_local_acceptance
python3 tests/run_shared_chat_macos_local.py --screenshots \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --out "$evidence/macos"
cmake --build "$device_build" --parallel 2 --target apptraverse_shared_chat_ios_local_acceptance
```
