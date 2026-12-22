# System settings, availability and unified layout of AppTraverse

Date of approval: November 16, 2026 Example of verification: `examples/window_catalog`.
Minimum Windows: **Windows 7**. Status: The first Windows slice is implemented and
checked in the scope of validation below; full accessibility-matrix and transfer
the rest of the backends remain the stages of the plan.

Clarification of the user: saved image of the OS and device preferences now
staffed **client-local object state**. At launch and at system
change comparison generates local Events; resolution of window monitors
this clarification replaces the previous requirement not to retain
calculation metrics, HWND and layout cache remain runtime-only.
Contract: [Client-local environment](architecture/ClientLocalEnvironment.md).

Current evidence and limitations: [Windows layout/settings validation](validation/window-catalog-layout-settings-2026-11-16.md).

This plan fixes the user's requirement: one layout engine AppTraverse
on all platforms; constraints are included in distilled delivery, change
runtime through the model and can be updated with a new delivery review.
Windows WindowCatalog has been ordered
adapters remain the stages of the plan, not declared to be implemented.

## 1. Limit of responsibility

| Data or work | Owner |
| --- | --- |
| UI composition, signatures, action availability, selected values, constraints | Portable UI model |
| Light/dark theme, system palette, fonts and accessibility preferences | Local environment of the presentation |
| Viewport, specific window scale, measurements and calculated rectangles | Runtime Presentation |
| Accommodation, distribution of free space, overflow | General layout engine AppTraverse |
| Measurement of native text/controls, display and input | Platform backend and presenters |

The model specifies intent and constraints, and the local representation calculates
the computer is a common platform-independent library that runs side by side
change window size, DPI, system font or text scale
it does not require a round trip to a model thread or other device.

System settings, native handles, focus, metrics, calculation results and cache
not included in the portable USER. Snapshot of OS parameters and local preferences
stored in LOCAL through Events; handles, focus, measurements, calculation results
and the cache is not saved. Change the semantic parameters of the layout by the user, for example
the proportions of the panels can be stored by the model through a regular Event.

The course of action adopted remains:

`GUI / accessibility action → ModelObjectProxy → Event → model → publication → UI mirror → presenters`.

## 2. Single layout engine

For one area of UI, only AppTraverse has geometry
hand over rectangles to our controls and charge an independent recalculation of this
nSLayoutConstraint, Android Layout or CSS Flex/Grid
control continues to draw its own text, frame and content.

The declarative description should support:

- horizontal and vertical containers, bindings and sizing limitations;
- minimum, preferred and maximum dimensions, stretching and gaps;
- system indentations and intrinsic size obtained from the backend;
- prioritize constraints with specific behavior when space is scarce
- explicit overflow policy: rearrangement, transfer or scrolling;
- logical units and one transformation into native coordinates on the backend boundary.

The first vertical slice can implement a limited documented
it's not supposed to be called a universal solver
arbitrary linear equations until such a solver and its tests are implemented.
The API does not need to know about WindowCatalog, its button numbers and application classes.

In the current Windows-slice, a structured set is selected: leaf,
horizontal/vertical/adaptive flow, min/preferred/max, grow, padding, gap and
The mandatory minimum/maximum is different from the compressible preferred size.
Arbitrary anchor equations and numerical priorities are not included in this section.
The rest of the backend still retain the previous layout until their stages of transfer;
the addition of a common library does not automatically translate it.

Translation text requires width-limited measurement
measure/arrange and, if necessary, limited sizing specification
the font resets the measurement cache; changing only the color causes redrawing.
It is not allowed to reduce accessibility-text to perform a fixed
with a small viewport, the overflow policy is chosen.

## 3. Distillation, Runtime and Updates

It includes constraints and element references. It doesn't include
calculated coordinates for a particular font or instance of the device.
Distillation checks the structure, parameter ranges, and binding relationships.
Reciprocal restrictions are not in themselves considered a mistake: an error is defined
the contract of the implemented solver, not the presence of an arbitrary cycle of references.

| Source of change | Behavior |
| --- | --- |
| Prefab distillation | Creates an initial set of rules |
| Runtime Event Models | Consistently changes rules; UI mirror gets published and recalculated |
| New audit of delivery | Changes the original rules for a regular supply/update contract |
| DPI, font, theme, viewport | Change the local display immediately; compare the OS image creates LOCAL Events without changing the portable constraints |

Updates to several related rules are published in an agreed set.
It is impossible to imagine a semi-updated layout between two dependent changes.
Misguided restrictions get specific diagnosis; mandatory rules
you can’t miss out on the presenter.

Update Policy Separates New Initial Supply Values from Explicit USERs
updating the original delivery is not an Event changing
the immutable supply constant is in place, the update mechanism must be checked
on two independently distilled revisions, and runtime redefinition - separate
until such verification is performed, the status of the updates remains NOT RUN.

The first slice represents the rules through supply-owned `UiLayoutDefinition` ooze
stable identity and dynamic `UiLayoutState`, a reference to the definition
without override, the definition of a new compatible delivery is selected
Override is experiencing a replacement delivery; ClearOverride again selects the current one
This policy does not promise automatic migration of an incompatible scheme
or network delivery of updates. `TrySetOverride` deflect
to Commit, keeping the previous state and log unchanged.

For the current prototype, the S0-only application scheme from AGENTS.md is observed:
fields are added to current Load/Save; older experimental profiles are not
they're migrating and they're not being dumped
must have one current portable circuit. the USER is checked only with a suitable
supply audits; original profiles are retained.

## 4. Automatic theme and system metrics

The general runtime context of the presentation is automatically installed by the application
It provides a semantic palette: background, text, highlighting, boundaries,
focus and disabled state; fonts; contrast preferences, movement,
transparency and other parameters supported by the platform.

Host subscribes to system notifications and delivers changes to the UI thread.
Subscriptions are deleted when the presentation lifecycle is completed
updating already shown and newly created windows without periodic polling.
Lack of platform capability is clearly labeled as lack of support
it's not like the false meaning of "setting off."

Native styles are used by default. Your own rendering gets colors
metrics, states and focus indicator through backend
replaces theme support or High Contrast. In contrast mode, priority is given
data cannot be distinguished by color alone.

## 5. Semantics and accessibility

Standard Components Automatically Provide a Role
localized signatures, available actions, enabled/selected/value and applicable
if necessary, the model provides a separate available name
description and association with the signature. For buttons without a text signature, the developer must
the library cannot guess the meaning of the action from the image.

Keyboard focus doesn't equal model selection. You need Tab/Shift+Tab, the standard one
activation, navigation within the list, visible focus, and restoring focus after
remove the line or close the window. Publishing the model should not capture the focus.
Accessibility queries read consistent UI mirror; actions go the same way
ModelObjectProxy is done once. Screen reader settings don't work
semantics: It is always available.

## 6. Windows, starting with Windows 7

The first stage connects the general layout to the main and daughter windows of WindowCatalog,
preserving native BUTTON/LISTBOX, model-first actions and lifecycle/persistence.
Backend measures text in system font, translates logical units into pixels
and it uses a prefabricated geometry. The proprietary model doesn't calculate the platform
rectangles.

Compatible basic path uses available Win7 APIs: system DPI, system
colors and fonts, High Contrast, keyboard and native accessibility infrastructure.
New Windows APIs are allowed only as detectable runtime capabilities.
In the import table of the executable file should not be mandatory Win10-only
for example, GetDpiForWindow cannot be called unconditionally; for the old system
this is not the promise of a per-monitor DPI on Windows 7.

Modern Windows separately receives a per-monitor DPI and a separate text scale
availability of the slider "Text Size" of the new Windows and the General
system dark theme is not expected for Win7
the palette and the readable layout are essential for a compatible path.

Verification of Win7 includes real launch and work on Win7, as well as an audit of imports
definition of _WIN32_WINNT or successful build on new Windows
it is not considered proof of compatibility.

Toolchain is also part of this contract
compatible v143/MSVC 14.44; MSVC 14.50/Visual Studio 2026 is not suitable as
the basic toolset. In the assembly studied, his finished STL filesystem added
mandatory CreateFile2/CopyFile2 regardless of compatible Win32 calls
the new backend is therefore checked along with the real PE import
table and subsystem versions, not just API searches in the source code
the target machine additionally needs a compatible Debug CRT.

## 7. The next platform stages

| Platform | Adapter and features |
| --- | --- |
| Linux / GTK | GTK theme and fonts, motion settings, native dimension, general layout, AT-SPI/Orca; X11/Wayland checked separately |
| Android | Remove the forced Light theme and manual line palette; thematic attrs, SP and platform nonlinear measurement; general layout, configuration changes, TalkBack |
| Web | Common layout applies rectangles in DOM; CSS is responsible for design; color-scheme, forced-colors, supported media queries; keyboard/focus/ARIA list, zoom/reflow |
| macOS | Remove preferredColorScheme(.light), white backgrounds and fixed fonts; native metrics and system colors; general layout, VoiceOver, keyboard |
| iOS | Dynamic Type, system colors and other available preferences; native dimension and general layout, VoiceOver, Switch Control and hardware keyboard |

Order: Portable Contract and Tests → Windows → Web → GTK → Android →
macOS/iOS → final matrix. Native containers can be used internally
they do not receive a second independent calculation of external geometry.

## 8. Reception on WindowCatalog

The same scenario on each platform: open a directory, create windows
select and open the line, close/reopen the window, delete the line,
change the language, save and cold load the state.

Tests of new behaviour:

1. Constraints are taken from a truly distilled supply, not a distilled supply
   are restored by a hidden application branch in the presenter.
2. Runtime Event changes rules; publishing changes geometry.After Save/Load
   the apparent retained change is reproduced with the same pattern.
3. Two Deliveries with Different Initial Rules Verify Agreement Policy
   updates; USER redefinition and delivery values are not mixed.
4. When you change the window, font and DPI, the UI is recalculated locally. No circumcision
   text, overlaps and loss of available actions on narrow viewport.
5. Light/Dark/High Contrast is checked for normal/selected/focused/pressed/
   disabled, and new windows immediately get the current settings.
6. The keyboard and the real screen reader perform the full script. - Wood inspector
   checks names/roles/states, but does not replace the screen reader.
7. Two sessions with the same logical directory and different settings are different
   local geometry without changing each other's system preferences.
8. Repeat affected headless, native acceptance, persistence/lifecycle and
   cross-platform USER-checks in the previously confirmed volume.

Automatic unit tests check generic layout independently of WindowCatalog:
place distribution, measurements, constraints, overflow and determinism.
Model tests check distillation, Events, replay and lack of system
native tests check actual geometry, actions and teardown.
Screenshots and emulation of browser preferences complement, not replace, runtime.

## 9. Status of current assignment

Below is a new implementation, not historical PASS of previous works.
The table is updated by the executor only after the corresponding execution.

| The Domain | Status at the time of preparation of the plan |
| --- | --- |
| Plan and architectural contract | Retained by this document |
| General structured layout engine and its unit tests | PASS on GCC Windows/Linux; does not mean the transfer of native backend of these platforms |
| Generic UiLayoutState: native distillation, Event/replay, cold user.bin, A→B interoperable delivery change, ClearOverride, proxy/publication, atomic validation | PASS: `apptraverse_ui_layout_state_test`, Five scenarios, November 16, 2026 |
| WindowCatalog Rules / Runtime Event / USER | PASS: model/headless/USER/supply/replay and native runtime override |
| Windows WindowCatalog: Native Dimension and General layout | v143 build 23 PASS targets; 23 different PASS tests combined, 7/7 scrollbar package and 2/2 final keyboard/native package; initial FAILs and fixes are described in validation |
| Windows: system settings and keyboard/accessibility | Current dark schema/font, Tab and Return, window creation/closure and cold restore vertical layout; full SR/HC/text-scale script NOT RUN |
| Win7 is a real launch | NOT RUN; Win7 environment is required |
| Windows is a real screen reader | NOT RUN |
| New Linux/Android/Web/macOS/iOS adapters | PLANNED |
| Repeated cross-platform runtime acceptance of the new version | NOT RUN |

## 10. Automatic Support Criteria

An independent test composition of standard UI components receives an environment
measurement, layout and availability through a regular application host without reference
applied presenters don't follow DPI, theme and system
your own controls use the same public APIs.

Full support is considered to be the executed matrix of the corresponding platform,
it's not the presence of interfaces or the successful compilation of an adapter
inspections are kept to the original volume; unconfirmed possibilities are obtained
NOT RUN/BLOCKED with a specific cause.


## 11. Final authorized non-Apple scope — 2026-11-17

The user authorized Windows/common corrections and Linux/GTK, Web and Android
implementation, including independent MinimalApp adoption. These non-Apple
adapters are implemented within the executed scopes below; the earlier §9 table
is the original Windows checkpoint. Apple-specific implementation remains excluded.
GPT-6 Astra ultra performed the read-only review and recorded dispositions for all
30 mandatory Canon rules; GPT-6.1 Sol high owned all coding. Closing that scoped
source audit is not certification of every possible runtime or OS environment.

| Current scope | Recorded outcome |
| --- | --- |
| Windows/common model, native lifecycle, independent HWND drag/resize/publication/cold restore, same-target request regression | 29 distinct final test outcomes PASS; four PE import inspections PASS within static scope |
| Linux/GTK and Web | Real GUI/browser and lifecycle scopes PASS; native Windows USER transfers with absent/existing LOCAL PASS; actual compatible supply/default/override/Clear update PASS |
| Android transfers and deployment | Portable-only, absent LOCAL seed and existing LOCAL transfers PASS; actual APK/supply update/default-versus-override PASS |
| Android environment and generic composition | Live/stopped OS settings and unchanged-startup comparison PASS; completed missing-binding negative PASS; MinimalApp and ordinary Debug fresh-policy checks PASS |
| Android functional UI | Seven distinct baseline cases plus the new native disabled-state case PASS; two Home/Back then native Recents-dismiss cases NOT PASS; no blanket 9/9 claim |
| Android final palette-only appearance/disabled-state regression | PASS, 2/2 narrow cases in 52.929s; native disabled text state and LOCAL cold restore |

The Recents failure was reproduced independently on stock Android Settings on the
same emulator with validated thumbnail geometry and genuine native touch input.
This supports a launcher/input acceptance blocker rather than an established
Catalog-specific regression, and does not count as successful native dismissal.
The separately verified onStop persistence/cold-load boundary remains distinct.

Evidence:
[Windows/common corrections](validation/nonapple-layout-local-canon-fixes-2026-11-16.md),
[Linux/Web](validation/window-catalog-linux-web-local-layout-2026-11-17.md),
[Android](validation/window-catalog-android-settings-2026-11-17.md), and the
[30-rule Canon audit](validation/windows-canon-ultra-audit-2026-11-16.md).

No actual OS-image replacement/OTA was executed; density/font/night-mode changes
and application/supply updates do not establish OS-image-upgrade compatibility.
Actual Win7, physical mixed-DPI/multiple-monitor acceptance, real screen-reader and
full High Contrast/accessibility matrices, Apple implementation/runtime, other
unexecuted environments and Release packaging remain NOT RUN. Platform reports
retain additional limits such as Xvfb versus Wayland and headless browser tab-hide.
The historical 52-process portability matrix was not rerun under this new schema.
