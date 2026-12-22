# WindowCatalog: unified layout and system settings of Windows

Date: November 16, 2026.Plan: [system settings and availability](../system-settings-accessibility-plan.md).

## Volume realized

A platform-independent library of structured constraints is added:
`UiLayoutNode` and `ComputeUiConstraintLayout`. It calculates placement locally
Windows presentations measure actual fonts/controls, transmit
logical dimensions to the calculator and apply its rectangles to native HWNDs.
Changing viewport does not require the publication of a model for recasting.

Current set: leaf, horizontal/vertical/adaptive flow, minimum/preferred/maximum,
grow, padding, gap, alignment, measurement at limited width and content extent
it's not a universal solver of arbitrary anchor equations
numerical priorities and arbitrary dependencies are not declared to have been implemented.

`UiLayoutDefinition` — The original supply rule tree with a stable identity.
`UiLayoutState` — A stored reference to definition and explicit runtime redefinition.
Set/Clear pass through Events; incorrect tree can be rejected atomically
through `TrySetOverride` before changing the log, when replacing the compatible delivery
without override, new source rules are selected; override is saved to Clear.
This is checking the substitution of compatible BACKING, not a new delivery system
upgrades and not migrations of the old scheme.

Windows WindowCatalog Gets Constraints From Common Prefab Context Menu
main window allows you to choose automatic, horizontal or vertical
it changes the rules and geometry, not the HWND controls.
Native BUTTON/LISTBOX retains standard roles and activities.

Local Windows environment provides system DPI, message font, colors,
High Contrast and Affordable Preferences of Modern Windows
changes and WM_SETTINGCHANGE/WM_THEMECHANGED/WM_SYSCOLORCHANGE trigger refresh.
New DPI/WinRT functions resolve dynamically. Modern dark circuit
supported by owner-draw design of these BUTTON; High Contrast uses
system colors and native design. Added keyboard navigation.

NONCLIENTMETRICS message font already reflects the system magnification of text in
using Windows paths; additional multiplication by TextScaleFactor removed,
so you don't want to enlarge the text twice, you save the DPI system conversion
window DPI - Measurement itself at a non-standard value of the system slider
this inspection has not yet been carried out.

## Scheme, ownership and profiles

The application remains S0-only. There are new links and fields of the current schema
therefore, new isolated profiles and newly distilled ones are used
Old experimental USERs are not migrated, removed or removed
inter-platform supplies of the new version must be corrected automatically
contain one agreed scheme.

The layout definition remains a reference to historical capture delivery
It should not be frozen in a private copy of the historical base.
Layout state child window is included in the clone-owned graph prefab, and definition
this is the parent-owned link before the historical hydration of the subsidiary Domain
Parent-owned definition is recorded in BACKING; hidden link recovery
not in the presenter.

Native metrics, DPI, focus and resulting rectangles are not added
Windows resize does not rewrite model viewport/location field
presenters for local layout; existing desktop frame preservation
it remains a separate behavior.

## Windows 7 and Toolchain

Minimum Windows - 7. Compatible build uses **v143/MSVC 14.44**,
wINVER/_WIN32_WINNT/_STL_WIN32_WINNT 0x0601 and subsystem/OS 6.01.
MSVC 14.50/Visual Studio 2026 is not used for this purpose
the filesystem library added hard imports CreateFile2/CopyFile2
the target macros did not eliminate these imports.

In the direct import table, v143 assemblies are verified by CreateFileW/CopyFileW and the absence of
required modern DPI/WinRT/WaitOnAddress functions
it's uploaded as available. Local certificate: `C:/Users/nickc/Documents/Codex/build-window-layout-win7/window-catalog-imports.txt`.

A separate configure test of MSVC_VERSION deviation >= 1950 passed PASS:
incompatible toolset is not accepted as a Win7 build
`C:/Users/nickc/Documents/Codex/build-window-layout-win7/toolchain-rejection.txt`.

This test confirms a direct PE import boundary, not a full transitive boundary
audit all DLLs and not run on Win7. the Debug application needs the appropriate
debug CRT is compatible. The actual launch on Windows 7 remains NOT RUN.

## Verifications carried out

| Verification | Outcome and boundary |
| --- | --- |
| Generic layout engine, GCC on Windows and Linux | PASS: portable implementation and unit scripts; not checking native adapter Linux |
| `apptraverse_ui_layout_state_test` | PASS: The five scenarios listed below |
| WindowCatalog headless including clone ownership/replay/cold load layout state | PASS in a separate execution; final set of retests below |
| Debug Windows demo and independent demo `--distill-only` | PASS: New Integrated Supply Header and Local Backing |
| Direct PE import table v143 | PASS in the volume described above |
| The real Windows GUI on the current host | PASS: current dark schema/system font, window creation and closing, vertical through menu, cold restore closed Window 1 and vertical, Tab→Add→Return creates Window 2 |
| MSVC v143 Debug build selected, 23 targets | PASS: `C:/Users/nickc/Documents/Codex/build-window-layout-win7` |
| First selected CTest set | 21/22 PASS; chrome test detects locality error |
| Separate real native acceptance WindowCatalog | PASS, 15.28 s |
| Settings refresh locality correction and final affected packet | PASS, 7/7, 21.74 s; native acceptance 15.41 s, chrome 3.97 s |
| The final volume selected | 23 different PASS tests combined for the performances described below |
| Final Clean Message Host/Native Acceptance Repeat After Return Fix | PASS, 2/2, 16.12 s: native 15.65 s, host keyboard 0.42 s |

Five scenarios `apptraverse_ui_layout_state_test`:

1. Valid native distillation and loading a full tree with verification
   all fields, including enumerated limits and enum values.
2. SetOverride → magazine → replay → physical user.bin → new RAM storage and
   new Domain; override and magazine are reproduced.
3. Two Independently Created Supplies A/B with One Definition Identity
   override is chosen by B; override survives B; ClearOverride selects B,
   including replay and cold Domain.Backing of both deliveries is unchanged;
   The definition is not written in the USER.
4. ModelObjectProxy does put action in line; UI mirror doesn't
   changes to model execution and next publication. UI journal is empty.
5. Incorrect gaps/repeated control slots are deflected to Commit:
   the current rules, override flag, generation and journal remain the same.

New Windows chrome test checks real-world HWND geometry and metrics
current font, no overlaps, local resize to model pump,
runtime override/clear via proxy without re-creating HWND and synthetic
settings notifications without changing the model
replace the actual switching of system parameters.

The first v143 CTest pack completed 22 tests: 21 PASS and one FAIL
`apptraverse_window_catalog_win32_chrome_adaptive_test`. Verification of notifications
system settings revealed a real backend error: internal
SetScrollInfo called WM_WINDOWPOSCHANGED, which mistakenly put the change
The desktop frame was in the queue of the model. So refresh wasn't entirely local.
The internal scrollbars change is separate from the custom frame change.
After the fix, the affected package of seven Windows tests, all PASS, was executed.
The initial FAIL is retained as a separate result, not renamed
in PASS.

This package included WindowCatalog (153.38 s), headless
(11.67s), USER/supply/history and controls/host/presenters checks
native acceptance was performed separately and took place in 15.28 s. Build 23 targets,
a set of 22 tests and a separate native acceptance are different validation volumes.

Windows-only scrollbar patch: native acceptance 15.41s
chrome adaptive 3.97 s, native button 0.21 s, frame sync 0.77 s, frame publication
0.35s, application message host 0.06s, command route 0.74s; total 7/7 PASS,
21.74s Model and headlines after first successful 21-Test score
not changed; except for Windows backend, only the builder comment has been changed.
Therefore, the total selected volume is 23 different PASS tests combined, rather than
a statement of a single final launch of all 23 tests.

The next manual check of the GUI found the absence of action Return
the owner-draw button was actually created by Space to create Window 1,
Alt+F4 closed the child window, and the directory showed Closed; vertical layout
it was applied through the menu, and after detection, narrow routing was added
Enter → BM_CLICK for push/default/owner-draw BUTTON only
Message-pump script passed: three accurate clicks, unchanged checkbox/radio behavior
and save CRLF to multiline EDIT. Final clean repeat host/native
acceptance after this correction passed 2/2 for 16.12 s: native 15.65 s,
host keyboard 0.42 s.

Final manual GUI-check keyboard-assembly passed: fresh Debug Space
created Window 1; Alt+F4 closed the child window, line became Closed; menu selected
Vertical. After correctly closing the load-only with the actual USER folder
restored Window 1 Closed and vertical layout Real Tab to Add and Return
we created Window 2 after it was asynchronously published. Both applications are closed.
Clean shots: `<workspace>/outputs/WindowCatalog/vertical-layout.jpg` and
`<workspace>/outputs/WindowCatalog/restored-layout.jpg`.

Initial re-linking attempts and native foreground acceptance
intersected with the manual load-only window: the executable file was occupied,
and the test didn't get the foreground, after the manual build windows and the keyboard were closed
The host test has been successfully repeated. These attempts refer to the preconditions of harness
not to regression of the product; the final pure package is checked separately.

After this clean package, the source implementation is frozen; further edits
all manual applications and test processes are closed.
Direct PE table final exe checked again: new mandatory
there are no incompatible imports. Final Debug exe copied in
`<workspace>/outputs/WindowCatalog`:

| File | SHA-256 |
| --- | --- |
| `win32_window_catalog_demo.exe` | `5D9F6F55037CEDCF7DF9395545CBB9122D0AFACC91CBB957F372A229774FA800` |
| `win32_window_catalog_demo_load_only.exe` | `F991894D8DD0FA8EB2A2D8CC25AE7D2787464B1EE68459DBC4C00A04F5F2DAA9` |

## Not executed and not claimed

| The Domain | Status |
| --- | --- |
| The Real Windows 7 Host/VM | NOT RUN |
| Real Narrator/NVDA and Full Accessibility Screenplay | NOT RUN |
| Switching the High Contrast System | NOT RUN |
| Non-standard system text size | NOT RUN |
| Physical monitors with different DPIs | NOT RUN |
| New native adapters Linux/Android/Web/macOS/iOS | PLANNED; while retaining the former layout |
| New 52-process cross-platform USER-matrix | NOT RUN |

Historical PASS of previous platform works are not carried over to this new
the accessibility tree and native controls provide the basis for accessibility
but they're not proof of full compatibility with the screen reader
the current dark circuit does not replace the light/dark/high contrast matrix
state of control.

## Reproduction

Construct Debug with V143 compliant toolset using local tools already prepared
Dependency sources: Do not reuse CMakeCache from another checkout
replace it with source root. New profiles are set through `--state-dir`.

A regular Debug always creates a fresh nested folder
`<requested-state-root>/debug-run-N/user/user.bin`. For handheld cold restore
Load-only binary receives load-only `--state-dir <requested-state-root>/debug-run-N/user`,
that's the actual user.bin folder. The external wrapper folder doesn't load
the initial manual attempt with the wrapper track was the team's fault
it wasn't product regression; the final regression went the right way.

After assembling the respective targets:

```text
ctest --test-dir <build> --output-on-failure -R "ui_constraint_layout|ui_layout_state|window_catalog_headless|window_catalog_model|window_catalog_win32_chrome_adaptive|window_catalog_main_native_frame_coalesce"
<build>/examples/window_catalog/windows/win32_window_catalog_demo.exe --distill-only <new-output-directory>
dumpbin /imports <build>/examples/window_catalog/windows/win32_window_catalog_demo.exe
```

Native acceptance is executed in an interactive desktop with
foreground precondition: Screenshots complement the geometry and action checks
they don't replace them. The final source is fixed by the current assignment's commit.
