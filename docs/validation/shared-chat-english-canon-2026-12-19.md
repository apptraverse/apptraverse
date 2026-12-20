# SharedNode Chat English canon audit

The baseline is AppTraverse `d53afc86c42e7e5b39ad455d260aadd50156b843`.
The audited application is `examples/shared_node_chat`. The audit uses
[ApplicationCanon](../architecture/ApplicationCanon.md),
[PrefabAndClone](../architecture/PrefabAndClone.md),
[UIArchitectureCanon](../architecture/UIArchitectureCanon.md),
[UIComponentCanon](../architecture/UIComponentCanon.md),
[UIBehaviorContracts](../architecture/UIBehaviorContracts.md), and
[DistributionCanon](../architecture/DistributionCanon.md).

## S0 profile follow-up

This follow-up uses the application, prefab, UI behavior and distribution
canons from AppTraverse main `16c18d55c71e931e13c3284232bc6da3bac9fee5`.
The original audit below records its earlier test scope.

The current application and its command Events have a single S0 layer. Each
platform's current authored supply contains its required profile roots and
typed prefabs. The former experimental UI layers and companion fallback
were removed. On an explicit profile lookup, an existing archive must
contain its current owned roots. Startup validates it before starting the
transport. Fresh profiles can use the authored defaults.

| Ownership | State | Persistence |
| --- | --- | --- |
| USER | Explicit UI language, or system choice after clearing a saved language | Native `user.bin` from the scoped preferences root and its history |
| LOCAL | Environment and appearance, supported window placement and mode, and transcript referent with byte offset | Native `local/user.bin` with the scoped device, window mode, and transcript roots and their histories |
| Runtime | Chat messages, the draft, room and session state, live publishers and native handles | RAM for the GUI and its ordinary chat session |

Compaction can materialize the language Event prefab while retaining its
reference. USER export keeps the reference and excludes the constant
prefab's BACKING layers, then checks the scope of the writable native records.

The headless checkpoint test used two fresh directories. The source selected
Russian, Dark, maximized and its own transcript referent. The destination
selected English, Light, normal and a different referent. Both restored with
the current supply. Copying only the native USER archive changed the
destination UI language to Russian and preserved its LOCAL bytes during
transfer, its Light appearance, normal window mode and its own transcript
referent on reopen. The room and draft started empty. The GUI model and RAM
replica tests passed separately, including current-supply serialization and
replay.

The network wire types, SharedNode snapshot validation and standalone
distribution/versioning experiments follow their separate contracts.

GTK X11 and Wayland native fixtures passed with the current S0 supply. The
fixtures exercised exchange, placement, maximization, and transcript
restoration after reconnect. The GTK launcher selected new standard XDG
profiles and preserved both historic XDG and working-directory fixtures.
Explicit selection of a copied pre-S0 archive failed before transport startup
and preserved the archive byte for byte. The portable GTK/Web/Android supply
was generated twice and an independent GTK consumer loaded it successfully.

Chrome 159.0.8154.112 loaded the current Debug WASM fixture. The previous
`/shared-ui` database retained a synthetic profile with the same name and
unchanged bytes. An explicit Russian preference was exported after a live
model Event and imported into a separate light client profile. The client
restored Russian shell and native control labels and kept its existing LOCAL.
Native 36-character input, clipboard paste, draft and caret restoration,
and in-memory peer exchange passed.

Both Android Debug fixture APKs were built incrementally for `armeabi-v7a`
and their v2 signatures verified. The app APK is 4,905,714 bytes with SHA-256
`69c366093cb3efd4b6cadbe573cc85096c376811532067743a986a5ea71a9c16`.
The instrumentation APK is 48,099 bytes with SHA-256
`c5f11c929170993d726b051c51a750d4023b5ead0be2031881dfea1ae4774151`.
Use an isolated profile with `fixture_host` and `fixture_join`; the cold
launch fixture runs `local_prepare`, force-stops the fixture package, then
runs `local_verify` with the original profile, `expectedUid` and `oldPid`.
The activity is `com.apptraverse.sharedchat.fixture/com.apptraverse.sharedchat.MainActivity`
and the runner is
`com.apptraverse.sharedchat.fixture.test/com.apptraverse.sharedchat.GenericChatInstrumentation`.
Native execution of these APKs requires an ARM32 Android device.

The SwiftUI adapter uses the common LOCAL message ID to restore the
transcript at row granularity. It retains the stored byte offset during
programmatic restoration. Device appearance follows the published LOCAL
preference and uses the system color scheme with increased contrast.
A C++ probe loaded the exact Apple embedded supply
`bbfb3b765bd00a39e03fe27e69dd3b0359ef54a360ad65de40db592ceac554c6`
on Linux. It compacted a live USER language Event, then reopened two new
profiles and transferred USER. The receiver restored Russian while its
light appearance, transcript referent and window mode remained local.
The macOS and iOS UI builds, scroll behavior, accessibility and native
relaunch tests require a Mac with Xcode.

```powershell
cmake --build build/canon-windows --config Debug --parallel 1 --target apptraverse_shared_chat_ui_checkpoint_test apptraverse_shared_chat_ui_model_test apptraverse_shared_chat_ram_test
build/canon-windows/examples/shared_node_chat/Debug/apptraverse_shared_chat_ui_checkpoint_test.exe .artifacts/new-s0-profile-test
ctest --test-dir build/canon-windows -C Debug --output-on-failure -R '^apptraverse_shared_chat_(ram|ui_model)_test$'
```

```sh
unshare -Urn python3 tools/run_chat_acceptance.py --desktop-only --build-dir /home/nickc/chat-canon-linux-1219/build
unshare -Urn bash examples/shared_node_chat/linux/test_profile_paths.sh /home/nickc/chat-canon-linux-1219/build/examples/shared_node_chat/linux/shared_node_chat
```

## Window inventory before changes

Both roles use one chat window. The top row has an endpoint caption. The host
has a read-only ID and Copy. The client has an editable host ID and Join.
Participants occupy the left column. Messages occupy the right column with a
read-only transcript, the Message composer and Send below. The connection and
action status occupies the bottom row. The model decides role visibility and
command availability. Library presenters render controls on the respective
platform. Web notification enrollment and native appearance menus are
platform entry points.

| Control | Native ID |
| --- | --- |
| Endpoint caption, host ID, Copy | 110, 101, 102 |
| Client invite, Join | 103, 104 |
| Participants heading and list | 111, 105 |
| Messages heading and transcript | 112, 106 |
| Composer, Send, status | 107, 108, 109 |

## Findings and corrections

- Chat UI command Events now clone a typed, lazy prefab authored at stable
  supply identity 9490. The portable companion supply is installed alongside
  the existing UI backing. The application reads existing S0 UI supplies and
  adds the transcript projection in S1.
- The shared transcript publishes event IDs beside the displayed message rows.
  The LOCAL scroll anchor stores only a message ID and a UTF-8 byte offset in
  its displayed row. An empty ID follows the latest message. A pending ID
  resolves whenever the same message arrives from a peer, even if older rows
  arrived first. LOCAL never stores the message or draft text.
- The GUI session accepts the same adapter factory as the headless chat
  session. Native test targets inject a private in-memory peer hub. The
  ordinary application still creates the appropriate Æther adapter.
- Win32 and Web local fixtures link the chat model and platform presenters
  without the Æther transport SDK. Fixture startup requires an explicit
  local adapter.
- Windows restores saved appearance when the launch leaves the theme
  unspecified. The native fixture exercises the same Win32 presenter
  factories and session as the application.
- Linux uses the system locale, exposes the participant list label to ATK and
  resolves new profiles under XDG user data. An existing working-directory
  profile retains its state and is locked while open.
- Web mirrors the browser language and native accessibility preferences. The
  viewport keeps the composer reachable, and persistence failure reaches the
  session boundary. A separate WASM fixture runs the usual application session
  against locally connected peers.
- Android provides a test-only package with a memory peer and separate app
  storage. Keyboard, accessibility and clipboard handling use native controls.
- The desktop acceptance runner executes current SharedSync, RAM and native
  fixture targets. A missing mandatory target is `NOT_RUN` with exit 77.
  The all-platform entry point also reports backend runs it cannot execute.
  Prior zero-exit reports from the obsolete runner are excluded as evidence.

## Ownership and compatibility

Room state and drafts are held in RAM. Native LOCAL holds supported device
preferences and geometry. The SDK identity, when used, belongs to the
transport profile. The tests use new private profiles and in-memory peers.
The application uses embedded supplies and independent installs. Managed
delivery, supply updates and migration are outside this audit.

### ChatSession events

| Events in `src/chat_session.cpp` | Ownership and creation |
| --- | --- |
| `AttachEvent`, `ExpectEvent`, `IdentityEvent` | The local application root clones typed lazy prefab references. These events attach or detach a room, record the expected room and its source, or set the initial client identity. |
| `JoinEvent`, `TextEvent`, `AppendTextEvent`, `RemoveParticipantEvent` | The session clones typed event references and registers their constant origins with the receiving SharedSync runtime. |

The companion BACKING contains the typed references, seven event prefabs
and the SharedText LOCAL root. Both peers require the matching S0 supply.
Packets carry the lazy origin ID. The receiver checks each bound event's
origin against its own supply. Only the verified origin field is excluded
from the closure walk on a temporary copy. Journal entries and payloads
must still refer to packet objects. A peer-supplied prefab definition or a different
origin for a bound type fails without an acknowledgement or a profile write.

The Linux Debug RAM and embedded tests both exercised admission, reconnect,
journal replay and a two-profile SharedText transfer. The SharedSync test
also checked rejection of an incorrect origin and a peer-defined constant,
followed by successful delivery of the valid retry. Restore tests removed
the origin from the room journal, a frozen event and a pending packet in
separate copies. Each rejected checkpoint retained its original bytes.

The RAM test also reopens an opt-in native replica profile and checks that
the client restores the same room and first message identity. At `0ef837b5`,
both the Debug-authored and embedded tests transferred the portable room
between two installations with different delivery identities. The recipient
retained its own delivery root. Corrupting an Event origin or assigning a
portable Event to LOCAL caused startup to fail without rewriting the input.
The isolated Apple transcript fixture now uses the partitioned checkpoint
path. The earlier Apple native run predates that change.

```powershell
cmake --build build/canon-windows --config Debug --parallel 1 --target apptraverse_chat_supply_exporter apptraverse_shared_chat_ram_test
build/canon-windows/Debug/apptraverse_chat_supply_exporter.exe --local-events examples/shared_node_chat/generated/chat_local_events.h
ctest --test-dir build/canon-windows -C Debug --output-on-failure -R '^apptraverse_shared_chat_ram_test$'
```

To exercise the embedded consumer in the same Debug build, configure
`APPTRAVERSE_CHAT_SUPPLY_HEADER` with the absolute path to
`examples/shared_node_chat/generated/chat_supply.h`. Rebuild and rerun the RAM
test, then clear the setting to return to Debug authoring.

Two exports produced local event companion SHA-256
`c8ff459b1292c3cab7489fec66f9ebc9417a00cbc064b2f675ee3f1f37109512`.

## Reproducing desktop checks

```powershell
cmake --build build/canon-windows --config Debug --target apptraverse_shared_node_headless_check apptraverse_shared_chat_ram_test apptraverse_shared_chat_ui_model_test apptraverse_shared_chat_ui_checkpoint_test apptraverse_shared_chat_win32_local_test
python tools/run_chat_acceptance.py --desktop-only --build-dir build/canon-windows --config Debug
ctest --test-dir build/canon-windows -C Debug --output-on-failure -R '^apptraverse_shared_chat_(ram|ui_model)_test$'
```

The Windows acceptance targets can be configured with
`APPTRAVERSE_SHARED_NODE_TESTS_ONLY=ON`, `APPTRAVERSE_BUILD_SHARED_NODE_CHAT=ON`,
`APPTRAVERSE_BUILD_AETHER_LINK=ON` and `BUILD_TESTING=ON`. Local fixtures
use a private memory adapter. The production application links the SDK. The
accepted Objects source is revision `2e2ac62e` plus the baseline AppTraverse
patch `obj-id-thread-safe-v1`.

Running `python tools/run_chat_acceptance.py --build-dir build/fixture-not-built`
reports each missing fixture as `NOT_RUN` and exits with status 77.
The legacy PowerShell entry point reports the same status. It exercises two
fixture peers in one process.

The Linux Debug RAM test passed under a private network namespace. The initial
GTK fixture passed on both X11 with Xvfb/Openbox and Wayland with WSLg. It
checked native layout, accessibility labels, themes, keyboard and resize,
bidirectional local exchange, and restart. On X11 it also checked restoration
of the normal window frame. The application refused a second instance at an
occupied XDG or legacy working-directory profile.

```sh
unshare -Urn ctest --test-dir /home/nickc/chat-canon-linux-1219/build --output-on-failure -R '^apptraverse_shared_chat_ram_test$'
unshare -Urn python3 tools/run_chat_acceptance.py --desktop-only --build-dir /home/nickc/chat-canon-linux-1219/nonexistent-fixture-dir
```

The second command reports all three checks as `NOT_RUN` and exits 77.
The Linux native fixture requires GTK, Xvfb, D-Bus, Openbox and xdotool for
the private X11 session. The standard device state retains the normal frame
and monitor. GTK saves maximization in a typed chat LOCAL root. On X11 it waits
for the window manager to apply the normal frame before maximizing. On
Wayland it maximizes after the window maps and lets the compositor place
the frame. Older profiles start with the authored default window mode.
Win32 continues to use its existing maximization state.

Both GTK backends verified follow-latest, no viewport jump upon receipt,
and restoration after closing a client and rejoining a live host. The
restarted client began with an empty transcript, loaded only its LOCAL anchor
and resolved the anchor against the host's history snapshot. X11 also used
native keyboard events. Wayland exercised native entry activation and focus
without injecting compositor-global key events.

```sh
unshare -Urn python3 tools/run_chat_acceptance.py --desktop-only --build-dir /home/nickc/chat-canon-linux-1219/build
```

The integrated Linux build with the updated ChatSession passed SharedSync,
the RAM chat test with journal replay, and the X11 native fixture. The
separate GTK run on WSLg Wayland passed using
`GDK_BACKEND=wayland` on the same Debug build. Both backends verified
maximizing the actual window, reopening it maximized, unmaximizing, and
reopening in normal mode. The fixture also reopened a LOCAL profile without
the new root. X11 verified restoring the saved normal bounds on unmaximize.
Linux Release is unverified.

Apple adapters can read `ChatUi::TranscriptScroll()`, resolve the row with
`ChatUi::ResolveTranscriptScroll()`, and submit an observation via
`Session::Proxy().Invoke(RootId(), &ChatUi::ObserveTranscriptScroll, anchor)`.
The native offset is measured in the displayed row, including the author
prefix. Adapters can keep a pending anchor across an empty initial publication.

The portable UI companion supply was independently generated twice with
`apptraverse_chat_apple_ui_exporter --companion-supply <output>`. Both files
had SHA-256 `e9db2ee861727879ad1bd08dfecbe40fb402c511c17ca233a88b374a6d8b9231`.

The Win32 x64 Debug fixture passed with real HWND controls and local peers.
It checked host and client endpoint visibility, control layout and accessible
labels, bidirectional send, Enter from the composer, and LOCAL appearance
and maximization after reopening. Rejoining the original host restored the
initial visible transcript line after the snapshot arrived.
The headless GUI model test passed and loaded the older embedded S0 supply.
The same grouped control model passed the Linux native and desktop suites.
On Windows the SharedNode headless target passed 8 tests, including the
three-peer and native serialization checks. Desktop acceptance passed
SharedSync, RAM chat and the Win32 test. The GUI LOCAL checkpoint test passed
separately. The ordinary Windows entry point compiled with MSVC. This run
linked and executed the local fixture.

## Browser checks

Chrome 159.0.8154.112 ran the Debug WASM fixture over loopback. Both roles
joined and exchanged Unicode messages. The run checked the native DOM
layout, keyboard and caret, English and Russian accessible labels,
system themes and forced colors, Copy feedback and small-viewport scrolling.
Explicit Dark covered the full viewport under a light OS and remained active
after reload. Forced colors kept the browser's system palette.
The anchor survived a remote append and a remount of the real transcript
presenter. Reload verified IDBFS appearance restoration and a fresh working
host session. The fixture's in-memory peer is scoped to one page instance.

```powershell
cmake --build C:/cpm-cache/shared-chat-canon-web-local --parallel 1 --target apptraverse_shared_chat_web_fixture
python tools/serve_wasm.py C:/cpm-cache/shared-chat-canon-web-local/test-artifacts/shared-chat-web --port 18897
python tools/shared_chat_web_local_test.py --url http://127.0.0.1:18897/ --evidence-dir .artifacts/web-canon
```

An isolated client page repeated the earlier scenario on the `49facccc`
Debug WASM fixture after the first acceptance run timed out on the complete
host UID. All 36 native browser input events arrived in order. All runs
eventually connected and delivered a control message to the local peer.

| Input | Enter to visible room-search status | Visible search to connected status | Start of input to connected status |
| --- | ---: | ---: | ---: |
| 36 fast keys, first run | 31.19 s | 0.85 s | 32.22 s |
| 36 fast keys, second run | 30.98 s | 0.88 s | 32.00 s |
| 36 keys with 45 ms requested spacing | 35.95 s | 1.43 s | 42.19 s |
| Full UID via one paste-style input event | 2.65 s | 1.18 s | 3.88 s |

Each fast run recorded 37 browser main-thread long tasks between Enter and
the visible room-search status. The paste run recorded two. The repeated
30-second fixture deadline therefore expired while the Debug input and
publication path was still processing its work. Nothing in the fixture
requested an external host. A separate Chrome CPU profile of the fast input
sampled 27.76 seconds under structural publication and presenter updates.
Browser geometry reads in `getBoundingClientRect` accounted for 7.03 seconds
of self time and `ApptraverseMeasureDesktopControlIndex` for 3.08 seconds.
The renderer spent this time applying repeated edits before the room search.

The chat's Web presenter now keeps the latest native edit while the model
acknowledges an earlier edit. Enter and button activation submit any pending
text before the ordinary model command. Incoming publications and presenter
remounts preserve the local draft and selection until the latest edit takes
effect in the model. The adapter applies the same input policy in the
shipping entry point and the local fixture. The restored LOCAL profile
continues to hold appearance preferences, and each cold page keeps its own
in-memory chat session.

On the updated Debug WASM fixture, all 36 fast native input events arrived
and two edits reached the model, carrying the first character and the full
UID. Chrome recorded three long tasks before the visible room search. The
fixture connected and delivered the control message to its in-memory peer.

| Input after the fix | Enter to visible room-search status | Visible search to connected status | Start of input to connected status |
| --- | ---: | ---: | ---: |
| 36 fast keys | 1.91 s | 0.75 s | 2.73 s |
| 36 keys with 45 ms requested spacing | 1.60 s | 1.12 s | 5.52 s |
| Full UID via one paste-style input event | 1.44 s | 0.71 s | 2.16 s |

The full Chrome suite passed four-key entry, trusted clipboard paste, all 36
individual keys, Enter, button submission of the latest draft, a new draft
typed during the preceding send, presenter remount with pending text and
selection, and a cold reload followed by exchange.
The production Web entry point passed Emscripten syntax checking. The
timed browser runs used the Debug fixture and its loopback memory adapter.

## Android ARM32 handoff

The Debug native library and both APKs built successfully for `armeabi-v7a`.
Android build tools verified the fixture package
`com.apptraverse.sharedchat.fixture`, activity
`com.apptraverse.sharedchat.MainActivity`, minimum API 24 and target API 34.
The test package targets only the fixture. The available Android 34 emulator
exposed x86-64 and ARM64, so the Galaxy A01 runtime check was left to its owner.
Both APK signatures passed Android `apksigner verify --min-sdk-version 24`.
The first build installed on the Galaxy A01. Its `fixture_join` run reached
the enabled Join button and failed the invite visibility assertion while the
device was locked. The tag and model role of field 103 match in the source.
The fixture reads the button's enabled flag and the invite field's visibility
separately. On the unlocked Galaxy A01 the integrated ARM32 build from
`95b2edcf94808a2d683d33c381614a9fdeb1ee60` passed all five instrumentation
modes. Each printed its own PASS and returned `INSTRUMENTATION_CODE: -1`.
`fixture_host` and `fixture_join` used a local peer. The cold test ran
`local_prepare`, stopped the fixture process, and checked its UID and new PID
in `local_verify`. With a separate Russian USER and dark Android LOCAL,
`local_localized_layout` checked the visible localized menu, single-line
Send button and full status text before scrolling.

The following artifacts are the rebuild from the grouped-reflection source
at `1a831332`. Their local directory is
`.artifacts/android-canon/apks-reflection-group`. The already-installed
initial application APK was retained with SHA-256
`569a8c9748f116bd2e09a3a20fc5751b8cbf941561e66b628253e3d64c0b1076`.

| APK | Bytes | SHA-256 |
| --- | ---: | --- |
| `sharednode-chat-local-fixture-armeabi-v7a.apk` | 4,846,274 | `560e7c464adc087eb3524243a061d2dd11eeae3f736322068756753171bb2623` |
| `sharednode-chat-local-fixture-arm-androidTest.apk` | 26,358 | `2da1913c80848cd98c03da8fd4a72a1e2178eff0e6a4967f67150253f4629ee3` |

Build from `examples/shared_node_chat/android` with the pinned dependency
cache, JDK 20 and the Android NDK. The native compile reused the configured
`app/.cxx/Debug/1f394h1l/armeabi-v7a` tree.

```powershell
cmake --build app/.cxx/Debug/1f394h1l/armeabi-v7a --target shared_chat_android --parallel 2
.\gradlew.bat --offline --max-workers=1 --no-daemon -PchatAbis=armeabi-v7a -PchatLocalFixture=true "-Papptraverse.cmakeInitialCache=<worktree>/.artifacts/android-canon/local-cache.cmake" :app:assembleDebug :app:assembleDebugAndroidTest
```

The final app used a fresh `:app:packageDebug --rerun` with the same Gradle
options. This repacked the already-built native library.

Install both APKs with `adb -s SERIAL install -r <apk>`. Then run:

```sh
adb -s SERIAL shell am instrument -w -r -e mode fixture_host -e profile canon_host com.apptraverse.sharedchat.fixture.test/com.apptraverse.sharedchat.GenericChatInstrumentation
adb -s SERIAL shell am force-stop com.apptraverse.sharedchat.fixture
adb -s SERIAL shell am instrument -w -r -e mode fixture_join -e profile canon_join com.apptraverse.sharedchat.fixture.test/com.apptraverse.sharedchat.GenericChatInstrumentation
```

Use unused profile names for each run. The `local_prepare` and `local_verify`
modes cover the cold LOCAL case. Force-stop the fixture between those modes
and pass the prepare run's printed `expectedUid` and `oldPid` to verify.

## Platform matrix

| Platform | App path | Evidence from this audit |
| --- | --- | --- |
| Windows x64 | Win32 | Debug native local fixture and headless suites passed. Ordinary entry point compiled. |
| Linux x64 | GTK | Debug native X11 and Wayland, SharedSync and RAM passed. Cold maximization, unmaximize and legacy LOCAL passed. Release remains unverified. |
| Web | Emscripten/DOM | Debug local WASM fixture passed in Chrome, including fast full-ID input, paste, pending draft and transcript remount, and cold LOCAL restore. Performance timings use the in-memory peer. |
| Android ARM32 | Android native views | Physical Galaxy A01 passed both roles, cold preparation and restore, and localized layout at `95b2edcf`. |
| macOS | SwiftUI | [Apple acceptance](shared-node-chat-apple-s0-2026-12-19.md) covers native host, client, cold restart and USER transfer. |
| iOS | SwiftUI | [Apple acceptance](shared-node-chat-apple-s0-2026-12-19.md) records physical launch and large-text Join. On-device XCTest input remains unverified. |
