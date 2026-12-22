# WindowCatalog Apple conformance review

Baseline `d53afc86c42e7e5b39ad455d260aadd50156b843`. Desktop composition
was compared with the common graph and Windows presenter on that revision.
The integrated Apple build uses common staging `8dd21b96b39f8847dae4875b733ebc1829a717b9`.

| Surface | Controls and ownership |
| --- | --- |
| macOS and Windows main | Window 2 and presenter 3 own list 5001 and Add, Open, Delete 5002–5004. The buttons are trailing in the wide layout and below the list in the narrow layout. Theme and Language belong to the catalogue window. Its context menu contains Automatic, Horizontal, Vertical and Reset Layout. |
| macOS and Windows child | Child prefab 15 and presenter 16 produce an independent native window with system Close and a single trailing fullscreen action 5300. The child has no catalogue list or Add, Open and Delete controls. F11 toggles fullscreen in the focused window. Escape exits fullscreen. |
| iOS main | The shared list and three catalogue actions. One gear opens Settings with Theme, Language and Done. The list and actions adapt to the safe-area viewport. |
| iOS child | One Close control at the bottom (5006). The mobile page ring and shell own navigation. |

On Mac the application menu now shows Theme and Language when the catalogue
has focus. The in-window fullscreen action owns F11, and the host routes
Escape to the active fullscreen scene. The debug distiller builds the same
Mac supply as a separate executable. On iOS the Settings lifecycle command
clones a typed lazy event prefab from BACKING and commits to LOCAL with the
existing S0 representation.

The common staging revision authors eight typed lazy event prefabs and
standardizes the child clone path. The Apple port uses that shared graph.
The iOS Settings prefab has its own supply entry and does not change the
serialized Settings state.

The later canon clarification in `16c18d55` makes native window state a LOCAL
responsibility. On the iPhone-tested baseline `8dd21b96`, native stacking and
the open flags still had the catalog's USER owner. The shared headless suite
already combined imported USER with a second device's LOCAL preferences in
`TestUserImportPreservesDormantLocalWindowState`.

The follow-up shared graph `1e2f48648ede31f47a4f3e91c42df0a7a9af674e`
and Apple integration `713e0ac59379964d1c982be53a36bccfe4f4e76c` author
LOCAL presentation root 33. Selection, open windows, stacking and measured
viewports follow that root. iOS uses the shared typed Settings prefab at
constant identity 900. The Mac and iOS exporters generate platform-specific
BACKING for the revised S0 shape.

| Layer | Authored WindowCatalog ownership |
| --- | --- |
| USER | Catalog root 1 and portable catalogue entries. |
| LOCAL | Device root 23 and presentation root 33. The presentation Events materialize selection, visibility, stacking and measured viewports here. |
| BACKING | The initial graph and lazy Event prefab table 24 with entries 25–32. The iOS exporter also includes Settings prefab 900. |

The macOS header for the revised S0 graph has SHA-256
`2c29bbaf570ba8fe44e9f5160bd045736bdc0b2cbc3f6df546302c69b87c89ce`.

## macOS

macOS 13.7.8 on Intel built the Debug application, embedded consumer and
native fixtures from common staging. The embedded header has SHA-256
`a851854965c582ee9ce256895fa8be6acaaf30d64ffeca5b57362a1b5ed7bacd`.
The headless WindowCatalog test (643.81 s), the macOS backend lifecycle test
(2.37 s after the final SwiftUI rebuild) and all three native composition
phases passed. The embedded consumer contains no distillation or fixture switch.
The headless suite exercises typed event clones, replay and the shared
mobile viewport and Close command as well as desktop state.
Debug and embedded seed created independent main and child windows. Cold
start restored the same child holder and both control sets. Every phase
saved separate USER and LOCAL stores.

The composition fixture exercised the mounted SwiftUI windows through their
presenters. The follow-up captured the native main and child windows before
and after a cold start. The child has one fullscreen action. The main window
also has the list and its three catalogue actions. In all three phases a
native resize to 310 points put the actions below the list and the original
frame restored its original viewport.

The menu projection uses key-window notifications from the existing native
host. SwiftUI renders the menus, and both menus use the shared graph commands.
The interactive test verified the main control set and wide native resize.
A system notification held foreground focus on the final interactive attempt,
which stopped before the native menu and keyboard assertions.

```sh
cmake --build build/macos-debug --parallel 3 --target \
  apptraverse_export_window_catalog_macos macos_window_catalog_demo \
  macos_window_catalog_demo_load_only apptraverse_macos_window_catalog_acceptance_debug \
  apptraverse_macos_window_catalog_acceptance_load_only \
  apptraverse_macos_ui_backend_lifecycle_test apptraverse_window_catalog_headless_test
ctest --test-dir build/macos-debug --output-on-failure \
  --timeout 3600 \
  -R '^(apptraverse_macos_ui_backend_lifecycle_test|apptraverse_window_catalog_headless_test)$'
```

```sh
tests=build/macos-debug/tests
"$tests/apptraverse_macos_window_catalog_acceptance_debug" --composition-only \
  --state-dir "$EVIDENCE/debug-profile" --artifacts "$EVIDENCE/debug-frames"
"$tests/apptraverse_macos_window_catalog_acceptance_load_only" --composition-only \
  --state-dir "$EVIDENCE/embedded-profile" --artifacts "$EVIDENCE/embedded-frames"
"$tests/apptraverse_macos_window_catalog_acceptance_load_only" --composition-only --cold \
  --state-dir "$EVIDENCE/embedded-profile" --artifacts "$EVIDENCE/embedded-frames"
```

## iOS

Xcode 15.2 built the Intel Simulator Debug application, the embedded consumer
and both native fixtures with the iOS 17.2 SDK. It also built the ARM64 Debug
application, embedded consumer and fixtures with the iPhoneOS 17.2 SDK.
Both builds generated the same embedded header with
SHA-256 `38888069ee9ccee91cc8f4041ecd3675cd704d4c10e9d616a356369e966a8fe7`.
Independent export reproduced it, including the eight common Event prefabs
and the iOS Settings event prefab.

The dedicated Simulator stopped before launching the staged fixtures. Its first
install stalled. After a targeted shutdown, CoreSimulator listed the iOS 17.2 image as
ready and verified but refused to boot the device with runtime match error 401.
Both acceptance bundles were absent from the Simulator after the attempt.

The physical acceptance succeeded on the USB-connected iPhone 11 Pro running
iOS 18.5. The ARM64 fixture build started from Apple commit
`a6ee052cf817429d33fa3a9a1337a50846a4fcbc` on common graph `8dd21b96`.
The later shared S0 split at `1e2f4864` has a different supply and profile contract.
Debug and embedded seed each passed 28 checkpoints. The embedded
cold run passed six checkpoints, including restoration of the active page,
localized control ownership and the Settings sheet. The runner saved each
result before uninstalling the dedicated test bundle. CoreDevice timed out
on recursive screenshot-directory copies, so the physical evidence contains
result files and copy logs. The Simulator's separate OS background-switch
scenario remains blocked by the runtime.

```sh
cmake --build build/ios-simulator-debug --parallel 3 --target \
  apptraverse_ios_window_catalog_acceptance_debug apptraverse_ios_window_catalog_acceptance_load_only
cmake --build build/ios-simulator-debug --parallel 2 --target \
  ios_window_catalog_demo ios_window_catalog_demo_load_only
python3 scripts/test_ios_window_catalog.py --build build/ios-simulator-debug \
  --device "$SIMULATOR_UDID" --artifacts "$EVIDENCE"
cmake --build build/ios-device-debug --parallel 2 --target \
  apptraverse_ios_window_catalog_acceptance_debug apptraverse_ios_window_catalog_acceptance_load_only \
  ios_window_catalog_demo ios_window_catalog_demo_load_only
python3 -B build/ios-device-debug/run_catalog_physical_canon.py --device-name "$DEVICE_NAME" --execute
```

## Desktop and mobile coverage at `8dd21b96`

| Backend | Coverage in this review |
| --- | --- |
| Windows | Source comparison against the shared graph and native presenter. |
| Linux | Separate backend review. |
| macOS | Debug and embedded builds, shared headless and Mac lifecycle tests, native main and child composition and resize, embedded cold restart. |
| Web | Separate backend review. |
| Android | Separate backend review. |
| iOS | Simulator and ARM64 builds. Physical Debug, embedded seed and cold acceptance passed. Simulator launch blocked by CoreSimulator. |

## Current split S0 verification

**PASS on macOS.** Native embedded seed and cold restart on `713e0ac5`
each passed seven checkpoints. The cold run restored the child holder,
verified both control sets, and captured the rendered 310-point layout and
the independent child. The load-only application rejected an earlier
synthetic profile with `unsupported WindowCatalog LOCAL prototype partition`.
Both copied `user.bin` files retained their SHA-256 fingerprints. The Mac GUI
slot was released at 19:37 PST on December 19.

**PASS headless on the split S0.** Both CTest targets passed. The WindowCatalog
suite took 707.68 seconds and the backend lifecycle test took 5.60 seconds.
The model coverage includes typed clone ownership, replay, cold restart, and
combinations of donor USER with independently saved receiver LOCAL. The
executed headless binary has SHA-256
`92caf225cfdcebe923589648ff94fa0f29155f4f0ceb956646932d0cdcda829a`.

macOS recorded the following image UUIDs during the native runs. The
confirmation relink preserved both UUIDs. These SHA-256 values are for the
retained files after that relink. The source commit of both builds is
`713e0ac59379964d1c982be53a36bccfe4f4e76c`.

| Artifact | Mach-O UUID | SHA-256 after the confirmation relink |
| --- | --- | --- |
| `apptraverse_macos_window_catalog_acceptance_load_only` | `0EAE2DDF-7599-3A08-861E-577920631B06` | `f542ef9604715eadd536c118e0f56d2711adf0d4bc2c4dd2a9ba0f9b5adfd156` |
| `macos_window_catalog_demo_load_only` | `BDFCC48E-8F45-3AF0-90A1-432F32EB6ADD` | `a79be6620dc6766b6352d8ebc19446385242bcf69b62ba4aff08b68cd0ef6e3d` |

**PASS for ARM64 compilation checks.** The iPhoneOS 17.2 Ninja commands for
the iOS Debug composition, shared iOS bridge and embedded composition all
passed Clang `-fsyntax-only`. The load-only include trace confirmed the fresh
iOS header. Independent exports matched byte for byte. The header SHA-256 is
`08b864c94ed0b70aecbf487d03464713e8cbbba93843b5d76d68358271e79196`.
The wired device results reported above refer to common graph `8dd21b96`.

```sh
cmake --build build/macos-debug --parallel 3 --target \
  apptraverse_window_catalog_headless_test apptraverse_macos_ui_backend_lifecycle_test \
  apptraverse_macos_window_catalog_acceptance_load_only macos_window_catalog_demo_load_only \
  apptraverse_export_window_catalog_ios
ctest --test-dir build/macos-debug --no-tests=error --output-on-failure --timeout 3600 \
  -R '^(apptraverse_macos_ui_backend_lifecycle_test|apptraverse_window_catalog_headless_test)$'
```

The current native `--composition-only` seed and `--cold` invocations used
the same embedded fixture and a fresh profile under
`build/macos-debug/window-catalog-audit/s0-native.BCWHGZD5`. That directory
contains the native logs, screenshots, refusal log and exported supplies.
The original and rewritten ARM64 compiler commands and include trace are
under `build/ios-device-debug/window-catalog-s0-arm64-syntax.x0m6a0uK`.
`artifact-identities.txt` records the full source commit, running-image UUIDs
and preserved file digests. The load-only executable passed the boundary scan
for graph authoring symbols and fixture switches.

| Remaining native check | Status |
| --- | --- |
| macOS menu and F11/Escape dispatch | BLOCKED at key-window acquisition with System Notification Center in the foreground. |
| iOS Simulator launch | BLOCKED, CoreSimulator runtime error 401. |
| Apple list scroll restoration on the original fixture | The physical iPhone run covered active-page restoration. The LOCAL list-anchor follow-up is recorded below. |


## LOCAL list-anchor follow-up

The shared scroll contract is at
`dff256654847305a00c9a20680c00d9a2c29e5af`.
The Apple adapters and fixture changes are at
`2bb428fff3c9eaa2f9cec3b194790df930fdb3ae`.

The Apple bridge publishes the model's optional scroll anchor and reports the
stable identity of the first visible row with the clipped offset in logical
points. An absent row after a USER transfer uses a temporary presentation
fallback and retains the LOCAL reference. The adapters suppress observation
during programmatic placement and drop commands from detached controls.
The opt-in lists use a SwiftUI lazy scroll layout for within-row placement.
On macOS, native testing showed that the initial SwiftUI List adapter did not
publish the wheel-induced position. The opt-in SwiftUI scroll layout retains
the catalog's selection, keyboard navigation and activation. Other macOS
lists keep the standard SwiftUI List.

| Verification | Result |
| --- | --- |
| macOS Swift host and headless adapter test source | PASS, x86_64 typecheck with deployment target macOS 13. |
| macOS Objective-C++ bridge | PASS, compiler syntax check with SDK 14.2. |
| iOS Swift host and acceptance fixture source | PASS, arm64 typecheck with SDK 17.2. |
| iOS Objective-C++ bridge | PASS, arm64 compiler syntax check with SDK 17.2. |
| Integrated iOS host | PASS, separate arm64 typecheck of `e72a8e218c8dc94b913eb7ec77e9b39402a359f4` from an extracted Git snapshot using its Apple sources and bridge headers. |
| macOS BACKING | PASS, generated by the standalone exporter. The embedded header contains LOCAL root 33 and immutable scroll Event prefab 34. |
| iOS BACKING | PASS, generated by the macOS host exporter for the iOS graph. The embedded header contains the same LOCAL root and Event prefab. |
| WindowCatalog model headless | PASS, 1/1 in 524.89 s. |
| macOS SwiftUI adapter lifecycle headless | PASS in 6.02 s, including scroll projection and a stale command after detach. |
| macOS embedded S0 persistence boundary headless | PASS in 151.79 s, including nonzero offsets on cold restore, LOCAL retention across USER transfer, missing-reference recovery, and deletion. |
| Mounted macOS SwiftUI list and iOS gestures | Follow-up scenarios are recorded in the mounted scroll regression below. |

```sh
cmake --build build/macos-debug --parallel 1 --target \
  apptraverse_window_catalog_headless_test apptraverse_window_catalog_macos_embedded_supply \
  apptraverse_export_window_catalog_ios
build/macos-debug/examples/window_catalog/ios/host_export/apptraverse_export_window_catalog_ios \
  build/macos-debug/windowcatalog-apple-scroll-20261219/ios-backing
ctest --test-dir build/macos-debug --no-tests=error --timeout 3600 --output-on-failure \
  -R '^apptraverse_window_catalog_headless_test$'
cmake --build build/macos-debug --parallel 1 --target \
  apptraverse_macos_window_catalog_user_persistence_boundary_test \
  apptraverse_macos_ui_backend_lifecycle_test
ctest --test-dir build/macos-debug --no-tests=error --timeout 3600 --output-on-failure \
  -R '^apptraverse_macos_(window_catalog_user_persistence_boundary|ui_backend_lifecycle)_test$'
```

The local compiler commands and logs are under
`build/macos-debug/windowcatalog-apple-scroll-20261219`. The generated
macOS header under `examples/window_catalog/macos/generated_distilled`
in the build has SHA-256
`64d3d879e2a3f74435b06d59a2d0c0fee8901e3839141a4b84d89351550466e9`.
The iOS header under the log directory's `ios-backing` has SHA-256
`84b9b67d68ca6b6ece9d4ea8b7747d427c19265d001ae8621728ae4611dc56ca`.

### Physical iPhone preflight on December 20

| Check | Result |
| --- | --- |
| USB and development access | PASS on iPhone 11 Pro with iOS 18.5. CoreDevice reported a wired tunnel, Developer Mode and DDI services enabled. Its lock-state request reported `passcodeRequired: false` and `unlockedSinceBoot: true`. |
| Dedicated test signing | PASS. The existing acceptance provisioning profile covers the phone and a valid local signing identity. |
| Dedicated test installation | Absent. The bundle-filtered CoreDevice query returned no apps on retry after the initial 15-second timeout. |
| Current ARM64 Debug fixture | BLOCKED. The available Debug and embedded acceptance executables were built from `a6ee052c` with common graph `8dd21b96`. Both predate the LOCAL scroll change. The incremental embedded fixture dry run scheduled 39 steps, including C++ and Swift compilation. Compilation was deferred while the Mac was running other jobs. |
| Mounted scroll and cold restart | BLOCKED. The fixture source checks the new adapter with a fake sink. The existing XCTest swipes between pages on the ordinary app. There is no prepared isolated native test for the overflowing catalog list. |

The native scenario requires enough rows to overflow the catalog viewport,
a drag that leaves a partially visible top row, and a background checkpoint
followed by process termination and a cold launch in the same isolated test
profile. Compare the row identity and clipped offset before and after launch.
This preflight made no installation or profile changes.

```sh
xcrun devicectl list devices --timeout 15
python3 -B build/ios-device-debug/run_catalog_physical_canon.py --device-name "$DEVICE_NAME"
ninja -C build/ios-device-debug -n apptraverse_ios_window_catalog_acceptance_load_only
```

The local evidence is under `build/macos-debug/windowcatalog-apple-scroll-20261219`
in `iphone-physical-*.log`.

### Mounted scroll regression

**PASS on macOS.** A native scroll wheel moved the list to position 112
points. LOCAL recorded row 839601287 with a 16-point offset. The cold
process restored the same viewport, row and offset. It first placed the
row at position 96, then moved the native clip to position 112. Both phases
completed model teardown and saved separate USER and LOCAL files.
The log, fixture profile, and screenshots are under
`build/macos-debug/windowcatalog-macos-native-scroll/20261220-011828-c1b61577`.

The macOS fixture uses an isolated USER and LOCAL profile, seeds 18 rows
through the catalog actions, reduces the height of the test window, and sends
a pixel scroll-wheel event to the mounted SwiftUI list's native scroll view.
It measures the clip position in the native window and records the first
partially visible row and its nonzero offset as published by the model.
The cold process checks the same anchor and a native position within two points.

```sh
nice -n 17 cmake --build build/macos-debug --parallel 1 --target \
  apptraverse_macos_window_catalog_acceptance_load_only
cmake -DSCROLL_ONLY=ON \
  -DLOAD_EXE="$PWD/build/macos-debug/tests/apptraverse_macos_window_catalog_acceptance_load_only" \
  -DARTIFACT_ROOT="$PWD/build/macos-debug/windowcatalog-macos-native-scroll" \
  -P tests/macos_window_catalog_acceptance.cmake
```

### Localized macOS list actions

The shared macOS host uses standard accessibility actions without a named
English action on list rows. In the catalog, the row's default action selects
it and the model supplies the localized Open button for activation. The
standard SwiftUI List's row action uses the default activation and retains
native List selection.

**PASS for the mounted selection and activation paths.** In a fresh Russian
catalog, the selection binding selected a closed row and activating the
mounted `Открыть` button opened that row's window. The backend lifecycle
test also passed in 2.33 s. **BLOCKED for dispatching AX Press itself.**
The in-process accessibility tree returned no SwiftUI row, and the external
command-line AX probe had no Accessibility permission. The fixture reported
the blocked AX step and exercised the bindings used by the actions. Its log
is under
`build/macos-debug/windowcatalog-apple-scroll-20261219/macos-localized-action-proof.16ONkX4J`.

```sh
nice -n 12 cmake --build build/macos-debug --parallel 1 --target \
  apptraverse_macos_window_catalog_acceptance_load_only apptraverse_macos_ui_backend_lifecycle_test
build/macos-debug/tests/apptraverse_macos_window_catalog_acceptance_load_only \
  --catalog-accessibility-only --state-dir "$EVIDENCE/profile" --artifacts "$EVIDENCE/frames"
```

### iPhone mounted scroll regression

**PASS for ARM64 Debug build, signing, installation and process launch** on
the USB-connected iPhone 11 Pro with iOS 18.5. The embedded fixture build
completed all 39 incremental steps and the separately signed XCTest runner
used `org.apptraverse.WindowCatalog.ios.scrolltests.xctrunner`. The installed
ViewerQA runner used the shared XCTest identifier, so it was left intact.

**BLOCKED for the gesture and cold scroll assertion.** Both physical attempts
started the dedicated XCTest runner. XCTest returned
`com.apple.dt.XCTest.XCTFuture Code=1000` with
`Timed out while enabling automation mode` before the test case began. The
second attempt also launched the WindowCatalog fixture directly through
CoreDevice before starting XCTest. Both attempts removed the dedicated app
and runner after collecting the result bundle. The installation used a fresh
test profile for each launch.

The exact commands, harness and XCTest logs, and result bundles
`MountedScroll.xcresult` and `MountedScroll-Retry.xcresult` are under
`build/macos-debug/windowcatalog-apple-scroll-20261219/iphone-mounted-scroll.uBANv5Ky`.

The iOS XCTest launches the dedicated `org.apptraverse.WindowCatalog.ios.acceptance.debug`
fixture, creates a catalog that overflows the viewport and drags the list with
a touch gesture. It measures the clipped offset through the accessibility
geometry, backgrounds and terminates the process, and relaunches with the
same isolated run ID. It compares the first visible row and offset with the
same two-point tolerance and keeps screenshots in the result bundle.

```sh
nice -n 15 cmake --build build/ios-device-debug --parallel 1 --target \
  apptraverse_ios_window_catalog_acceptance_load_only
xcodebuild -project "$DEVICE_TEST_PROJECT" -scheme AppTraverseIosUi \
  -destination "id=$IPHONE_UDID" -configuration Debug -jobs 1 -parallel-testing-enabled NO \
  -derivedDataPath "$RUNNER_BUILD" -allowProvisioningUpdates \
  PRODUCT_BUNDLE_IDENTIFIER=org.apptraverse.WindowCatalog.ios.scrolltests build-for-testing
TEST_RUNNER_APPTRAVERSE_TEST_CATALOG_SCROLL=1 xcodebuild \
  -xctestrun "$XCTEST_RUN" -destination "id=$IPHONE_UDID" \
  -parallel-testing-enabled NO -test-timeouts-enabled YES \
  -maximum-test-execution-time-allowance 420 \
  -only-testing:AppTraverseIosUi/AppTraverseIosUi/testWindowCatalogMountedScrollRestoresAfterColdLaunch \
  -resultBundlePath "$RESULT_BUNDLE" test-without-building
```

For the iOS command, use a signed ARM64 XCTest runner and sign the embedded
fixture with the dedicated acceptance bundle identifier and its development
profile. The fixture's `--mounted-scroll` switch disables the built-in
scenario only in the test bundle. XCTest selects a fresh `--run-id` and
retains it across the two launches.
