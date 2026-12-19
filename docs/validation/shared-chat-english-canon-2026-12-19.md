# SharedNode Chat English canon audit

The baseline is AppTraverse `d53afc86c42e7e5b39ad455d260aadd50156b843`.
The audited application is `examples/shared_node_chat`. The audit uses
[ApplicationCanon](../architecture/ApplicationCanon.md),
[PrefabAndClone](../architecture/PrefabAndClone.md),
[UIArchitectureCanon](../architecture/UIArchitectureCanon.md),
[UIComponentCanon](../architecture/UIComponentCanon.md),
[UIBehaviorContracts](../architecture/UIBehaviorContracts.md), and
[DistributionCanon](../architecture/DistributionCanon.md).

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

The shared chat domain still constructs its wire-visible Events directly in
`src/chat_session.cpp`. This audit changes the application UI's Event path.
Converting the shared domain needs a coordinated wire and native-supply review
because the same implementation serves other consumers. Windows also has a
pre-existing, separately defined LOCAL maximization Event.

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
the private X11 session. The Linux LOCAL object currently records the normal
frame and monitor. The GTK presenter does not save or restore maximization.

Both GTK backends verified follow-latest, no viewport jump upon receipt,
and restoration after closing a client and rejoining a live host. The
restarted client began with an empty transcript, loaded only its LOCAL anchor
and resolved the anchor against the host's history snapshot. X11 also used
native keyboard events. Wayland exercised native entry activation and focus
without injecting compositor-global key events.

```sh
unshare -Urn python3 tools/run_chat_acceptance.py --desktop-only --build-dir /home/nickc/chat-canon-linux-1219/build
```

The current Linux runner passed SharedSync, the RAM chat test and the
X11 native fixture. The separate WSLg Wayland fixture passed using
`GDK_BACKEND=wayland` on the same Debug build. Linux Release is unverified.

Apple adapters can read `ChatUi::TranscriptScroll()`, resolve the row with
`ChatUi::ResolveTranscriptScroll()`, and submit an observation via
`Session::Proxy().Invoke(RootId(), &ChatUi::ObserveTranscriptScroll, anchor)`.
The native offset is measured in the displayed row, including the author
prefix. Adapters can keep a pending anchor across an empty initial publication.

The portable companion supply was independently generated twice with
`apptraverse_chat_apple_ui_exporter --companion-supply <output>`. Both files
had SHA-256 `c306deb7ab86a2cf0bcde797591388cc9bef01cf26c4dcacda9cd99a0abd235e`.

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

The initial Debug run timed out after sending the entire host UID as
individual synthetic keystrokes. The passing run exercised four keystrokes,
paste of the complete UID and Enter on the native input. Sustained typing
throughput and the production SDK link were outside the passing run.
The production entry point passed Emscripten 3.1.64 syntax checking.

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
separately. The retry with the screen unlocked is pending.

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
| Linux x64 | GTK | Debug native X11 and Wayland, SharedSync and RAM passed. GTK maximization restoration and Release remain unverified. |
| Web | Emscripten/DOM | Debug local WASM fixture passed in Chrome. Cold page reload verified appearance. Transcript restoration was verified on presenter remount. |
| Android ARM32 | Android native views | Fixture APKs built and signed. Initial artifacts installed on Galaxy A01. Native acceptance pending an unlocked-screen run. |
| macOS | SwiftUI | Separate Apple owner. No native run in this audit. |
| iOS | SwiftUI | Separate Apple owner. No native run in this audit. |
