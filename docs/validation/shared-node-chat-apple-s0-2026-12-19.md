# Apple SharedNode Chat S0 audit

The baseline is AppTraverse `16c18d55c71e931e13c3284232bc6da3bac9fee5`.
The shared chat model and its matching Apple supply come from the handoff
`6f51e670bf1268a767abda8d274d9fdd69aeec65`.
The scope covers the SharedNode example chat on Apple platforms and the
available Shared Editor targets. The contracts are
[ApplicationCanon](../architecture/ApplicationCanon.md),
[UIBehaviorContracts](../architecture/UIBehaviorContracts.md),
[PrefabAndClone](../architecture/PrefabAndClone.md), and the applicability
section of [DistributionCanon](../architecture/DistributionCanon.md).
Both examples use isolated fixture data. The S0 run uses the matching
authored graph and independent profile directories.

## Window composition

The [Windows source inventory](shared-node-chat-apple-canon-2026-12-19.md#window-inventory-at-the-baseline)
remains the desktop reference at the S0 handoff. Both desktop roles open one
titled chat window. The client's top content row has the host ID field and Join.
The host's top content row has its read-only Aether ID and Copy. Participants occupy
the left column. Read-only Messages, Message and Send occupy the right
column, with status below both columns. The Apple renderer uses the typed
control presenters and shared layout on desktop. The narrow iPhone layout
keeps the same roles, labels and actions.

## Ownership and declared behavior

The chat session authors BACKING and uses a distinct LOCAL store for device
state. The chat editing state, pending delivery and message history live in
RAM. The LOCAL checkpoint persists device state and does not flush the
business graph. The editor draft remains in RAM through ordinary
deactivation. A cold client starts with a fresh draft and conversation.
Transport identities belong to the independent SDK profile used in product
builds. The socket-free acceptance targets replace the adapter with an
in-process peer and use synthetic endpoints.

The shared S0 handoff gives portable language preferences an independent
USER root. The checkpoint fixture copies the USER file from the source
profile to the destination and retains the destination's own LOCAL file,
appearance, maximization and transcript position. A profile with no explicit
or imported language preference has no persisted USER file. The native draft
and scroll fixtures use that kind of profile. The model has no unread state
or read cursor.

The transcript and its position Event use the shared LOCAL owner. The anchor
is a stable message ID and a UTF-8 offset in its displayed row. Cold startup
leaves the anchor unresolved until the peer returns the same ID. The supplied
Apple header contains only S0 layers and has SHA-256
`bbfb3b765bd00a39e03fe27e69dd3b0359ef54a360ad65de40db592ceac554c6`.
Some shared Event prefab references still bind lazily by ID at runtime.
Moving those references into the authored graph requires a shared
serialization and supply update.

The earlier Apple scroll experiment used the shared owner handoff
`82044fd213a0c01e4f6557ba6d51f7e2641ffc15`. It separates scroll into a
LOCAL node and sends native observations through an Event. Its compatibility
scheme stays in a separate checkout with its own profiles. The current Apple
adapter uses the matching S0 handoff and keeps the native byte-offset
positioning, viewport bounds and single accessibility identifier.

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
"$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_ui_checkpoint_local_test" \
  "$evidence/checkpoint-profile" 180
cmake --build "$mac_build" --parallel 2 --target apptraverse_shared_chat_macos_local_acceptance
python3 tests/run_shared_chat_macos_local.py --screenshots --timeout 300 \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --local-seed-profile "$evidence/checkpoint-profile/source" --out "$evidence/macos-draft"
python3 tests/run_shared_chat_macos_local.py --screenshots --timeout 300 --scroll \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --out "$evidence/macos-scroll"
python3 tests/run_shared_chat_macos_local.py --screenshots --timeout 300 \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --portable-seed-root "$evidence/checkpoint-profile" --out "$evidence/macos-portable-user"
cmake --build "$device_build" --parallel 2 --target apptraverse_shared_chat_ios_local_acceptance
app="$device_build/examples/shared_node_chat/ios/apptraverse_shared_chat_ios_local_acceptance.app"
python3 tests/run_shared_chat_ios_device.py --app "$app" --profile "$fixture_profile" \
  --entitlements "$fixture_entitlements" --xctestrun "$device_xctestrun" \
  --out "$evidence/iphone-draft"
python3 tests/run_shared_chat_ios_device.py --app "$app" --profile "$fixture_profile" \
  --entitlements "$fixture_entitlements" --xctestrun "$device_xctestrun" \
  --out "$evidence/iphone-scroll" --scroll
```

The physical driver expects a development provision for the synthetic
acceptance app and a signed arm64 XCTest runner generated with Xcode
`build-for-testing` for generic iOS. The runner launches the separately
installed fixture by bundle identifier. Each plan starts from a fresh
fixture install, collects the XCResult and synthetic LOCAL file and
removes the installs owned by that run. Signing inputs and device
identifiers stay local.
