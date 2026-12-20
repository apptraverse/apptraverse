# AppTraverse integration review for the S0 prototypes

The common baseline is `16c18d55c71e931e13c3284232bc6da3bac9fee5`.
Each result below refers to a particular test and source revision. A compiler
check does not establish native input, rendering or persistence behavior.
Physical device runs used isolated application identifiers or test profiles.

## Rules and checks

| Contract | What the integration exercises |
| --- | --- |
| [Application](../architecture/ApplicationCanon.md) | Graph construction, required type registration, failure at the load boundary, event-only mutations, deterministic replay, separate exporters and load-only consumers, and independent writable roots. |
| [Prefab and Clone](../architecture/PrefabAndClone.md) | Typed lazy references, new occurrence identities, retained origins, independent constant BACKING and rejection of an origin supplied by the wrong peer. |
| [UI architecture](../architecture/UIArchitectureCanon.md) | Native input through the model proxy, publication to the UI mirror, lifecycle decisions in the model and stable controls across ordinary updates. |
| [UI components](../architecture/UIComponentCanon.md) | Shared presenters, platform resource ownership, native measurement, event routing, registration and teardown. |
| [UI behavior](../architecture/UIBehaviorContracts.md) | Localization, device appearance, accessibility names, monitor placement, list anchors, offline restoration and native restart where implemented. |
| [Distribution](../architecture/DistributionCanon.md) | Release progression, preset selection, replacement, rollback and interrupted delivery in the isolated lifecycle targets. Replicated applications also exercise their synchronization contract. |

The regular prototypes use the current S0 schema with a matching authored
supply. A transfer copies the portable USER state into a separate installation
and retains its LOCAL state. No migration from a previous prototype is part
of these runs. Runtime queues, handles and platform credentials stay out of
portable snapshots.

## Desktop and headless evidence

- **Calendar.** The three graphs put connection status, Connect, Refresh,
  Disconnect, language, theme, widget horizon, list period and meetings in
  the main window. The separate widget contains the clock and nearest meeting.
  Tray commands stay outside the widget. GTK exposes a header menu when the
  panel is absent. Loss of the XEmbed owner requests a model transition, even
  when a window manager reparents the old icon.
- **Calendar persistence.** The model test transfers USER between profiles
  with distinct LOCAL settings. A visible row is anchored by meeting identity
  and start time. The native recovery fixture starts online, restores cached
  meetings without connectivity, then refreshes when the service returns.
  These test meetings are synthetic. The Windows MSAA and GTK ATK checks
  read the four picker names in English, Russian and English again. The GTK
  check also verifies the visible header after each switch.
- **Identical calendar rows.** In the Win32 and GTK offline tests, the
  provider returns 24 meetings. Two adjacent meetings have different
  identities and identical labels and times. The test scrolls to index 4,
  exits, starts offline and verifies that index 4 is still at the top.
  Pressing the native Refresh button swaps the two identities while leaving
  every label in place. Both native lists move to index 3 to keep the same
  meeting at the top. GTK also verifies the published identifier and checks
  that clock ticks leave the pixel offset alone.
- **Calendar on macOS.** At `c9f6254c` three headless checks and two native
  scenarios passed. The cold offline test kept the same meeting as its index
  changed from 4 to 3. The SwiftUI scroll offset changed from 108 to 81 pt.
  Disconnecting shrank the widget from 420 by 279 pt to 250 by 156 pt.
  Reconnecting expanded it again without scrollbars or window displacement.
  Quit worked in both languages. The test used one display at 2x scale.
  The clock bridge coalesces pending ticks to bound the number of model
  commands waiting when the application closes.
- **WindowCatalog and Surface UI.** A list anchor records the row and the
  offset on the device. The optional Surface test checks both supplied graph
  variants. Add and Remove affect the USER topology. The active window,
  native stacking order and their Events belong to a separate LOCAL root.
  The test replays both journals, reopens the profile and verifies unchanged
  BACKING. It imports larger and smaller USER graphs without rewriting
  the recipient's LOCAL archive. Missing windows are filtered from the
  presented order. Their stored references can become active again.
  On macOS, the mounted catalog restored a 112 pt scroll position with
  16 pt of the same row above the viewport. The Russian Open button
  opened the selected window. Dispatching the row's AX Press action
  remained unverified. On the physical iPhone 11 Pro, the isolated
  application launched. Both XCTest attempts timed out while enabling
  automation before the first gesture. See the
  [Apple checks](window-catalog-apple-canon-2026-12-19.md).
- **MinimalApp.** The exporter, embedded test, headless transfer and native
  Windows acceptance exercise the separate Main and Detail compositions.
  On a physical Galaxy A01, the ARM32 load-only fixture at `f37ad43a`
  retained the Applied title and disabled Apply button after a cold restart.
  An isolated third profile combined that USER with a different LOCAL that
  had Detail open. The new process restored Detail first. Closing it exposed
  the transferred Applied title. The source archives remained untouched.
  In Chromium, transferring USER into a profile with Detail closed kept the
  recipient's LOCAL bytes unchanged across import. A new browser process
  displayed the transferred title with Detail still closed.
  A separate Web regression revealed that a selection in a newly opened
  Detail sometimes appeared only after an unrelated resize. The application
  now attaches the model notification callback to newly loaded Detail
  controls reached through the application root.
  The [distillation report](minimal-app-distillation-2026-12-19.md) and
  [Apple results](minimal-app-apple-s0-2026-12-19.md) specify the entry points
  and native coverage.
- **Shared Chat.** The sender clones typed Events and the receiving runtime
  validates them against its own supply. Wrong origins, replaced payloads,
  missing origin data in checkpoints and supplied copies of constant
  prefabs have rejection tests. The opt-in room replica stores portable
  room objects and the device delivery ledger under distinct owners in one
  atomic checkpoint. A transfer uses only room-owned records. The Windows
  list presenter owns its accessibility registration through teardown.
  The [native and Web report](shared-chat-english-canon-2026-12-19.md)
  and [Apple report](shared-node-chat-apple-s0-2026-12-19.md) distinguish
  local peers, physical devices and unsupported automation.
- **Shared Editor.** The editor uses authored origins for document, title,
  UI fault, session, push, mailbox and updater Events. The headless scenarios
  exercise restore and prevent redelivery of acknowledged messages.
  On macOS the embedded load-only and model tests passed separately.
  The earlier full UI-model timeout remains open. The installed SDKs
  lack the SwiftUI TextSelection API required by the native editor.
  See the [Apple report](shared-node-chat-apple-s0-2026-12-19.md#shared-editor-availability).
- **UpdateLab.** The [device preset report](update-lab-device-presets-2026-12-19.md)
  covers the two supported desktop targets. Windows and Linux each passed
  44 lifecycle processes, 16 installed bitmap processes and two unit binaries.
  Device presets passed 12 Windows and 13 Linux processes. These checks use
  their own executable versions and profiles.
- **Optional desktop examples.** Dynamic Objects clones its Add and Remove
  Events from typed references authored by the supply exporter. The headless
  test covers new identities, constant origins, a repeated removal, replay
  and a USER transfer to another LOCAL. The Windows main-window and dynamic
  consumers opened their embedded graphs and passed the native smoke tests.

## Integrated runs

| Revision | Configuration and coverage | Result |
| --- | --- | --- |
| `8101dd1b` | Windows x64 Debug, selected headless and Win32 CTest targets | 25/25 |
| `8101dd1b` | Windows x64 MinSizeRel, Calendar headless and Win32, embedded ChatSession and SharedSync | 10/10 |
| `8101dd1b` | Linux x64 Debug under WSL, selected headless and GTK tests on Xvfb with Openbox | 73/73 |
| `08c92335` | Windows Debug Shared Chat UI model, two-profile checkpoint and two native local peers | All three passed |
| `08c92335` | GTK WindowCatalog with a native scroll, cold restart, missing row and restored USER | All five launches passed |
| `81227374` | MinimalApp after the Detail fix, Windows headless, export and native acceptance | 3/3 |
| `81227374` | MinimalApp Linux headless, disk round trip, plus five GTK lifecycle launches | 2/2 and 5/5 |
| `81227374` | MinimalApp in WSL Chromium with WebAssembly, separate profiles and a direct Playwright launch | 7/7 phases and browser smoke passed |
| `3f8c50fa` | Galaxy A01, updated ARM32 MinimalApp with the original supply | Immediate selection, Apply, reopen and cold restore passed |
| `0f2afb21` | Surface UI two-profile headless test on Windows and Linux, Win32 and GTK native cold restart, WebAssembly in Chrome | Passed on all three backends |
| `282d0b29` | Main Window Runtime and Dynamic Objects on Windows, including exporters, consumers, prefabs and native restart | 6/6 |
| `f1a831cb` | macOS Debug Shared Editor, embedded UI load-only and headless model CTest targets | 2/2 |

Surface UI uses the standard desktop profile directories. In an isolated
Linux session, two launches without arguments restored the same 579 by 391
client area at (179, 156). USER was in the XDG data directory and LOCAL in
the XDG state directory. The X11 test used Openbox and `GDK_BACKEND=x11`.
The Chrome test exercised tab selection, window removal, translation, narrow
layout, persistence through IDBFS and shutdown with no retained handles.

Main Window Runtime and Dynamic Objects use separate Debug exporter programs.
The native applications resolve the standard desktop profile by default.
Both Debug applications and both load-only executables rejected
`--distill-only` with exit code 2 and produced no output directory.

The GTK catalog retained the row at index 8 and its 7-pixel offset. Replacing
USER with a smaller catalog left the device's anchor dormant. Restoring the
original USER brought the row back to the same offset. The test compared
USER bytes before and after scrolling and checked that importing USER left
the recipient's LOCAL file intact.

In a separate X11 run the GTK Detail window responded to row B activation.
Apply cleared selection and disabled the button. Reopening Detail retained
the applied state. After activating row A and closing the main window, a
cold launch restored both windows with the expected titles. The corresponding
Android test retained row A, the disabled button and both archive hashes
across the cold launch. The Web regression ran under Chromium and the
headless negative control timed out waiting for a publication on the
original code. The fixed model published the selection immediately.
The browser smoke covered three reloads, detached controls, shutdown and
release of the remaining Emval handles. A separate Windows Playwright run
attached to the WSL browser over CDP intermittently stalled at
`loading-workers` during rapid reload. The direct Linux Playwright run
completed with the same Chromium executable and Wasm module.

## WindowCatalog on Web and Android

The Chromium WebAssembly test reopened the catalog in a new browser process.
The top row retained its 12-pixel offset. Scroll changed LOCAL and left
USER byte-identical. The missing-row test restored the original anchor
after returning the original USER.

On a physical Galaxy A01, a cold start originally restored a scroll offset
against the preliminary 129-pixel row height. The final layout used 91 pixels.
The presenter now reapplies the anchor when native measurement changes
before the first user input. With `6a62dd8e` the selected row index 8 and
45 DIP offset resolved to 818 pixels. A second run rebuilt the Android Java
sources at `4db8a133` with the same verified ARM32 WindowCatalog native
library from `f4ec413b`. Both runs used an isolated 60-row USER, a native
swipe, background save, process stop and cold restart. The 654 by 861 pixel
list area excluding the scrollbar matched exactly before and after each
restart. On the profile from the earlier failing run, the same row returned
within one physical pixel of its original position after DIP rounding.

## Test configuration

The selected suites use separate Debug and MinSizeRel build directories.
The desktop checks enable `BUILD_TESTING`, `APPTRAVERSE_BUILD_EXAMPLES` and
`APPTRAVERSE_BUILD_CALENDAR_DEMO`. The optional desktop examples also need
`APPTRAVERSE_BUILD_LEGACY_EXAMPLES`. Windows Chat fixture targets use
`APPTRAVERSE_BUILD_WIN32_CHAT_FIXTURES`. The Linux run enables
`APPTRAVERSE_BUILD_SHARED_EDITOR`. The GTK tray regression requires Xvfb,
Openbox and X11. It starts a private panel and ends that panel process
while the calendar is hidden.
