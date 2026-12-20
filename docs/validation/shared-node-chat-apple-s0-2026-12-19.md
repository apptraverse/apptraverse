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
Both examples use isolated fixture data. The Apple Chat fixtures load the
checked-in authored S0 UI supply, including in Debug. Each run uses
independent profile directories.

## Window composition

The [Windows source inventory](shared-node-chat-apple-canon-2026-12-19.md#window-inventory-at-the-baseline)
remains the desktop reference at the S0 handoff. Both desktop roles open one
titled chat window. The client's top content row has the host ID field and Join.
The host's top content row has its read-only Aether ID and Copy. Participants
occupy the left column. Read-only Messages, Message and Send occupy the right
column, with status below both columns. The Apple renderer uses the typed
control presenters and shared layout on desktop. The narrow iPhone layout
keeps the same roles, labels and actions.

## Ownership and declared behavior

The chat session is the writable model owner. The Apple adapters submit
input and native observations to it through existing presenters, the model
proxy and the owner's Events. SwiftUI displays the resulting publications.
The session loads the authored BACKING and keeps a distinct LOCAL store for
device state. The LOCAL checkpoint covers device state. The chat editing
state, pending delivery and message history live in RAM. A cold client
starts with a fresh draft and conversation.
Transport identities belong to the independent SDK profile used in product
builds. The socket-free acceptance targets replace the adapter with an
in-process peer and use synthetic endpoints.

The shared S0 handoff gives portable language preferences an independent
USER root. The checkpoint fixture copies the USER file from the source
profile to the destination and retains the destination's own LOCAL file,
appearance, maximization and transcript position. A profile with no explicit
or imported language preference has no persisted USER file. The native draft
and scroll fixtures use that kind of profile. The model has no unread state
or read cursor. On iOS, deactivation drains the model queue and checkpoints
LOCAL and any existing USER preferences. The session, presenters and
transient draft stay in memory while the scene is inactive.

The transcript and its position Event use the shared LOCAL owner. The anchor
is a stable message ID and a UTF-8 offset in its displayed row. Cold startup
leaves the anchor unresolved until the peer returns the same ID. The supplied
Apple header contains only S0 layers and has SHA-256
`bbfb3b765bd00a39e03fe27e69dd3b0359ef54a360ad65de40db592ceac554c6`.
Some shared Event prefab references still bind lazily by ID at runtime.
Moving those references into the authored graph requires a shared
serialization and supply update.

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
ctest --test-dir "$mac_build" -C Debug --output-on-failure --timeout 420 -R \
  '^apptraverse_shared_chat_(ui_model|ram)_test$'
ctest --test-dir "$mac_build" -C Debug --output-on-failure --timeout 1200 -R \
  '^apptraverse_shared_chat_ui_model_test$'
ctest --test-dir "$mac_build" -C Debug --output-on-failure --timeout 1200 -R \
  '^apptraverse_shared_editor_(model|ui_model|session)_test$'
"$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_ui_checkpoint_local_test" \
  "$evidence/checkpoint-profile" 180
cmake --build "$mac_build" --parallel 2 --target apptraverse_shared_chat_macos_local_acceptance
python3 tests/run_shared_chat_macos_local.py --screenshots --timeout 300 \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --local-seed-profile "$evidence/checkpoint-profile/source" --out "$evidence/macos-draft"
python3 tests/run_shared_chat_macos_local.py --screenshots --timeout 180 --scroll \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --out "$evidence/macos-scroll"
python3 tests/run_shared_chat_macos_local.py --screenshots --timeout 300 \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --portable-seed-root "$evidence/checkpoint-profile" --out "$evidence/macos-portable-user"
python3 tests/run_shared_chat_macos_zoom_local.py --timeout 300 \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --out "$evidence/macos-zoom-full"
cmake --build "$device_build" --parallel 2 --target apptraverse_shared_chat_ios_local_acceptance
xcodebuild -project "$runner_project" -scheme SharedChatUi -configuration Debug \
  -destination 'generic/platform=iOS' -sdk iphoneos -derivedDataPath "$runner_build" \
  SUPPORTED_PLATFORMS=iphoneos CODE_SIGNING_ALLOWED=YES CODE_SIGN_STYLE=Automatic \
  DEVELOPMENT_TEAM="$local_development_team" ARCHS=arm64 IPHONEOS_DEPLOYMENT_TARGET=17.2 \
  build-for-testing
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
`build-for-testing` for generic iOS. The runner project is an isolated copy
of `tests/ios_chat_ui`. The runner launches the separately
installed fixture by bundle identifier. Each plan starts from a fresh
fixture install, collects the XCResult and synthetic LOCAL file and
removes the installs owned by that run. Signing inputs and device
identifiers stay local.

## Chat headless results

The Chat RAM and UI-model tests ran from integration commit
`0d0c5e338f29717f3c7cf9ab00484d0ed9fefdb2`. The RAM test passed in
26.15 seconds. The UI-model test reached the initial CTest limit of 420
seconds and passed on retry in 473.69 seconds with a 1,200-second limit.
That test includes Event clone provenance and replay, the embedded Apple
graph, UTF-8 scroll anchors, typed controls and the publication mirror.

The embedded S0 checkpoint test passed at
`470bce50c451f636d64a2296bbeae59724d70563`. Two cold profiles retained
different LOCAL appearance, window modes and unresolved transcript anchors.
Copying the source USER file transferred Russian language preferences while
the destination LOCAL file remained byte-identical before restart. Drafts
and room history restarted empty.

## Native macOS SharedNode Chat

The SwiftUI client scroll scenario passed at
`470bce50c451f636d64a2296bbeae59724d70563` on macOS 13.7.8.
The native accessibility tree and window capture matched the authored
client composition, including a single read-only Messages viewport and the
Message and Send controls below it. The populated 405-point viewport followed
the transcript tail. A native wheel event produced an anchor inside a wrapped
Unicode message at UTF-8 byte offset 205. Appending content and hiding and
showing the window preserved the anchor. A cold launch restored its unresolved
LOCAL value with an empty client transcript. Rejoining the synthetic peer
resolved the original ID and restored the same visible line as after append.
Scrolling to the tail cleared the anchor. The harness captured the native
accessibility tree and window at each stage.

The full native Zoom fixture passed on the same Mac build. It changed
the normal frame, used AppKit's Zoom action and checkpointed LOCAL. A cold
start restored the native zoomed state. A second Zoom action restored
the saved normal frame and saved the resulting unzoomed state. The earlier
attempt ended after its first checkpoint during a slot handoff.

The native portable-USER fixture passed on the same Mac build. The source
window showed Russian labels with dark LOCAL appearance and its own unresolved
anchor. The destination started with light LOCAL appearance and a different
anchor. After copying the source USER file into the stopped destination,
its LOCAL file was byte-identical before restart. The cold destination then
showed the Russian Join label while retaining its own light theme and
anchor. Evidence includes before and after native screenshots and control
trees in `macos-portable-user/`.

The native draft and appearance fixture passed on the same Mac build.
The client joined through the native button and rendered outbound Unicode
and the synthetic peer's reply. An unsent draft and the open conversation
survived hide and unhide. A cold client returned to the Join screen with
empty draft and history. The host showed the expected controls, dark
appearance and a resized window that reopened at the saved frame. The
separate seeded window applied dark LOCAL against a light application
baseline. The host and client each had one visible window with a single
instance of each expected control. The host Copy button was available in
the accessibility tree. The fixture used the clipboard-free path.

The Mac build's executable SHA-256 is
`4ce0860d341ba20281be125af8adc826463b15665839a4971f27decb23811304`.
See `macos-scroll.log`, `macos-draft.log`, `macos-zoom-full.log`,
`macos-portable-user.log` and `macos-native-remaining-result.json` in the
local evidence directory. All fixture processes closed before the Mac slot
was released.

## Physical iPhone SharedNode Chat

The arm64 iPhoneOS fixture built at
`d286833f32980af9323cc06d7c98795d16cc3f48`. The iPhone 11 Pro with iOS
18.5 was selected over USB. CoreDevice reported Developer Mode enabled,
active developer disk image services and no required passcode. Both
development provisions matched the device.

XCTest is BLOCKED at UI automation initialization. The acceptance app
installed and the signed runner launched. The runner timed out while
enabling automation mode, before the keyboard and draft case began.
Its underlying error was `XCTFuture Code=1000`. Xcode returned status 65,
and the fixture and runner were removed. The installed iOS version is outside
Xcode 15.2's published device-support range. The diagnostics did not identify
a specific missing setting on the phone.
[Apple's Xcode requirements](https://developer.apple.com/xcode/system-requirements/).

The signed XCTest attempt recorded these executable SHA-256 digests.

| Executable | SHA-256 |
| --- | --- |
| Acceptance app | `b86f6f74a552eabf68c34d9280ed8e8ea4a0f37ddb10148ae3e98cc712189c00` |
| XCTest runner | `3e0674b50a10e2baaa354008d75fd18d20f2e00d7cdf35ba6dc6efe55885e7e7` |
| Test bundle | `cc7d7a4e73c6e2b028fcbdc53397a89bd021754acc6ebfd67dee22fb2f5e9e5a` |

Ordinary foreground launch and cold relaunch passed on the physical device.
The acceptance app first used the synthetic fixture ID to join its in-process
peer and displayed `Online | Connected` and both participants. A second
CoreDevice launch replaced the process and showed the empty composer,
participants and transcript with `Online | Enter the host ID`. Both processes
were confirmed in CoreDevice's process inventory before capture. The DVT
screenshots were reviewed, and the acceptance install was removed. The
signed executable SHA-256 for this run was
`1b676a8758e7e44a8f67d58db398ee98161363e9aba3b2fb10bf451c7cffdaa6`.
The artifacts are `iphone-foreground-cold/result.json`,
`synthetic-connected.png` and `cold-empty.png` in that evidence directory.

The joined screen reproduced a narrow-layout defect at the phone's large
text setting. SwiftUI allowed the native Join label to split beside the
read-only UID. Commit `15dfb797a2ab5fc181bfbd12ca63fcd46c4453f6` gives
iOS action buttons their intrinsic caption width and a 44-point minimum
hit area. The UID still truncates in the middle when the row is narrow.
The corrected arm64 iPhoneOS fixture passed a physical recheck with the same
display and text setting. The foreground screenshot shows the joined room
with Join on one line and the UID truncated in the middle. The screenshot
came from the DVT userspace USB tunnel. The test fixture was removed after
capture. The signed executable SHA-256 for that run was
`96a2e12c55ded13ea1c6ecfb92774854819b4b8906403da46b89dd90ce6f3d3e`.
The result, screenshot and launch log are in
`iphone-large-text-capture/` in the local evidence directory.

The foreground smoke used these stock CoreDevice commands with the separately
signed acceptance bundle and a synthetic host ID. It used the local DVT
client to capture each confirmed fixture process.

```sh
xcrun devicectl device install app --device "$device" "$signed_fixture"
xcrun devicectl device process launch --device "$device" --terminate-existing \
  "$acceptance_bundle" -- --client "$fixture_host" --load-only --name "Fixture iPhone Smoke"
xcrun devicectl device info processes --device "$device"
pymobiledevice3 developer dvt screenshot --native --udid "$device_udid" "$connected_png"
xcrun devicectl device process launch --device "$device" --terminate-existing \
  "$acceptance_bundle" -- --client --load-only --name "Fixture iPhone Smoke"
xcrun devicectl device info processes --device "$device"
pymobiledevice3 developer dvt screenshot --native --udid "$device_udid" "$cold_png"
xcrun devicectl device uninstall app --device "$device" "$acceptance_bundle"
```

## Shared Editor availability

Native Shared Editor is BLOCKED on this toolchain. Its SwiftUI application
requires macOS 15 or iOS 18. An isolated Swift typecheck of
`func select(_ value: TextSelection?)` failed with a missing type under both
installed SDKs, macOS 14.2 and iOS 17.2.

On the Mac host, the Shared Editor headless session test passed in 126.57
seconds and the model test passed in 17.37 seconds. The session test includes
synthetic portable USER transfer and destination LOCAL retention. The
headless UI-model test failed by timeout after 1,200.62 seconds. Its sampled
thread was executing model work in the account action scenario.

The follow-up at `f1a831cb` adds the existing load-only case to CTest on
Darwin. The macOS Debug build ran the embedded UI-model path directly in
2.04 seconds and through CTest in 1.19 seconds. The separate headless model
test passed in 1.31 seconds. This run used the supply shipped with the
editor. The full UI-model test remains registered separately. Its earlier
timeout is unresolved. The session test and native UI were outside this
follow-up.

```sh
ctest --test-dir "$mac_build" -C Debug --output-on-failure -R \
  '^apptraverse_shared_editor_(model|ui_load_only)_test$'
```

## Backend matrix

| Platform | Supported Chat UI in this source | Exercised in this audit |
| --- | --- | --- |
| Windows | Win32 | N/A for Apple execution. Repository composition served as the desktop reference. |
| Linux | GTK | N/A for Apple execution. |
| macOS | SwiftUI | PASS for headless Chat model and RAM, embedded-profile transfer, native host and client composition, drafts, cold transcript restore, Zoom, theme and USER transfer with independent LOCAL. |
| Web | Emscripten and DOM | N/A for Apple execution. |
| Android | Native Android views | N/A for Apple execution. |
| iOS | SwiftUI | PASS for physical CoreDevice start, synthetic connection, cold relaunch and the large-text Join recheck. BLOCKED for on-device XCTest input, draft, background and gesture scenarios. N/A for Simulator in the physical-device run. |
