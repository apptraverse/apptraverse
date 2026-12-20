# WindowCatalog and MinimalApp Apple main verification, December 20, 2026

The starting revision was `ab403f42c8819522146057196774de33f5208c19`.
The follow-up was integrated onto upstream
`0b656c3df341ff761f42ae6900c540deb7385996`, which includes a separate
change to Aether pointer cycle collection. The Debug builds used its
patched dependency in a caller-owned source directory.
The WindowCatalog change and acceptance sources are in
`29d395008b537ad9b562174e7e203e5635a9a083`.
The checks used Debug fixtures, matching S0 BACKING and freshly isolated
profiles. The previous Apple verification and its limitations are recorded
in the [December 19 report](window-catalog-apple-canon-2026-12-19.md).

## iOS infrastructure

| Check | Result |
| --- | --- |
| Physical iPhone 11 Pro, iOS 18.5 | CoreDevice saw the paired USB phone with Developer Mode enabled. A dedicated XCTest runner reproduced `XCTFuture Code=1000` about 60.28 seconds after runner startup, with `Timed out while enabling automation mode`. The diagnostic launch used no WindowCatalog installation and stopped before the test body. Xcode reported 256.457 seconds of test setup and teardown. |
| Physical XCTest initialization after owner action | After the owner confirmed the phone was ready and unlocked, the repeat reached the selected XCTest method. Its scenario was intentionally skipped in this infrastructure-only run, and Xcode exited successfully. CoreDevice reported `localNetwork` for this attempt. |
| iOS 17.2 Simulator | A fresh iPhone 15 fixture failed in both `simctl boot` and `simctl bootstatus -b` before any app installation. The same failure occurred on an iPhone SE in a private device set and on a new iPhone 15 after host load subsided. CoreSimulator reported NSPOSIX error 60 with SimLaunchHostService code 4, `could not bind to session`. The filtered host log reported bootstrap error 1102 for the first iPhone 15 fixture. The runtime inventory reported the image Ready. Its signature verification timed out after 150 seconds. |
| Dedicated XCTest runners | The ARM64 iPhone and x86_64 Simulator Debug test targets built. The physical runner used its own bundle identifier and the local development profile. |
| iOS Swift host and app-side fixture | Both iPhoneOS and iPhoneSimulator Debug Swift static-library targets built from the current worktree changes. This verifies the native SDK compilation boundary. |
| Test fixture file transfer | An isolated Foundation replay of the fixture helper seeded only USER, imported the donor's changed USER and verified the recipient LOCAL bytes stayed identical before model startup. |

The initial real-gesture run used the earlier Debug artifact built from
`122e675f83322eb0ba28df6efa49abf070390241` for the iOS sources. XCTest
entered the scenario, seeded the catalog and performed the drag. The first
post-drag measurement failed when a lazily mounted row disappeared while
XCTest traversed the indexed query results. The current test measures the
viewport and rows from one [XCTest hierarchy snapshot](https://developer.apple.com/documentation/xcuiautomation/xcuielementsnapshotproviding/snapshot%28%29).
The initial gesture and measurement failure are in
`ios-xcui/previous-baseline-20261220-035211/WindowCatalog.xcresult`.

The next run measured an 11-point offset after a native drag. After the
Home input XCTest did not report the suspended process state within 30
seconds. The test now checks the actual background phase and waits for the
fixture's acknowledgment that the model completed the save before it
terminates the process. The gesture and timeout from the earlier runner are in
`ios-xcui/previous-snapshot-20261220-040820/WindowCatalog.xcresult`.

An instrumented one-row control on the same physical phone confirmed the
production save path. At 04:43 PST, XCTest tapped Add, swiped back to the
catalog and pressed Home. The fixture observed the model's save exit code
`0`, the actual UIKit background state and a durable checkpoint receipt.
CoreDevice copied 1,436 bytes of USER and 401 bytes of LOCAL out of that
isolated profile before the process was stopped. The control links the earlier
runtime and embedded S0 to the current diagnostic fixture. It checks the
background save boundary. The mounted cold-scroll and USER transfer have their
own native scenario.
Evidence is under `ios-xcui/checkpoint-diagnostic-20261220-044345/`.

The full control with 24 open child pages plus the catalog reached row `4210695519` at an
11-point clipped offset. Its iOS app and scene reached the background,
and the production host recorded deactivation. The save result remained
unset for 12 seconds and CoreDevice confirmed that both profile files were
absent. The cold launch required the missing checkpoint receipt and failed
before restoring the list.
Evidence is under `ios-xcui/checkpoint-control-20261220-044614/`.

The persistence path ran a separate serialization walk for each open child,
the main window and the catalog root. On mobile, each loaded Close control
references the catalog. Each of those walks could revisit the entire graph
before the first file write. The snapshot now prepares the lazy presenter
links first, shares one visited-layer set per owning domain across its
roots and checks serialization results. The storage regression compares
the number of layer write requests with a single preflight root traversal.

The same iPhone 11 Pro passed the complete XCTest scenario with just the
snapshot change linked into the previous runtime. It measured
`row-4030383198` at 11 points after the drag, after the cold process launch
and after importing the donor's USER. The donor started with different
LOCAL scroll state. The fixture checked the recipient's LOCAL bytes before
opening the imported profile, and XCTest found the newly added donor row.
The case took 193.345 seconds and both test packages were removed.
Its result is `ios-xcui/single-walk-control-20261220-045944/WindowCatalog.xcresult`.

The macOS boundary benchmark on the preceding runtime saved 25 open child
windows. It measured 43,551 layer write requests and 95.466 seconds before
the change, and 1,613 requests and 2.147 seconds with the first single-walk
implementation. Both runs used the same Debug dependency configuration on
this host. Their durations include contention from concurrent builds. The
new storage regression rejected
the original snapshot and passed with the change against that same
runtime. Logs are in `catalog-checkpoint-benchmark.log`,
`catalog-checkpoint-benchmark-fixed.log` and
`snapshot-layer-regression-control.log`.
The catalog-root-first snapshot on the integrated runtime requested the
same 1,613 writes and took 0.277 seconds for 25 child windows. That runtime
also includes the upstream pointer-cycle optimization. Its result is in
`catalog-checkpoint-benchmark-final.log`.

**PASS physical iPhone 11 Pro, iOS 18.5.** The final embedded Debug fixture
ran over the wired connection at 05:35–05:37 PST. XCTest performed a real
drag, took the app through Home and process termination, and restored
`row-362432013` at the original 11-point offset after cold launch and after
USER transfer. The donor had a distinct mounted scroll position. The test
verified the recipient's LOCAL file remained byte-for-byte unchanged during
import and found the donor's added row in the recipient. The test passed in
132.797 seconds. Both dedicated test packages were removed. Evidence is in
`ios-xcui/physical-20261220-053507/WindowCatalog.xcresult` and
`ios-xcui/physical-20261220-053507/xctest.log`.

The final x86_64 Simulator Swift host and application-side fixture
typechecked against the iOS 17.2 SDK. Its XCTest runner also built in Debug.
Logs are in `integrated-simulator-sdk/swift.log` and
`integrated-simulator-sdk/xctest-build.log`.
A final retry on a new iPhone 15 in a private device set again returned
`NSPOSIXErrorDomain 60` and `SimLaunchHostService.RequestError 4` before
installation. The newly created Simulator was removed. Native Simulator
execution remains **BLOCKED**. Evidence is in
`simulator/final-integrated-boot.log`.

The physical diagnostic used the shared iPhone lock. It removed its own
runner and released the lock after the result bundle was written. Apple
documents **Settings → Developer → Enable UI Automation** as a separate
UI testing setting. The owner was asked to check that setting and observe
any system request on the unlocked phone.
[Apple developer documentation](https://developer.apple.com/documentation/sirievaluations/evaluating-your-apps-integration-with-siri)

Evidence is under `build/apple-qa` in the worktree. The diagnostic result is
`ios-xcui/automation-probe-20261220-031558/WindowCatalog.xcresult`. The
owner-assisted successful automation probe is
`ios-xcui/automation-probe-20261220-034831/WindowCatalog.xcresult`. The
initial simulator logs are in `simulator/`. The test fixture I/O result is
in `ios-fixture-file-transfer.*/result.log`.

```sh
xcrun simctl boot "$SIMULATOR_ID"
xcrun simctl bootstatus "$SIMULATOR_ID" -b
xcrun simctl runtime verify "$RUNTIME_IMAGE_ID"
TEST_RUNNER_APPTRAVERSE_TEST_CATALOG_SCROLL=0 xcodebuild \
  -xctestrun "$PHONE_RUNNER" -destination "id=$IPHONE_UDID" \
  -parallel-testing-enabled NO -test-timeouts-enabled YES \
  -maximum-test-execution-time-allowance 650 \
  -only-testing:AppTraverseIosUi/AppTraverseIosUi/testWindowCatalogMountedScrollRestoresAfterColdLaunch \
  -resultBundlePath "$PROBE_RESULT" test-without-building
```

## macOS baseline

The Debug build at `ab403f42c8819522146057196774de33f5208c19` passed the
WindowCatalog and MinimalApp headless suites, the macOS backend lifecycle
suite and the macOS WindowCatalog persistence boundary suite. The CTest
result is 4/4 in 456.08 seconds in `ctest-headless.log`. The MinimalApp
native acceptance passed in 16.43 seconds in `mac-minimal-run.log`.

The bundled WindowCatalog mounted its catalog window, but it could not
become active or get a key window while the macOS authentication agent
held the foreground. This blocked the baseline focus and keyboard checks.
The independent mounted scroll baseline timed out while opening its
fourth row during fixture seeding. It reached neither the wheel gesture
nor the cold launch. The transcripts are in `mac-focus-run.log` and
`mac-scroll-run.log` under `build/apple-qa`.

## Integrated macOS results

- **PASS headless and persistence boundary.** CTest passed 4/4 in 111.10
  seconds, including the portable USER byte comparison after LOCAL-only
  edits, USER transfer and cold restart with compacted and retained Events.
  The result is in `root-first-headless.log`.
- **PASS WindowCatalog native scroll.** The embedded Debug fixture used a
  native wheel event and recorded row `335918295` with 11 clipped points.
  After a cold launch it restored the same shortened window viewport,
  row and native scroll position of 107 points. Both processes saved
  separate USER and LOCAL. Evidence is in
  `root-first-mac-scroll/20261220-053416-c8d0f7a2/acceptance.log`.
- **PASS MinimalApp native acceptance.** CTest passed 1/1 in 1.55 seconds.
  The result is in `root-first-mac-minimal-run.log`.
- The first integrated snapshot implementation failed the existing test that
  compares USER bytes before and after LOCAL-only edits. A readback of those
  fixture files found 24 additional layers for five objects. Their bytes and
  scopes matched BACKING. Saving the main window first could visit those
  layers before the catalog's forced historical-base pass. The production
  change starts the shared walk at the catalog root and keeps explicit main
  and child saves in the same walk. The original byte comparison is retained.
  The initial failure is in `integrated-headless.log` and the layer
  differences are in `snapshot-local-boundary.log`.
- **BLOCKED foreground focus and AX input.** The authentication agent was the
  foreground application. The in-process AX attempt mounted the localized
  catalog and two closed rows in its own window. The SwiftUI row did not
  appear in the native accessibility traversal, so neither a row AX Press
  nor activation of the localized Open button could be tested.
  Evidence is in `integrated-mac-focused-run.log` and
  `integrated-ax-without-focus-run.log`.

## Integrated Debug commands

```sh
cmake --build build/apple-integrated-macos-debug --parallel 2 --target \
  apptraverse_export_window_catalog_ios \
  apptraverse_macos_window_catalog_user_persistence_boundary_test \
  apptraverse_window_catalog_headless_test apptraverse_minimal_app_headless_test \
  apptraverse_macos_ui_backend_lifecycle_test \
  apptraverse_macos_window_catalog_acceptance_load_only \
  apptraverse_macos_window_catalog_acceptance_debug apptraverse_macos_minimal_app_acceptance
ctest --test-dir build/apple-integrated-macos-debug --no-tests=error \
  --timeout 5400 --output-on-failure \
  -R '^apptraverse_(window_catalog_headless|minimal_app_headless|macos_ui_backend_lifecycle|macos_window_catalog_user_persistence_boundary)_test$'
cmake -DSCROLL_ONLY=ON -DLOAD_EXE="$MAC_LOAD_EXE" -DARTIFACT_ROOT="$MAC_SCROLL_ROOT" \
  -P tests/macos_window_catalog_acceptance.cmake
ctest --test-dir build/apple-integrated-macos-debug --no-tests=error --output-on-failure \
  -R '^apptraverse_macos_minimal_app_acceptance$'
cmake --build build/apple-integrated-iphoneos-debug --parallel 1 --target \
  apptraverse_ios_window_catalog_acceptance_load_only
TEST_RUNNER_APPTRAVERSE_TEST_CATALOG_SCROLL=1 xcodebuild \
  -xctestrun "$PHONE_RUNNER" -destination "id=$IPHONE_UDID" \
  -parallel-testing-enabled NO -test-timeouts-enabled YES \
  -maximum-test-execution-time-allowance 650 \
  -only-testing:AppTraverseIosUi/AppTraverseIosUi/testWindowCatalogMountedScrollRestoresAfterColdLaunch \
  -resultBundlePath "$PHONE_RESULT" test-without-building
```
