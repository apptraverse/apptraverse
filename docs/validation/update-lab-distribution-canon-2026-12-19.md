# Audit of UpdateLab

Original audit `d53afc86c42e7e5b39ad455d260aadd50156b843`. The verification area is the classic UpdateLab, named Lifecycle Demonstration and Deliveries, Launcher and Distribution Test Client. [ApplicationCanon](../architecture/ApplicationCanon.md) · [PrefabAndClone](../architecture/PrefabAndClone.md) · [UIArchitectureCanon](../architecture/UIArchitectureCanon.md) · [UIComponentCanon](../architecture/UIComponentCanon.md) · [UIBehaviorContracts](../architecture/UIBehaviorContracts.md) · [DistributionCanon](../architecture/DistributionCanon.md)

## Inventory of windows to edits

| Window | Windows | Linux |
| --- | --- | --- |
| The main thing, the classic mode | Welcome. Language and version in two columns. Note and save. List of clones, add a clone. Slow connection, progress and status. Export, import, trial failure | Same thing, but adding a clone in a single line, and there were spaces for two Bitmaps. |
| The main thing is the named regime | Greeting set by R/E and up to two Bitmap. language and version in two columns. check and offer updates. buttons for data and EXE. Progress, pause and status | The classic composition was used. There was no check button, no separate update and no pause. |
| USER Exports | System dialog to save a file, confirm or cancel | System-based GTK-dialog of file saving, confirmation or cancellation |
| USER Imports | System dialog of file selection, opening or canceling | System GTK-dialogue of file selection, opening or canceling |

Composition and order are checked against Windows source and GTK source. Both Windows source windows are open from historical test deliveries with new profiles. Windows tree showed that the list of languages was mistakenly named "Version", the list of releases was without a name. GTK obtained the original AT-SPI tree of both modes. Historical builds provide comparative observations, and the recorded revision specifies the source code of the audit.

## Changes in changes

- **Model.** Typed lazy links to prefab text and prefab of the three Events are included in the built-in graph of the application. Clones and Events are created through the Clone API. Replay uses the existing native view. USER and LOCAL remain separate. In S1, the identity of the layer is determined by the native provenance, so that the updated prefab value reaches the old clone, and the user redefinition survives the transition and return. Starting a full R3 delivery first opens the active state and then creates the initial clones.
- **UI.** One section declaration for Win32 and GTK is sent to the AppTraverse solver. Both platforms show the same actions for the corresponding mode, save list lines when you publish progress, publish the active locale only after installation, name interactive fields for accessibility tools `ModelObjectProxy` to the model, state changes - through Events. GTK uses library mounting controls, Win32 - library environment settings and availability naming. UpdateLab saves its published `LabView` and adapters of native controls, so transfer the entire window to distilled `UiPresentedWindow` per-control presenters remain a separate part of compliance with the canon.
- **Update.** Launcher keeps the previous release and the saved state until the candidate's health is confirmed. Trial launch failure restores the previous installation, USER and LOCAL. Once confirmed, the later failure comes out with an error and leaves the active version and the user edits already saved. When you close the old window to replace EXE, the new position and size reach LOCAL and the copy of LOCAL that the rollback uses.
- **CLI.** Relative paths for source, snapshot, import and export are calculated relative to the directory from which the launcher is called `exec` if the launcher is interrupted, the restart checks the lock of the live application, then restores the picture after the profile is released.

## Reproduction

For tests, use separate setup and profile directories and a new delivery file directory. File transport runs plan and block requests through the same handler `Serve()`, which uses a distribution service. All checks on this page are for local transport and do not require credentials or a connection to the cloud Æther.

Windows x64, PowerShell from worktree root.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build_update_lab.ps1 -BuildDirectory build/win-canon -BuildOnly
$bin = Join-Path $PWD 'build/win-canon/examples/update_lab/Debug'
$store = Join-Path $PWD 'build/win-canon/test-store'
& "$bin/update_lab_pack.exe" publish --out $store --through 3 --windows-x64-launcher "$bin/update_lab_launcher.exe" --windows-x64-e0 "$bin/update_lab_e0.exe" --windows-x64-e1 "$bin/update_lab_e1.exe" --windows-x64-e2 "$bin/update_lab_e2.exe"
python tools/test_update_lab.py --windows-bin $bin --store $store --run build/win-canon/process-run
& "$bin/update_lab_launcher.exe" --seed "$bin/update_lab_e0.exe" --install build/win-canon/native-install --profile build/win-canon/native-profile --store $store --native-smoke --auto-close-ms 60000
if ($LASTEXITCODE -or !(Test-Path build/win-canon/native-profile/native-smoke.ok)) { throw 'Native smoke failed' }
```

The named Windows script with real Bitmap controls, restart pause and buttons of both types of updates uses the same file source.

```powershell
$binaries = @('--windows-x64-launcher', "$bin/update_lab_launcher.exe",
    '--windows-x64-e0', "$bin/update_lab_e0.exe", '--windows-x64-e1', "$bin/update_lab_e1.exe",
    '--windows-x64-e2', "$bin/update_lab_e2.exe")
& "$bin/update_lab_pack.exe" publish --out $store --app canon-final --through 3 @binaries --windows-x64-e0-bitmap-cache "$bin/update_lab_bitmap_cache_e0.exe" --windows-x64-e1-bitmap-cache "$bin/update_lab_bitmap_cache_e1.exe"
& "$bin/update_lab_pack.exe" publish --out $store --app canon-final-alt --through 1 @binaries
python tools/test_update_lifecycle.py --bin $bin --store $store --seeds $store --run build/win-canon/native-lifecycle-final-02 --app canon-final --other-app canon-final-alt --bitmap-cache
```

Linux x64, GDK/X11. For a named demo, add the same `--app canon-demo`. To verify Bitmap packages, pass on **both** converter E0 and E1 to the publisher via parameters `--linux-x64-e0-bitmap-cache` and `--linux-x64-e1-bitmap-cache` or appropriate `--windows-x64-…`.

```sh
export UPDATE_LAB_STORE=/tmp/update-lab-canon-store
bash tools/build_update_lab_linux.sh /tmp/update-lab-canon-build
bin=/tmp/update-lab-canon-build/examples/update_lab
python3 tools/test_update_lab.py --linux-bin "$bin" --store "$UPDATE_LAB_STORE" --run /tmp/update-lab-canon-process
xvfb-run -a "$bin/update_lab_launcher" --seed "$bin/update_lab_e0" --install /tmp/update-lab-canon-native-install --profile /tmp/update-lab-canon-native-profile --store "$UPDATE_LAB_STORE" --native-smoke --auto-close-ms 60000
test -s /tmp/update-lab-canon-native-profile/native-smoke.ok
```

## Separate check of the rollback boundary

The WSL ran the original revision launcher and the modified launcher. Test child processes recorded fictitious USER/LOCAL, then ended with an error. The original launcher rolled back even the confirmed installation. The modified launcher on Windows and the WSL returned the child process code 19 and, after restarting, saved the confirmed version and both states. When the confirmation error was returned, the code 3 was returned and the previous USER/LOCAL was restored. Here, the real native launcher with scripted daughter processes was tested, not the full application chains.

## Model and package checks

- Windows Debug, MSVC 2022. `update_lab_state_test.exe` and `update_lab_bitmap_cache_test.exe` complete states and deltas verified, typed Clone, Event replay, USER/LOCAL separation, S1 through origin and preservation of its own S1, native JPEG, revisions and reuse of Bitmap.
- Linux x64, WSL, Debug, Clang. `update_lab_state_test` and `update_lab_bitmap_cache_test` we did a separate run of the model with the reused library archives on December 9, too.
- Classic publication R0–R3 new `update_lab_pack publish --through 3` gave 20 out of 20 bytes of matching state packets compared to the historical test publication `.ats` and excluded EXE artifacts.

## Checks of the annex

- **Windows x64, processes, 38/38.** `tools/test_update_lab.py` confirmed a clean start R0–R3, publication of new versions, the amount of remaining downloads, the chain of base and downloaded state, pumping after the process stop, live R0/E0→R3/E1, S1 through origin, saving ObjId and redefinitions in both directions, error and repetition, rollback after an early failure and saving edits after confirmation `build/win-canon/process-evidence-01/results.json`.
- **Linux x64, processes, 38/38 total.** The same scenario was passed on the current UpdateLab source with previously assembled support libraries. After a timeout of the maximum LZMA compression Debug delivery, the publication continued with an increased time limit and the same profiles. After fixing the inheritance of the file lock, the separate tail of the test confirmed the launcher stop, lock the live candidate, restore USER/LOCAL and save the changes after confirmation `~/update-lab-canon-evidence/focused/process-01/results.json`.
- **Windows x64, classic window.** Real Win32 controls showed English prior to the completion of the Russian download, pause and activation after pumping with 65,536 bytes. In the MSAA tree, the available language names, versions, notes and clones correspond to controls. In the dark topic of the current profile, Tab is separately checked, entering, saving a note through Enter and restoring it after closing. Artifacts `build/win-canon/native-classic-final-profile/native-smoke.tree` and `build/win-canon/native-keyboard-reopened.json`.
- **Windows x64, called the window.** `tools/test_update_lifecycle.py --bitmap-cache` I checked two independently verifiable applications, an active English locale and an old Bitmap during a partial download, parallel catalog update, pause after closing, doping and simultaneous activation of Russian and its Bitmap. First, the data button updated R0→R3 to E0. Then the EXE button launched E1 with the former USER and a modified window frame. Through the version list, the return of R3/E1→R1/E0 and a new combined update were checked. Win32-controls `SS_BITMAP` the last scenario was separately repeated with the new E0. Selecting R1 while downloading the Russian reassigned the target, kept the blocks and kept the English active `build/win-canon/native-lifecycle-final-02/results.json` and `build/win-canon/native-retarget-final/results.json`.
- **Linux x64, native GTK3/X11 via Xvfb.** In both modes checked pause, pumping, localization and available names in AT-SPI. in the classic window checked arrows, saving the note of the Enter keys, adding a clone on pause and reopen under Adwaita Dark with a note, clone and Russian. R0/E0→R3/E1 kept the frame `[130,140,930,700]` after the next frame change and the USER, the intentionally broken candidate returned R3/E1, the new frame `[160,170,980,730]` the build contains UpdateLab's current source code and its own libraries with previously assembled libraries of AppTraverse, Æther, and dependencies `~/update-lab-canon-evidence/focused/native-keyboard.6KXz36` and `~/update-lab-canon-evidence/focused/native-geometry.lFBERE`.
- **Linux x64, called the window.** Real input checked partial boot with pause, running parallel version validation, activation of Russian and both Bitmap, installation of R3 data on top of E0, then replacement of one EXE with return frame `[130,140,930,700]`, The last edit of the order of the GTK layout was checked separately on the fresh E0 and E1. At the original size of 610×565, the panel is the same size, and the pause button is visible immediately `~/update-lab-canon-evidence/named-gui-allocation.MGzx4e`, `named-e0-allocation.7PJKjT` and `named-e1-allocation.KRKNWr`.
- **Linux x64, confirmation of GUI launch.** The final GTK panel confirms the candidate's health after successfully calculating and applying the frames. The freshly named E1 tested the native 610×565 frame, the visible pause button and the matching marker `.ready` from an open window, artifacts `~/update-lab-canon-evidence/named-e1-health.mqo91y`.
- **Transfer between Windows and Linux, 2/2.** Windows → Linux → Windows. R3/E1, German, ObjId clones, S1 redefinition and prefab values were preserved in both directions. A Linux-edited note opened on Windows. Imports retained their own device and the connection speed of each LOCAL profile. Linux used the build of the current UpdateLab with previously assembled support libraries `build/win-canon/cross-platform-focused-evidence-01/results.json`.
- **CLI, Windows and Linux.** The local directory, the USER export, the snapshot and the next import opened on relative paths from the call directory. The Linux run included gaps in the path.
- **Old experimental profile.** An additional trial run with a build profile from November 23 stopped before loading the model with the `profile read failed`. This profile used an earlier container. In this thread, the reader of the basic revision `d53afc86` the original profile files are saved.

## Platform Matrix

| Platform | UpdateLab's target | Verification |
| --- | --- | --- |
| Windows x64 | Win32, launcher, headless | Native and process app checks: MSVC 2022 build with Win7 definitions. Actual run on Windows 10.0.26300. |
| Linux x64 | GTK3/X11, launcher, headless | A headless Debug build and real-life GTK windows from the current UpdateLab build with reused libraries. |
| macOS | Target missing | Inapplicable |
| Web/Wasm | Target missing | Inapplicable |
| Android | Target missing | APK is not required for the Galaxy A01 |
| iOS | Target missing | Inapplicable |

Backends are tested on the Windows test machine and under Ubuntu 24.04 WSL, GTK 3.24.41 and Xvfb. Theme coverage includes the current Windows theme, light GTK and Adwaita Dark in a separate process. Real Windows 7, physical DPI matrix, speech synthesis by accessibility and external Æther transport in these runs were not checked. Additional full Linux GUI/SDK build stopped at 128 of 356 steps due to the load on the common disk. Objects and results of accurate DPI matrix were saved in these runs.

## Connecting library presenters

Common tree `UiLayoutNode` now under construction `Session::Project` and published together with `LabView`. The choice of mode and the appearance or disappearance of Bitmap determines the composition of the tree. Win32 and GTK take the tree from the mirror and give the AppTraverse solver its own measurements in logical units. The tree lives only in the publication. Supply formats, USER, LOCAL and launcher journal are saved.

Window action, which is already going through the mirror, is closing to restart on the published `restarting`. The user closing informs the actual frame through `ModelObjectProxy` the standard window presenter supports this path through the model action handler. To replace the host, you need to explicitly link this handler to save LOCAL, stop the application and restart code 42 [MinimalApp](../../examples/minimal_app/common/minimal_app_graph_builder.cpp) and [CalendarDemo](../../examples/calendar_demo/common/calendar_model.cpp). It gives generic references [ComposePresentedWindow](../../include/apptraverse/ui/ui_presented_window_composition.h).

| UpdateLab Controls | Current library contract | What it takes to transfer |
| --- | --- | --- |
| Window, accommodation, closing | `UiDesktopWindow` and native window presenters Win32/GTK | mount the presentation graph with `UiPresentedWindow`, `UiLayoutState`, `UiDeviceState`, by the title and `UiLocaleSettings`. Connect the model close handler. Harmonize the frame observations and DPI with the current one `DeviceState`, Check the order of the final LOCAL, the rollback and the launch of the candidate. |
| Regular buttons and signatures | `UiPushButton` and `UiTextControl` with native presenters on both sides | Link button actions to model commands. Allow signatures through an already active packet with stable local indexing; substitute sentence and download size as projection; publish the availability of pause and switch actions. |
| Note | Single-line `UiTextControl` with input audits and editing and adoption events | Store the draft in the UI column, apply the Event to the USER by Enter or save button. Agreed length limit: library Win32-presenter when dialing limits the field to 8192 UTF-16 units, the GTK-presenter does not have such a limit. |
| Language, issue, clone list | `UiListContainer` and Native Presenters of Single Choice | The normal library team immediately applies choice. Here, the language pack or release request should leave the active value highlighted prior to activation. You need stable string identifiers, list model availability and an accessible name on both backends. The clone list needs a browsing mode without highlighting with available scrolling [Win32 Shared Editor](../../examples/shared_editor/windows/editor_windows_presenter.cpp) and [GTK Shared Editor](../../examples/shared_editor/linux/editor_linux_presenter.cpp). |
| Slow connection, progress, Bitmap | For these roles, there is no ready-made pair of typed presenters in the overall UI | Leave native UpdateLab adapters. Checkbox requires a status-switch contract, range, value and available name for progress, Bitmap visibility and download of the prepared file. Native resources remain in the presenter. Bitmap has samples [Win32](../../examples/shared_editor/windows/editor_windows_logo.cpp) and [GTK](../../examples/shared_editor/linux/editor_linux_logo.cpp). |
| Import and export dialogues | Native app modal service | Keep the owner of the window, filter `.ats`, Cancellation closes the dialogue without importing or exporting. |

Current Win32 and GTK adapters create and maintain native controls themselves `UiWindowPresenter` it's responsible for mounting, routing notifications, and the control lifecycle. So replacing the constructor of a separate button or field inside the current window won't connect the library contract. The full transfer starts with the agreed host graph, then you can plug in signatures and regular buttons, a note field, and specialized list adapters.

GTK has a scrollable viewport and remeasuring multiline signatures over a dedicated width. Win32 uses its minimum frame and spreads child controls directly in the client area. For a unified overflow behavior, you need to check that the library host retains access to actions at long lines and large system font. Another boundary is confirmation of the candidate's readiness at the first display with a zero client area. GTK waits for a successful deferred layout, and Win32 causes confirmation after the current layout attempt. When replacing the host, you need to check the moment of action at the long lines and large system font, including the subsequent change of the normal size and preservation of the window.

This step coordinates the available progress name, saving the draft note for extraneous publications and displaying the already active release while waiting. The decision to activate, write USER/LOCAL and roll back remains in the same models and launcher.

Repeated run on Windows passed after incremental build `update_lab_e0`, `update_lab_e1` and `update_lab_state_test`. The native classic window has passed `--native-smoke`. The named window is full `test_update_lifecycle.py --bitmap-cache`, including pause with restart, both update buttons, save the frame, change the version during download and Bitmap `progress bar Progress`. A separate launch from the same delivery made it to E1, changed USER and launched a faulty E2. Launcher returned E1, USER, LOCAL and the same ObjId clones `build/win-canon/presenter-followup/{classic.json,lifecycle-run/results.json,rollback-check/after.json}`.

Precise incremental headless tests on Linux `update_lab_state_test` and `update_lab_bitmap_cache_test` in the classic GTK window `--native-smoke` and the actual input confirmed the preservation of the draft after leaving the focus, adding a clone and posting a pause, then writing to USER on Enter. In the named GTK window by pressing Down, R1 was selected during downloading of Russian. The application remained on E0 with English, the resulting prefix of the Russian package was preserved, and the new download requested only `delta/0/1`. AT-SPI showed `progress bar Progress`. These are targeted native runs of the current E0 on the GTK3 under WSL2/Xvfb `~/update-lab-canon-evidence/gtk-followup.DhDKv4`, `~/update-lab-canon-evidence/gtk-followup.kdA7Ih` and `~/update-lab-canon-evidence/gtk-followup-retarget.9CcdsT`.

Win32 sets the list of clones `WS_TABSTOP` even with the disengagement switched off (`LBS_NOSEL`). In GTK, trying to give the scroll container a regular focus didn't add a Tab stop, so it was removed. In GTK, the list and strings have names available, the highlight is disabled, the mouse scroll is checked. For keyboard parity, you need a separate focus contract from the list to view.

### Retesting the GTK E1

Nana `12cfda71` both modes launched the reassembled E1 through the launcher
confirmed ELF match in the slot `slots/E1/update_lab` reassembled
the name window saved the frame, switched it
language and localized Bitmap from the keyboard and checked the updates by clicking
in the classic window, the draft survived the loss of focus and the addition of a clone.
Enter saved the note to USER, and the re-launch restored it.
The results are preserved in `~/update-lab-canon-evidence/gtk-exact-12cfda71.GZOztp`.

## Location on the disk

From staging and completed diagnostic slots, 331,172,864 bytes per C: were removed. 70,503,044 logical bytes were removed from the WSL temporary directories. This is a separate value, Windows VHD abbreviation was not measured. Sources, profiles, release packages, current builds and confirming results are saved.
