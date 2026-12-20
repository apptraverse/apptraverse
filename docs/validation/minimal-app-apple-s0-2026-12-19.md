# MinimalApp Apple S0 review

AppTraverse main baseline `16c18d55c71e931e13c3284232bc6da3bac9fee5`.
The MinimalApp fixture sources are at `f5aef44b1ec0a0741e330102b03ede1207ba9127`.
The ordinary Debug path builds fresh state. The embedded test path loads only
an isolated S0 profile and the matching authored supply. Managed distribution
and version transitions are outside this application's contract.

| Surface | Authored controls |
| --- | --- |
| Minimal App | Apply 7101, list 7102 with Row A and Row B, Open Detail 7103. |
| Detail Panel | Apply 7201, list 7202 with Detail A and Detail B, Close Detail 7203. |

macOS presents separate SwiftUI windows. iOS presents one active SwiftUI page
at a time. The two-row lists have no authored scroll restoration state. Native
window placement applies on macOS. iOS observes the current viewport and owns
no independent desktop window placement.

The Apple lifecycle now reports read, decode and write failures for each
partition. USER and LOCAL writes are both attempted. The shared headless fixture
combines donor USER with a receiver's distinct LOCAL and verifies the donor
title with the receiver's theme and geometry. The Mac native fixture supports
the same transfer using two isolated profiles and different native widths.

The shared MinimalApp model still persists the Detail presentation flag in
USER and keeps a legacy viewport and DPI representation in the USER root.
The Apple host publishes device environment and native measurements through
the LOCAL device state. Shared Open/Close and other MinimalApp Events still
need to adopt typed lazy prefabs. Those shared changes affect the other
backends and need a coordinated graph update.

## Native Debug verification

**PASS on macOS.** The fixture mounted the main window and a separate Detail
Panel, closed Detail through its button, activated Row A and resized the main
window to 610 points. Closing the native main window saved USER and LOCAL and
released the native presenters.

**PASS on the iPhone 11 Pro running iOS 18.5 over USB.** The Debug fixture
verified both control sets, list selection and activation, Apply, return from
Detail, and the background checkpoint on the continuing session. Both screen
captures and the result were copied before the test bundle was removed.

**PASS on the iPhone with embedded BACKING.** The seed scenario saved USER and
LOCAL. The cold process restored the `Applied` title and disabled Apply button.
The cold screen capture and result were copied. The test bundle removal was
confirmed before releasing the iPhone slot at 18:34 PST on December 19.

**PASS headless on macOS.** `apptraverse_minimal_app_headless_test` passed in
375.64 seconds. The test includes replay, current-format cold restart and a
donor USER restored with the receiver's independently saved LOCAL.

**PASS on macOS with embedded BACKING.** Both native profiles restored their
title and window width on cold launch. Copying only USER from the Row A
profile left the receiver's LOCAL file byte-identical before launch. The
receiver then restored `Activated Row A` and its own 730-point native width.
The donor's native width was 610 points. Logs are under
`build/macos-debug/minimal-s0-native.vX4DxCew`.

```sh
cmake --build build/macos-debug --parallel 2 --target \
  apptraverse_macos_minimal_app_acceptance apptraverse_export_minimal_distilled_graph_ios \
  apptraverse_minimal_app_headless_test
ctest --test-dir build/macos-debug --no-tests=error --timeout 3600 --output-on-failure \
  -R '^apptraverse_minimal_app_headless_test$'
bash build/macos-debug/run_minimal_s0_native.sh
cmake --build build/ios-device-debug --parallel 2 --target apptraverse_ios_minimal_app_acceptance
cmake -S . -B build/ios-device-debug -DAPPTRAVERSE_MINIMAL_APPLE_DEBUG_FRESH=OFF
cmake --build build/ios-device-debug --parallel 2 --target apptraverse_ios_minimal_app_acceptance
cmake -S . -B build/ios-device-debug -DAPPTRAVERSE_MINIMAL_APPLE_DEBUG_FRESH=ON
```

The native iPhone harness signs isolated copies with the dedicated test profile.
The two invocations used `run_minimal_physical.py --mode debug` and
`run_minimal_physical.py --mode embedded` with their corresponding staged apps.
Evidence in this checkout is under `build/ios-device-debug/minimal-physical.d3g25x74`
and `build/ios-device-debug/minimal-physical.rne2fbvz`.

| Target | Status |
| --- | --- |
| macOS headless | PASS, including USER transfer and independent LOCAL. |
| macOS native | PASS, Debug and embedded cold restore, including native width after USER transfer. |
| iOS physical | PASS, Debug, embedded seed and embedded cold restart. |
| iOS Simulator | N/A for this MinimalApp run. Physical acceptance covered the assigned device path. |
| List scroll restoration | N/A for the authored two-row lists. |
| Versioned release and distribution | N/A, ordinary S0 prototype. |
| Shared model conformance | FAIL for the remaining USER presentation fields and direct application Event construction described above. |
