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

At the original fixture revision, the shared MinimalApp model persisted
Detail visibility, viewport, and DPI in USER. The Apple host already
published native device measurements through LOCAL. The shared model also
constructed its Events directly. The split-S0 follow-up below records the
shared changes and their verification.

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
| Original shared model conformance | FAIL for the remaining USER presentation fields and direct application Event construction described above. |


## Split-S0 follow-up

Source tested on macOS Debug
`697423a8a4347e8f491906a7db2180f8248af008`.

MinimalApp authors a separate LOCAL presentation root for Detail visibility,
viewport, and DPI. The USER root references it by identity. Detail control
state is checkpointed before its lazy window graph is unloaded. Seven
typed Event prefabs are cloned from the current BACKING supply. Native
layout uses the shared layout definition and library presenters.

**PASS, 2/2 macOS headless.** The transfer scenario created two fresh
profiles. The Row A profile had Detail open and width 700. The Row B
profile had Detail closed and width 800. Both USER transfers restored the
donor title and the receiving LOCAL width, Detail visibility, and active
page on cold startup. The scenario also checked LOCAL replay, initial
publication membership, and rejection of a LOCAL partition lacking the
S0 presentation root. The separate disk test verified that closing and
reopening Detail preserves its edited title.

```sh
cmake --build build/macos-debug --parallel 2 --target \
  apptraverse_minimal_app_headless_test \
  apptraverse_unload_presented_window_minimal_disk_roundtrip_test
ctest --test-dir build/macos-debug --no-tests=error --timeout 3600 --parallel 2 \
  --output-on-failure \
  -R '^apptraverse_(minimal_app_headless|unload_presented_window_minimal_disk_roundtrip)_test$'
```

The model test took 68.17 seconds. The disk round trip took 13.83 seconds.
The local build and CTest logs are under
`build/macos-debug/minimal-s0-20261219`.

**PASS, physical iPhone with iOS 18.5 over USB.** The signed arm64 Debug
fixture used the newly embedded S0 supply. The seed scenario exercised the
main screen, Detail, and Apply. A new process restored the `Applied` title
and the disabled Apply button. Both result files contain `PASS`. The test
bundle was removed and its absence confirmed. Captures and result files are
under `build/ios-device-debug/minimal-s0-sign.wbbl3s9c`.

**PASS, macOS x86_64 native fixture build.** The Debug fixture with embedded
S0 is staged at
`build/macos-debug/minimal-s0-20261219/minimal-macos-embedded-acceptance`.
The interactive macOS rerun remained pending while Remote App held the GUI
slot. The macOS native passes earlier in this report apply to the original
fixture revision.

```sh
cmake --build build/macos-debug --parallel 2 --target \
  apptraverse_export_minimal_distilled_graph_ios
cmake -S . -B build/ios-device-debug -DAPPTRAVERSE_MINIMAL_APPLE_DEBUG_FRESH=OFF
cmake --build build/ios-device-debug --parallel 2 --target apptraverse_ios_minimal_app_acceptance
python3 build/macos-debug/minimal-s0-20261219/stage-iphone-fixture.py \
  "$PWD/build/ios-device-debug" \
  "$PWD/build/ios-device-debug/examples/minimal_app/ios/apptraverse_ios_minimal_app_acceptance.app" \
  "$DEVICE_NAME"
cmake -S . -B build/macos-debug -DAPPTRAVERSE_MINIMAL_APPLE_DEBUG_FRESH=OFF
cmake --build build/macos-debug --parallel 1 --target apptraverse_macos_minimal_app_acceptance
```

The local signing and acceptance wrapper uses the existing dedicated test
profile. The normal fresh Debug option was restored in both build caches.
