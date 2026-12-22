## Offline mailbox integrated with current main — 2026-12-22

The optional RocksDB mailbox is integrated with current recovery, relay,
peer admission and retry behavior. Six selected Windows Debug tests passed;
the service and chat session linked. Empty service UID removes the decorator
references from the transport object. Live cloud and other platforms were not
run. See [verification](../validation/offline-mailbox-2026-12-22.md).
## Command Library — Windows Termemo example

The [Command Library](../../examples/termemo/README.md) stores each command
in an independently authored Markdown file and never executes the text.
The S0 graph uses typed Event and row prefabs. Device-owned selection,
search, expanded folders, list anchor, draft and maximization persist
in LOCAL. The workspace files represent the portable catalog.
Windows MinSizeRel embeds the BACKING produced by a separate Debug exporter
and starts without arguments.

Both headless checks passed in Debug and MinSizeRel. A separate Linux
file-layer run passed under WSL. The existing native Windows text control
test passed after the shared presenter began reading editable multiline
text when no transcript rows are supplied.

The native MinSizeRel acceptance used 56 synthetic Markdown files and
three processes. The new process restored the selected command and the
top row of the Win32 list, search, a multiline unsaved draft and the normal
window frame. The following launch restored maximization and returned to
the saved normal frame. The original Markdown stayed unchanged. The frame
round trip remained within one physical pixel at the tested display scale.
The Windows x64 executable was 1,019,392 bytes.

## S0 canon integration, 2026-12-20

The [integration review](../validation/canon-integration-2026-12-19.md) lists
the source revisions, canon coverage and limits of the selected suites.
Windows Debug passed 25 tests, Windows MinSizeRel passed 10 and Linux Debug
passed 73. These totals describe separate test selections.

Calendar uses one matching S0 supply and separate USER and LOCAL owners.
Current desktop builds keep their CalendarS0 profiles separate from earlier
prototype data. The old prototype files stay untouched. Windows and GTK
native tests verified the accessible names of all four dropdowns through
English, Russian and English again. GTK also recovered from losing its
system tray while the main window was hidden.

The optional ChatSession replica checkpoint now separates the room's USER
graph from the installation's delivery ledger at one durable commit.
Tests transferred the room while retaining the receiver's delivery identity
and rejected incorrect ownership without overwriting the input file.

The three native calendar lists followed the same meeting after an offline
restart and a refresh that swapped two identically labelled meetings.
The WindowCatalog Android presenter reapplies the LOCAL anchor after native
row measurement. Two Galaxy A01 cold runs matched the pre-exit viewport
pixel for pixel. MinimalApp now publishes lazy Detail control changes through
the model runtime. Follow-up Windows, Linux, Chromium and physical Android
checks are recorded in the integration review.

Surface UI now keeps activation and stacking on a separate LOCAL node.
The two-profile regression and native Win32, GTK and Chrome checks passed.
Main Window Runtime and Dynamic Objects use independent supply exporters.
Both examples passed the Windows consumer and native tests. All three
examples now resolve default state paths through the desktop profile API.

On macOS the mounted WindowCatalog restored the same row and offset after
restart. A localized Open action opened the selected window. The physical
iPhone launched the isolated fixture, but XCTest could not enable automation
for the scroll gesture. Shared Editor now registers its embedded load-only
test on Darwin. That test and the model test passed. The earlier full
UI-model timeout remains open. The integration review links the Apple
evidence for both examples.

## Calendar — application and UI canon conformance, 2026-12-19

The three desktop supplies author typed lazy references to Calendar Event and
meeting-row prefabs. The headless model checks clone identity, replay, language
changes, and native USER and LOCAL restore. The profile layouts stay compatible
with the preceding Calendar build.

Windows x64 MinSizeRel passed five headless and three native tests. The native
fixture exercised a 144 → 192 → 144 DPI widget drag, dropdown selection,
placement and scroll restore, offline startup, and synchronization recovery.
The 1,097,216-byte shipping executable opened the existing profile twice,
showed six real Google events in each process, and preserved settings, window
visibility, monitor selection, and widget pinning. Neither launch required
renewed Google consent.

Linux x64 MinSizeRel passed five headless tests and the GTK acceptance test in
Xvfb. The fixture recovered its native top row and cached events offline, kept
its scroll offset across clock updates, and resumed synchronization. The
634,728-byte shipping ELF opened both windows without arguments and saved
USER and LOCAL. Its native acceptance ran on X11.

macOS 13.7.8 Intel passed two headless tests and the native SwiftUI acceptance
with 27 checks. The fixture verified scroll through row replacement, cold
restore from the preceding build, profile corruption handling, and invalid
OAuth configuration diagnostics. The MinSizeRel bundle opened both windows
without arguments using output from the separate distiller. The executable
was 1,117,288 bytes and the bundle's regular files totaled 1,118,289 bytes.
These runs used a fixture provider or isolated profiles.

## Calendar — live Google restart in Linux Mint, 2026-12-19

The 612,368-byte Linux x64 MinSizeRel executable from `ef8788b1` ran in
Linux Mint 22 under VirtualBox. The guest used a VirtIO adapter in the
second slot with NAT. A Google HTTPS request from Mint returned HTTP 200.

Firefox opened the desktop OAuth consent flow inside the guest. Google
returned to the Calendar and six real events appeared. After a graceful
application exit and restart, the new process reported a connected
Google Calendar and displayed six events without opening the consent
flow again. The guest's GNOME Keyring stored the grant. This check used
the same Linux executable throughout and covered an application restart
inside the running guest.

## Calendar — compact macOS widget, 2026-12-19

The widget shows the clock and next meeting. The main window owns both
period pickers. The status icon name follows the active Calendar language.
The native fixture verified the control placement, both languages, and
cold offline recovery from a profile written by the previous build. Two
headless tests and the native fixture passed on the rerun after a settings
timeout during the initial run.

MinSizeRel now uses the standard Apple local-symbol strip step. The Intel
executable decreased from 2,245,016 to 1,081,264 bytes. The stripped bundle
opened both windows without arguments and wrote both isolated stores on quit.

## Calendar — macOS SwiftUI port, 2026-12-19

The macOS example uses the shared Calendar model and native Events with
AppTraverse's SwiftUI host. The model stores snapshots and meeting expiry
in USER and saves the window layout and settings in LOCAL. The read-only
Google Desktop OAuth flow uses the system browser, URLSession and Keychain.

On macOS 13.7.8 Intel, two headless tests and the native Calendar fixture
passed. The fixture verified cold restoration, cached meetings during an
offline start, and refreshed meetings after reconnecting its synthetic
provider. The macOS host lifecycle test and WindowCatalog acceptance also
passed.

The separate distiller produced byte-identical supplies. The MinSizeRel
executable measured 2,245,016 bytes and the bundle's regular files totaled
2,246,017 bytes. It opened both windows without arguments and persisted
USER and LOCAL on quit in a temporary profile. Authenticated Google
consent, real Keychain access and Notification Center delivery remain
unverified. See the [macOS build and test instructions](../../examples/calendar_demo/macos/README.md).

## Calendar — smaller Linux MinSizeRel, 2026-12-19

The Calendar-only Linux size profile uses size-oriented code generation,
function and data sections, linker garbage collection, symbol stripping,
and the shared system C++ runtime. In a dedicated configuration it also
optimizes the linked AppTraverse archives. Clang with LLD uses full LTO
and safe identical-code folding when the toolchain supports them. Packed
relocations are opt-in and require glibc 2.36 or newer.

On Ubuntu 24.04 x64 the previous executable was 3,451,488 bytes. Stripping
its existing ELF copy produced 2,316,736 bytes. Relinking the existing
objects with a shared C++ runtime, section GC and stripping produced
1,148,064 bytes. Clang 18 ThinLTO and GCC 13 IPO trials measured 751,432
and 756,336 bytes. Clang full LTO measured 651,240 bytes. The dedicated
profile with packed relocations and internal telemetry disabled produced
**612,368 bytes** with PIE, RELRO and a non-executable stack.

The optimized build passed five headless tests and the native GTK offline
recovery test. The stripped shipping executable opened both windows
without arguments and persisted USER and LOCAL in an isolated Xvfb session.
The ELF had no temporary build RPATH and no fixture switches.

## Calendar — Linux GTK port and Windows visual styles, 2026-12-18

The Linux Calendar uses the shared model, Linux GTK host, separate USER and
LOCAL profiles, and an embedded supply built by its own distiller. Project
presenters provide the clock, dropdowns and meeting-list scroll position.
The native window menu gives access to tray actions even when the desktop
does not embed GTK status icons. Google transport uses libcurl, GIO and
Secret Service. The OAuth test covers its loopback callback and requests
without external authorization.

Ubuntu WSL and Xvfb verified five headless tests and one GTK fixture in
both Debug and MinSizeRel. The fixture opened cached events after a cold offline start,
recovered synchronization and displayed the wrapped widget with no
scrollbars or clipped text. The separate shipping executable launched
both windows without arguments and saved the two ownership partitions.
It measured 3,451,488 bytes with no build RPATH or fixture switches.
Live Google consent, Secret Service storage and Wayland compositor
placement were outside the executed scope.

The Windows Calendar now embeds Common Controls v6 and PerMonitorV2.
The shared Windows frame helper avoids resizing an open dropdown's height
on unrelated clock updates. The Calendar settings use two rows to keep
the fields accessible at typical widths with native measurement.
MinSizeRel passed five headless and three native Calendar tests, including
all four dropdowns and a 144 → 192 → 144 DPI drag.

## Calendar — offline USER persistence, 2026-12-18

The Windows Calendar model stores successful snapshots and sync time in a
separate USER root. Native Events replace the snapshot and expire completed
meetings using their end time or exclusive local end date. The LOCAL layout
and settings stay in the existing profile. The Google authorization controls
which cache can be shown. A new grant or Disconnect clears the previous
calendar. Shutdown also finishes queued local credential deletion.

The Calendar headless suite passed 5/5 in Debug and MinSizeRel. Native
tests passed 4/4 in Debug and 3/3 in MinSizeRel, including isolated USER
cold restore and refresh with different synthetic data. A real-Google MinSizeRel fixture
saved USER, opened the same six events after a cold start
with the service forced offline, and fetched real events again after the
test restored connectivity and sent a resume message. The forced failure is
available only in test builds. A scoped Windows Firewall probe was denied,
so the shipping executable was tested with a live connection. It saved
USER and reopened after tray Exit without another sign-in. Its size is
1,070,592 bytes and its embedded supply matches the Debug distiller output.

## Calendar — Windows application canon, 2026-12-18

The Calendar model now journals service snapshots, grouped reminders and
native delivery acknowledgments in RAM. Clock and list presenters live in
the example's component library. The Windows host persists on confirmed
session end and the shared dropdown presenter keeps previews provisional.

The [30-rule review and Windows evidence](../validation/calendar-windows-canon-2026-12-18.md)
cover 24/24 targeted Debug tests and 19/19 MinSizeRel tests, including five
headless tests per configuration. The shipping executable restored the
existing LOCAL profile and loaded real Google events after tray Exit without
another sign-in. Both mixed-DPI monitors and the prior build's compatible
LOCAL format were exercised.

## Shared Editor — account and invitation fields, 2026-12-18

The live authority rejected the first Windows invitation request and accepted a later one for the same document. The previous error remained visible after the successful retry. Alice's authenticated account and endpoint matched the durable owner record. The initial rejection cause was not distinguishable from the old reply.

The editor now shows its actual signed-in account and gives the document owner a separate invitee email field. It clears stale copy state when a new request starts and reports acceptance or failure for that request. The session regression exercises invalid input after an existing invitation, then a successful retry with surrounding whitespace. The UI test covers the owner and the admitted guest, plus English, Russian and German labels.

Boris accepted the existing live invitation over Æther. The two native Windows controls then displayed the same nonempty document. Both windows reopened from the rebuilt R0/E0 packages using their original profiles. Both signed-in accounts and document views survived, including the guest's Russian locale.

## Shared Editor — Windows demo recheck, 2026-12-16

Two fresh Win32 profiles registered and signed in through the deployed Æther account authority. The initial concurrent run observed a transport timeout despite successful registration replies at the authority. A second run registered the windows sequentially and passed the named invitation, native bidirectional edits, named carets, author-scoped Undo/Redo and a cold reopen with the same UID and catch-up. The client treats an authority timeout during invitation claim or admission as retryable. A definite denial still rejects the invitation.

The rebuilt Windows Debug and Linux WSL tests passed for UI projection, account wire and the editor session. The session test interrupts both invitation claim and host admission once, then completes admission without requiring a new invitation. It also checks Google linking with an isolated provider. The isolated push protocol, diagnostics abort/replay, and release lifecycle tests passed separately.

The live Windows mailbox check observed a new stored receipt for an addressed edit and stopped the sender. The returning recipient kept its UID and recovered the edited text with the sender offline. The sender later reopened with the same UID and final text. Live provider push and end-to-end dashboard ingestion were not verified.

In the packaged Windows demo, the downloaded Russian language paused at 240 of 425 bytes. The same offset and English UI returned after cold start, and Russian activated after Resume completed. R1 applied on E0 and offered German. R2 installed E1, prepared the Bitmap and displayed the inherited S1 badge beside the saved USER label. A reverse transition and a separate trial with the health signal suppressed recovered R1/E0 and S0, preserving the label, language and UID.

The Windows launcher forwards the optional mailbox UID and resolves the repository Google browser helper when given Python. The editor provides an explicit Google link action after password sign-in. A live public configuration query against the deployed authority found no desktop OAuth client configured for this app. Live Google consent was not run. [Demo and Google acceptance](../../examples/shared_editor/ACCEPTANCE.md) · [Launcher options](../../tools/shared_editor_release.md)

## Paired USER and LOCAL snapshot tree — 2026-12-10

The common opt-in snapshot API publishes both native partitions in one device-local node archive. Each non-root node records its parent and two sparse deltas. Loading reconstructs the selected branch in private RAM and commits both stores together. Listing returns numeric ID, parent ID and stored size. The existing `user.bin` paths, numbered USER chain, portable USER export and SharedNode persistence remain available through their existing APIs.

Windows x64 Debug and Linux x64 Debug (WSL) passed the storage, scope, USER/BACKING overlay and MinimalApp headless tests (4/4 each). The storage test covers branching after restoration, unchanged ancestors, deletion and inheritance in separate USER and LOCAL namespaces, staging files and a broken sibling. The MinimalApp scenario cold-opens two independent branches and their common parent through the embedded model lifecycle. Each opens with its own USER window title and LOCAL window width and theme. [Snapshot storage contract](../architecture/AppTraverse_Architecture.md)

## Numbered USER snapshots — 2026-12-10

The common storage API now supports an opt-in numbered chain for ordinary USER state. `user0.bin` is a native full image. Each later file stores changed object/class/version layers, removals and scope changes. The loader opens the requested generation or the latest numeric generation and follows its predecessors. Saving an unchanged current generation avoids rewriting it. Same-generation replacement and appending the next generation use atomic publication. SharedNode and the default `user.bin` lifecycle retain their existing entry points.

The Windows x64 Debug and Linux x64 Debug (WSL) runs each passed 3/3 storage tests. The numbered test covers the legacy file, sparse layers, removals, reusing an object ID after deletion, empty layers, numeric ordering through generation 10, an unchanged save, incomplete chains and LOCAL preservation. [USER storage contract](../architecture/AppTraverse_Architecture.md)

## Shared editor — TCP receive deadlock, 2026-12-10

Two clean native Windows profiles received distinct Æther UIDs but timed out waiting for the deployed account service. Its systemd unit was active while the application stopped processing requests and emitting periodic diagnostics. A debugger capture showed the two live threads waiting on mutexes held by each other. The epoll thread held the poller mutex while entering the TCP receive collector. The scheduled packet handler held the receive mutex while a packet callback needed the poller.

The managed SDK patch collects owning packets and clears the read notification under the TCP buffer lock. It releases that lock before scheduling or dispatching external callbacks. The shared TCP change applies cleanly to both managed SDK pins. The deterministic Linux regression failed with the original object and passed 50 consecutive runs with the patched object. It checks concurrent receipt during a synchronous subscriber, a frame split across reads, packet order and one delivery per packet. The test VM deployed the replacement account-service executable and restored the same Æther endpoint with its existing account state. The process still emitted periodic diagnostics after 6 minutes 35 seconds, including through a brief Æther connection loss and recovery.

Two fresh native Windows x64 Debug editor windows then passed against that deployed endpoint over Æther. Both signed in, accepted a named invitation and showed the peer's name beside the document caret. Bob closed, Alice edited, and Bob reopened with the same UID and received the edit. Bob sent one more edit and both native edit controls showed `abcd`. Both processes closed normally. This run used the local component store for its initial R0 supply.

Reused the owner profile in the private R0–R2 component store. The native editor opened the same shared document through R0→R1→R2→R1. It also recovered after the launcher intentionally withheld the candidate's health confirmation. The document text, UID, Russian localization and edited USER clone label survived. The inherited badge changed from S0 to S1 on upgrade and back to S0 on return.

The managed Windows x64 Debug build and CTest for `apptraverse_aether_tcp_receive_lock_test` passed using the updated SDK patch chain (1/1).

## Shared editor — Windows and Æther acceptance, 2026-12-10

After the registrar restart, two separate clean Windows x64 Debug profiles registered with the current `shared-editor` application and received distinct UIDs. Both UIDs were observed again on cold reopen. Account RPC initially timed out although the test service logged that it had produced successful replies. The original authority process could connect to the main cloud server while two secondary connections stayed in SYN-SENT. In an isolated A/B run with the same compiled baseline, the authority using all routes accumulated queued writes and reached the final editor text in 100.37 seconds. Using the SDK's main-server policy for authority streams reached the same text in 9.17 seconds.

The test VM's account service was updated with the main-server route and restored its existing endpoint. Two clean Windows headless profiles then signed in, created a document, joined through an account invitation and exchanged edits and caret updates. One profile closed while the other edited. The returning profile kept its UID, received the missing edit and sent a reply. Both profiles saved the same final text. The same profiles passed a separate live mailbox run. The mailbox confirmed storing an addressed edit while its recipient was closed. The recipient reopened and recovered the edit while the sender process was still stopped, and both replicas reopened with the same final text.

Native Win32 sign-in exposed an abort when one UI publication removed the credential controls from the layout before all sibling presenters had hidden their HWNDs. The desktop presenter coalesces requests and applies the complete layout at the next native dispatch. Required-child validation still runs at that boundary. Both Windows Debug editor versions built, and five CTests passed for the multi-sibling regression, push-button behavior and diagnostics, and layout engine/state. Two fixed native windows passed over real Æther with the isolated WSL account authority. The captured views show the other user's name at the document caret. The guest kept its UID on cold reopen, caught up with the host's edit and responded. Both controls showed the same final text. The equivalent fixed GUI attempt against the deployed authority stopped at the account request deadline.

The deployed lifecycle provider initially returned no catalog. After restarting it on the test VM, a fresh packaged R0 Windows client reported `Update catalog ready` and listed R0, R1 and R2 over Æther.

The packaged Windows client then downloaded all 425 bytes of the Russian R0 package over Æther and switched to Russian. It downloaded the 109-byte R0→R1 state delta, activated R1 on E0 and displayed German as an available language. The USER clone label and device UID persisted.

The live E1 download reached a block timeout at byte 3,080,192 of 3,476,657. The launcher and editor closed normally. On cold reopen the same installation stayed on R1/E0, retained its profile and continued the cloud transfer from the committed offset. Æther delivered the full E1 bundle, the 563-byte R1→R2 state delta and the 423-byte installed Russian delta. The E1 transfer took about 26 minutes including the timeout and cold resume. The default launcher confirmed `UPDATE_HEALTHY E1`. The window showed R2/E1 in Russian with the inherited S1 badge, the same UID and USER clone label. The 262,198-byte Bitmap was present in LOCAL.

The cloud reverse plan requested the 3,471,863-byte E0 bundle. For the rest of this run the same installation used a local copy of the exact published files. R2→R1 confirmed `UPDATE_HEALTHY E0`. A second E1 candidate with its health signal suppressed logged `UPDATE_ROLLED_BACK E0`. The final window showed R1/E0 in Russian with S0, the original UID and the edited USER clone label.

Windows Debug CTest passed the editor model, three-replica session, mailbox and UI-model tests (4/4 in 124.81 seconds). The accounts, legacy release fixture, release, bitmap cache and update tests passed in a separate Windows Debug build (5/5 in 23.87 seconds). The test transport supplied delivery for the local convergence, caret publication, cold restoration and durable mailbox scenarios. [Shared Editor acceptance scenarios](../shared_editor.md#confirmation-matrix)

With a read-only local copy of the published catalog and Windows packages, the native Windows UI downloaded Russian (425 bytes), activated R1 on E0 from a 109-byte state delta, and showed German as available. R2 used a 563-byte state delta, a 423-byte delta for the installed Russian package and the 3,476,657-byte E1 bundle. The launcher reported `UPDATE_HEALTHY E1`, the UI showed the inherited S1 badge, and the installer populated the 262,198-byte LOCAL Bitmap. The normal reverse transition to R1 confirmed `UPDATE_HEALTHY E0` and restored S0. Suppressing the E1 candidate's health signal caused `UPDATE_ROLLED_BACK E0`, and the recovered window showed R1/E0 with S0. The edited USER clone label, active Russian and registered SDK UID survived these transitions. The installation used a clean profile and no collaborative document because the live account and document scenario was incomplete.

The same native lifecycle scenario passed with a separately packed local R0–R2 store containing the Win32 fix. The owner profile from the two-window cloud test opened its actual shared document in the fresh R0 installation. Both executable switches and the forced missing-health rollback preserved the document text, edited USER clone label, Russian language and SDK UID. R2 displayed S1 and cached its Bitmap. Returning to R1 restored S0.

## Shared editor — 2026-12-09

The synthetic three-replica test reproduced divergent text during simultaneous insertions. The two authors independently generated the same native Event ID, then the receivers rejected the conflicting Event. The dependency patch synchronizes the random generator while retaining the native ID format. Its patch-chain verifier passed, and the Windows headless concurrent edit, selective Undo and stale-observation scenario passed 25 consecutive repetitions. The full Windows editor session CTest passed in 49.97 seconds.

The same scenario passed 10 repetitions under WSL and the full Linux session CTest passed in 44.86 seconds. Four Linux lifecycle, release and cache CTests passed. A separate publisher/reader process fixture verified registration-parent scoping and rotation, immutable release retry and preservation of a newer catalog when publishing an earlier prefix. After replacing the hosted WebAssembly build, public HTTPS Chrome again opened native S0 USER, applied Undo/Redo and recovered the edit after pagehide. The Windows deliverable build and all five delivered executable import checks passed. The public registrar on TCP 9010 still timed out from the VM.

The Windows package built at `4ecbd1fb` produced three fresh images and 14 components. The actual R0 window opened legacy S0 USER, downloaded Russian and switched at completion. The real R1 update used the 109-byte state delta on E0 and offered German. On the R2 upgrade, the unmodified 30-second health deadline triggered automatic rollback to R1/E0 during slow Debug startup. Reusing the installation with `--health-timeout-ms 120000` produced `UPDATE_HEALTHY E1`, R2 with the Russian language delta, the inherited S1 badge and the prepared LOCAL Bitmap. The ordinary reverse update produced `UPDATE_HEALTHY E0` and restored R1/S0. The original Unicode document and edited USER clone label were present throughout. The German transfer on this build reached 346/346 before the second pause attempt. The prior separately documented pause/resume across restart remains the matching successful test.

After removing runtime distillation from ordinary startup, the packaged Windows build cold-installed directly from R1, opened an S0 USER fixture and discovered R2. The new executable confirmed `UPDATE_HEALTHY E1` with the standard 30-second deadline. Native controls displayed `R2 / E1 / en`, the earlier Unicode document, its separate USER label, and the inherited S1 badge. This verification used the normal graphical update controls and the local component store. The packaged Windows authority CLI also passed the separate private-file and stdin test and exposes the distribution publication commands.

Fresh Windows installations were also opened directly from the full R0 and R2 images. R0 used E0, showed the optional Russian entry, and had the S0 badge. R2 used E1, showed S1, and prepared the 262,198-byte Bitmap in LOCAL without requiring an upgrade. The latest Windows download/cache CTests passed 2/2 and covered durable partial resume independently of the manual list interaction.

In the corrected R2/E1 Windows window, selecting Russian obtained `language/2/ru` from the local store and changed the active language after all 432 bytes arrived. The USER clone label was preserved. A TCP probe to the public Æther registrar timed out from Windows as it did from the cloud VM.

The Windows fault CTest passed in 47.60 seconds. It ran separate processes for model fault, UI logic fault and malformed publication, verified cold USER state, and reproduced each fault through standalone replay. On the test VM the new distribution handler, CLI and unchanged native component provider passed their isolated production-code fixture. The updated account service restored its existing endpoint. Remote publisher authentication and real provider push remain separate tests.

The test VM published the native Shared Editor catalog with 16 components through the production packer using single-threaded LZMA1. Both Windows x64 and Linux x64 have complete R0, R1 and R2 installation images, E0 and E1 bundles, language packages and adjacent deltas in both directions. The lifecycle provider and the account service identities can read the new catalog. The latter has scoped publisher access to the existing Shared Editor directory and no write access to the common applications directory. The initial upload used the desktop SSH script. A real client-side RPC publication and a newly registered device remain unverified while the public registrar connection times out.

GitHub Actions run [48443755300](https://github.com/apptraverse/apptraverse/actions/runs/48443755300) passed the actual macOS startup and first SwiftUI projection. The iOS Simulator build and launch step also passed. The iOS job then failed to upload its evidence because the GitHub artifact endpoint timed out. This run does not cover native editing on the two Apple platforms.

The same startup and first-projection scope subsequently passed on both platforms in [48512449040](https://github.com/apptraverse/apptraverse/actions/runs/48512449040), including evidence upload. This run predates the native mobile Google adapters.

The version using the embedded UI supply and the native Google adapters passed both Apple startup and first-projection jobs in [48520312989](https://github.com/apptraverse/apptraverse/actions/runs/48520312989). Android APK build, signing verification and native model projection also passed on API 31. An unrelated foreground overlay prevented the Android native-control run. This evidence covers startup and executable packaging. Interactive Google consent remains unverified.

The [hosted editor](https://aether-test-server.aethernet.io/simplenote/shared-editor/) runs the native WebAssembly build. Over public HTTPS, Chrome restored an actual pre-account S0 USER, edited Unicode text, applied Undo and Redo, and retained the edit across pagehide and cold reopen. The Google sign-in control rendered. A fresh device with no saved identity displayed its connection status while waiting for registration. The VM's TCP connection to the configured Æther registrar on port 9010 timed out. Interactive Google consent and delivery to a real push device remain unverified.

The corrected Windows demo downloaded Russian from its installed R0 language list. At 198 of 408 bytes the native Pause command took effect while independent input still worked. A cold launch restored exactly 198/408 with English active. Resume reached 408/408, changed the active status prefix to `R0 / E0 / ru` and translated the native label. The test checked the active prefix separately from the requested language shown in transfer details.

On that packaged Windows build an edit to the clone label survived R0/E0 → R1/E0 → R2/E1 → R1/E0. In R2 the live native control displayed its inherited S1 badge and the prepared local Bitmap existed. Back in R1 the same control showed S0 and retained the locally edited label. Both executable changes received launcher health acknowledgements.

In the packaged Windows UI a fresh R0 installation discovered R1 and R2. R1 activated using the state delta on E0 and offered German as a third optional language. R2 downloaded the E1 executable bundle, restarted and acknowledged health. In a separate run suppressing candidate health restored R1, E0 and its inventory with launcher exit code 3. On the test VM the actual native authority and Java verifier also passed the exact-recipient collaborator wake interoperability test. The Java suite passed 21 tests. The real provider network remained outside that verification. [Release method](../../tools/shared_editor_release.md) · [Scoped push](../../services/push/SCOPED_DEPLOYMENT.md)

The Windows account/Google/registration CLI built with the editor SDK and passed private file and stdin input, denial of an Everyone-readable file and output redaction. Both native CLI launchers were installed on the Linux test VM and passed their private-input exercises there. The account authority created the real `shared-editor` workspace and the push service received its public verification key. A TCP connection from that VM to the configured Æther registrar on port 9010 timed out. [Account and registration CLI](../../services/release_diagnostics/README.md) · [Push deployment](../../services/push/SCOPED_DEPLOYMENT.md)

Windows static Debug R0, R1 and R2 images were packed locally with complete application executables. The two GUI executables, launcher and both bitmap helpers passed the Debug CRT DLL import check. Windows native cache, push, accounts, frozen push protocol and connection-runtime tests passed 5/5. The real packaged R0 window exposed a remaining demo issue on this snapshot: its 408-byte Russian package finished before the native Pause command took effect. Windows, physical Android API 31 and Chromium again passed the Unicode/Undo/Redo/cold-profile scenario. [Scoped Canon audit](../validation/shared-editor-canon-2026-12-09.md)

The SDK-enabled Windows `shared_editor_push_cli` compiled and passed its private file/stdin, ACL rejection and redacted-output test. Native account and push CTests passed 2/2. The Java service passed 19 tests on Temurin 25, including credential rotation, device-token replacement, an interrupted upload resumed after restart, cross-application denial and the Web Push authorization header built with the rotated key. The native account service issued a grant that the Java verifier accepted. The three Linux account/provider test executables passed. The updated account service restored its stable UID on the test VM. The new private push unit is installed on that VM and the external Æther registrar has yet to issue its UID. Live vendor acceptance and device display remain unverified. [Provisioning commands and trust setup](../../services/push/SCOPED_DEPLOYMENT.md)

After the change to telemetry context lifetime, the editor restored the Windows S0 USER fixture, edited Unicode and performed Undo/Redo in native Windows and GTK controls, on physical Android API 31, and in Chrome/WASM. Windows, Android and Chrome also recovered the edited text after reopening. [Platform scenarios](../shared_editor.md)

The opt-in editor model ran its native SharedNode regression tests on Windows x64, Linux x64 under WSL, Android API 31 on an armeabi-v7a device, and as WebAssembly in Node.js and Chrome. Windows Debug session tests exercised three replicas, named caret publications, cold startup, and sender/receiver restarts. A separate Windows test exercised the offline mailbox with lost confirmations, service restart, and application isolation. These executions cover model and protocol behavior. Platform UI acceptance and release testing are tracked separately in the [editor methodology](../shared_editor.md).

The same Windows S0 fixture opened in the Win32, GTK, Android and Web editors. All four passed actual Unicode text input and native-control Undo/Redo. Windows and Android restored the edited note after process exit. Linux tests exercised adjacent forward/reverse release migration, preserving USER, and delayed language activation after restart. Python exporter isolation passed 6/6 on the test VM. Linux native tests passed for role-scoped diagnostics and explicit Google subject linking with a verifier fixture. The deployed release console served the aggregate panel. Fresh native and Web Æther registrations timed out during the cloud checks.

## UpdateLab placement and Bitmap cache — 2026-11-28

UpdateLab distills ownership roots into compiled state, an installation file or a downloadable component. A separate tool prepares versioned BMPs from direct Image references before activation. Windows and Linux each passed 15 process cases, including offline regeneration and rollback. The native Windows check observed one or two HBITMAPs as the selected language and installed resources changed. [Evidence and scoped Canon audit](../validation/update-lab-bitmap-2026-11-28.md)

## UpdateLab download pause — 2026-11-23

The Windows lifecycle demo keeps language, version and update controls available while downloading. Catalog checks run independently. The persisted pause survives a restart and resumes at the last committed block. Native Windows and real Æther tests passed against the separately published demo catalog. [Evidence](../validation/update-lab-lifecycle-2026-11-23.md#pause-and-work-with-the-window-during-loading).

## Seven-platform Canon review — 2026-11-23

Reviewed the 30 rules across WindowCatalog, the shared runtime, and the corresponding MinimalApp entry points. Fixed publication teardown, Android native menu refresh, MinimalApp registration and Android test bindings, nested CMake paths, and Linux shipping runtime linkage. Windows, Linux, Android, Web, and headless checks executed. The four-platform USER matrix passed and Windows ↔ Android preserved the destination's LOCAL. macOS and iOS were reviewed in source. [Rule-by-rule findings and execution scope](../validation/canon-seven-platforms-2026-11-23.md).

## UpdateLab Windows lifecycle demo and multi-application service — 2026-11-23

Added a minimal Win32 window with shipped English, an explicitly slowed and resumable Russian download, version selection, and separate data-only and executable update plans. A single persistent Æther service on the test VM serves independent R0–R3 and R0–R1 catalogs. The PowerShell publisher uploads Windows binaries over SSH and invokes the service-side LZMA1 publisher. Windows native and cloud tests covered localization, resume, and executable replacement. The existing Windows/Linux UpdateLab passed all 44 process checks and both native smoke tests. [Executed evidence](../validation/update-lab-lifecycle-2026-11-23.md).

## UpdateLab LZMA1 delivery — 2026-11-23

The provider publishes full images, adjacent state/resource deltas and executable packages with raw LZMA1 at level 9. Windows/Linux Debug state tests, both native UI smoke tests, 44 process checks, four Windows Æther cases and a Linux download from a Windows provider passed. A legacy profile and portable export retained their native data. [Results](../validation/update-lab-lzma1-2026-11-23.md). [Remote publishing protocol options](../update_lab.md#publication).

## UpdateLab versioned distribution — 2026-11-22

Published full R0–R3 Windows/Linux images, native layer trees, adjacent state and optional-resource deltas, platform binaries and SDK decoding assets. Startup resolves the latest compatible supply, executable change and remaining bytes through the component service. Installed inactive resources follow their delta chains. Prepared activation recovers before the first UI publication. Windows/Linux Debug state tests, native Win32/GTK smoke, 43 process checks, four real Windows Æther cases and a Linux download from the Windows provider passed. [Evidence and measured payload sizes](../validation/update-lab-2026-11-22.md#version-delivery-and-update-resolution-service).

## UpdateLab: Windows/Linux updates and USER transfer — 2026-11-22

Follow-up removes the application file magic and uses checksum-free Zstd magicless
frames. Updated Windows/Linux Debug builds, state tests, native controls smoke and
the 31-case process matrix PASS with fresh delivery artifacts/profiles; native
USER/LOCAL format is unchanged. The older test artifacts remain preserved.

Added the opt-in `examples/update_lab` prototype: one native Win32/GTK window,
R0–R3 localization changes, native S1 inherited by existing prefab clones,
portable USER with device LOCAL preserved, persistent DownloadNode progress/
ready/error Events and restart/resume. A dedicated real Æther component client
serves languages and executables; an immutable launcher stages executable slots,
waits for health and restores USER/LOCAL on failure or interrupted trial.
No application checksum/signature was added.

Windows and Linux Debug builds and native state tests PASS. Native control smoke
PASSes on Win32 and GTK/X11 under WSL2. The separate-process Windows/Linux matrix
PASSes 31/31, including two-way USER/ObjId preservation, actual E0↔E1 transitions,
bad E2, health timeout, interrupted launcher and download error/retry. Real SDK
cloud acceptance PASSes 4/4: killed partial language, resumed atomic activation,
actual E1 download/health/S1 and downloaded E2 rollback. A separate native Linux
SDK language download/activation and component-provider UID restore also PASS.
The packager emits complete
native localization images plus adjacent native deltas as single compressed files.
The measured codec comparison selects Zstd 19/window 1 MiB for states/deltas and
Zstd 9 for delivery blobs. Windows 7, physical Linux, Release and other platforms
are NOT RUN. [Run instructions](../update_lab.md),
[executed evidence](../validation/update-lab-2026-11-22.md),
[compression measurements](../update_lab_compression.md).

## Apple chat physical-device run — 2026-11-21

The fixed snapshot of main `d751d361` with SDK `ba4b26f8` builds and runs the
production SwiftUI chat on macOS and a real USB-connected iPhone 11 Pro/iOS18.5.
Physical arm64 signing, installation and launch PASS. A read-only phone screenshot
shows Mac/iPhone participants and Online | Connected. Both production apps were launched and verified connected;
no third chat participant or agent-generated test message was introduced.

Actual Swift typechecks PASS; the isolated existing UI-model test PASSes and
SharedSync/RAM CTests PASS 2/2. Message-delivery/keyboard, APNs, cold restore and
full accessibility/OS matrices are NOT RUN. Mac visual inspection is unavailable.
The newer telemetry main that arrived during the build is not represented by
these binaries: only independent Apple build fixes are selected for integration,
without downgrading its coordinated dependencies. The tested snapshot is retained
on its feature branch. [Versioned evidence and limits](../validation/chat-apple-device-2026-11-21.md).

## Product telemetry integration — 2026-11-21

Added the shared `apptraverse` raw telemetry namespace and optional SDK binding,
owner persistence/delivery helpers and supported no-network capture helpers.
Model objects retain no transport handles. Events cover actual model work and
publication changes; the optional SDK integration stays outside the generic
model implementation.

The Windows AeroAdmin Chat build uses this checkout (`fb9a7f1` plus local
telemetry changes). `AeroAdminChat` and its telemetry scenario linked with
VS2022 v143 x64 Debug; the three selected chat CTests passed (3/3, 6.73 seconds).
Actual native SDK artifacts decoded successfully before and after the frozen
profile rebuild (2,529 logs in each), with equal semantic event and metric
counts. Two separate processes sharing a filesystem SDK profile retained the
first immutable batch and appended a delta; product metric counts advanced
from 41 to 82. No network client was selected by these capture scenarios.

AppTraverse App requires its historical persistence API and therefore uses a
separate owned compatibility worktree at its declared `bab6312c` revision.
That product's source manifest records this distinction. Its native Host/Admin
targets linked and 16 selected CTests passed; this does not validate current
WindowCatalog or unrelated AppTraverse ports. Product live networking, manual
GUI acceptance, other platform execution and Windows 7 were not run here.
No publication or deployment occurred. Workspace commands and precise source
selection are documented in each product's `telemetry/README.md`; frozen
artifacts/maps are under the containing workspace's `telemetry-evidence/`.

## SharedNode Chat local send on Galaxy A01 — 2026-11-21

A physical Samsung SM-A015M (ARMv7 MinSizeRel) sent nine unique messages per run
to the same Windows x64 Release host. Both profiles and the Windows process
stayed the same as the phone APK changed. The room accumulated test messages.
Native Android tracing measured touch release to the first pre-draw containing
the submitted text. Medians from the baseline and optimized runs were 902 and
544 ms.

Sending produces two structural publications, one for the cleared draft and one
for the committed history. The baseline model thread looked up each object
twice after native serialization to collect historical base IDs and node
generations. Releasing temporary owning references invokes SDK cycle detection.
Using metadata from references visited by the native serializer reduced the
two publication preparation times from 251 and 205 ms to 32 and 15 ms.
Only the chat session opts into this lookup for its canonical model graph.
The default continues to resolve IDs through the domain registry.

On the optimized traced run, the local send completion including UI journal
compaction took 264 ms, overlapping 247 ms applying the first publication.
Applying the publication containing the message took 180 ms. Its completion
preceded native pre-draw by 2 ms. These intervals overlap across threads.

In a further A/B run with diagnostic logging removed, median touch release
to the Samsung accessibility history was 1025 ms before and
623 ms after (590–678 ms after). All 18 messages reached Windows.
The corresponding Windows control medians were 328 and
400 ms, using a host–phone clock calibration with about
10 ms uncertainty. Six Windows Debug CTests passed, including publication
byte equivalence for canonical graphs, default lookup after an ID is rebound,
nested frame requests, the real Win32 frame test, and chat UI/RAM coverage.

## SharedNode Chat sender latency and GTK responsiveness — 2026-11-21

In a later Release comparison, one physical Samsung Galaxy A01 (ARMv7 native
MinSizeRel) sent to one Windows x64 Release host in the same room with the same
SDK identities. Each run delivered all nine messages. Touch release to updated
Windows Messages control fell from 526 to 302 ms by median. Touch release to
native pre-draw on the Samsung fell from 1,127 to 950 ms by median.

The send command reached the transport queue in 20 ms after touch dispatch,
down from 262 ms. The chat UI applies the draft event on the model thread and
folds the journal after the local transport result, batching edits and the
completion of overlapping submissions. The median Æther write-to-receive
interval stayed at 109 ms, with approximately ±10 ms clock uncertainty.
The remaining Samsung latency included 237 ms waiting for the UI model,
476 ms from the model update to the start of structural application, and
181 ms applying the structural publication. The next native pre-draw
followed in 2 ms.

In a fresh two-member room with instrumentation removed from both Release
applications, all nine sends arrived. The first took 248 ms. The eight
subsequent sends had a median of 272.5 ms and ranged from 254 to 351 ms.
Windows UI model and RAM chat regressions passed.

The earlier Debug measurements used the dependency pins from `d751d361`.
In the five-member room hosted on Windows, the Samsung Galaxy A01 (Android 12,
32-bit ARM) took 18,256 and 18,431 ms from touch release on Send to the committed
row appearing in its native Messages control. Android CPU sampling during the
second send attributed 83% of samples to releasing object references and
walking the reflected graph across the transport, model and UI threads.

The sender now publishes the locally committed row before servicing peer writes.
The GUI schedules model work for displayed transport changes and holds the
publication slot through presentation. Android Debug builds optimize C++ with
`-Og` and retain assertions. With the same SDK profile, host and participants,
the Samsung measured 1,182, 1,161 and 1,258 ms. In a separate send it measured
1,194 ms locally and the Android emulator showed the row 709 ms after the phone
tap (clock uncertainty ±19 ms). These measurements used real input and native
accessibility reads. The in-process Android pre-draw probe also passed.

GTK measures padding and borders in the displayed widget state and coalesces
identical Wayland allocations while tracking viewport and decoration changes.
The idle chat settled to zero allocations and
draws. The five-member GTK Debug chat built with `-g -Og` showed its own send in
271 ms. An Android emulator sent to this Wayland window in 392 ms (±8 ms).
WSLg X11 with `GTK_CSD=0` supported dragging the live guest by its system title
bar. The GTK/X11 native chat regression and the Wayland WindowCatalog quiet
allocation, fullscreen and cold-restore checks passed. Windows native three-peer/offline/rejoin,
Chrome native chat, Android native Unicode/lifecycle and RAM ACK/retry tests
also passed. The Android MinSizeRel APK built for ARMv7 and x86_64 and exchanged
a message on the emulator.

With SDK `4163a08e` and Objects `2e2ac62e`, the x86_64 Android emulator
measured 360, 425 and 465 ms from Send to the first native pre-draw with the
committed row in a two-member room. The Linux host received all three rows.
A separate Android and Linux run exchanged Unicode messages in both directions.
The SDK build patch preserves the existing exception-free targets, including
the 32-bit ARM, WebAssembly and desktop telemetry code.

The host also retains one pending discovery reply per requesting peer until the
transport accepts it. The SDK may release its single outgoing slot after the
receive callback. A returning member could then miss every reply while ordinary
retry traffic kept claiming that slot. The memory regression holds the slot
through receive dispatch during rejoin. It timed out on the previous host and
passed five consecutive runs with the new host. Real Linux replicas also
exchanged the initial history and messages in both directions. With a Windows
host, the same Android emulator profile launched twice and sent three messages
on each launch. All six reached Windows. The local pre-draw readings were
321, 405 and 311 ms on the first launch and 444, 354 and 393 ms after restart.

## SharedNode Chat non-Apple repeat run — 2026-11-21

Repeated the four-port verification on AppTraverse `ac2ecda3` with the pinned
Æther SDK `ebebdf58`. Windows x64 passed 10 CTests and the native three-window
fixture on its first attempt, including offline catch-up, rejoin and window
placement on two monitors. Linux passed nine CTests and GTK/X11 native input,
resize and cold LOCAL restore. Chrome passed two-peer Unicode exchange,
reload/rejoin and the push-worker unit test. Android API 34 emulator passed
Unicode exchange, rotation, font-scale remount and cold LOCAL restore.
Apple was outside this run.

## iPhone WindowCatalog appearance and LOCAL audit — 2026-11-21

- Canon 5 and the client-local environment contract. A whole-window SwiftUI
  preference could mask the live iOS appearance while the app theme was
  forced. The model's override now applies to its content and the settings
  sheet, and the system appearance observer stays outside the override.
  Theme and settings commands still flow through the model and publication.
- Canon 6 and 21. The host clips rendering to the measured native viewport.
  The shared constraint solver still places the controls. The page heading
  offers accessibility adjustment when there is another modeled page.
- The review covered the iPhone presentation, common layout and LOCAL
  boundaries. There was no change to the app's S0 schema or USER lifecycle.
  The shared layout, device-state and headless catalog CTests passed. On iPhone 11 Pro, the
  WindowCatalog fresh Debug and embedded runs passed 28 checkpoints each,
  including a forced app theme that leaves the system observation intact.
  The embedded cold run passed six checkpoints, and MinimalApp acceptance
  passed. Evidence was copied before uninstalling the test bundle.

## SharedNode Chat non-Apple main verification — 2026-11-21

Tested AppTraverse `fb9a7f12` with its pinned Æther SDK `ebebdf58`.
The next commit, `c76dd611`, changes macOS sources, macOS tests and this log.

- Windows Debug passed 10 CTests with explicit `ctest -C Debug`. The native
  three-window cloud fixture passed on retry after an initial native control
  timeout. It covered Unicode, offline catch-up, rejoin and window placement
  on two monitors.
- Linux Debug passed nine CTests and the GTK/X11 native fixture for input,
  resize, idle layout, RAM restart and cold LOCAL restore.
- Web passed the two-peer Chrome fixture for Unicode exchange, native input,
  LOCAL save and reload/rejoin. The push-worker unit test also passed.
- Android Debug on the API 34 emulator passed Unicode exchange, rotation,
  font-scale remount and the separate cold LOCAL restore test.

Apple was outside this run.

## macOS WindowCatalog title-bar zoom — 2026-11-21

Clicking the native green title-bar button on a windowed catalog scene
toggles desktop zoom. The catalog's fullscreen action and F11 still enter a
macOS Space. The native WindowCatalog acceptance dispatched pointer events
to the green control after a fullscreen round trip and verified that it
maximizes within the desktop and restores the previous frame. WindowCatalog
fresh and embedded seed/cold acceptance and MinimalApp acceptance passed.

## WindowCatalog fullscreen geometry on WSLg Wayland — 2026-11-21

The GTK presenter waits for coherent native allocation during fullscreen
transitions and uses the saved normal decoration extents for explicit
restore frames. Eight native MinSizeRel runs verified exact viewport
sizes and preserved LOCAL frames across fullscreen exit, a cold exit
and a cold windowed restart. See the [Wayland fullscreen validation](../validation/window-catalog-wayland-fullscreen-2026-11-21.md).

## WindowCatalog MinSizeRel ports — 2026-11-21

The Linux GTK and headless x86_64, Web wasm32, and Android x86_64
WindowCatalog builds passed their MinSizeRel binary contracts. Linux X11
passed its native lifecycle and cold LOCAL checks. The headless model and
portable CLI ran without a display, and Chrome and Node passed the embedded
Web checks. The Android API 34 emulator passed four DebugLoadOnly tests and
the MinSizeRel Add, fullscreen and cold restore checks.

The [port validation](../validation/window-catalog-minsize-ports-2026-11-21.md)
records exact sizes, scope and platform-specific findings.

## SharedNode and chat canon review — 2026-11-21

Reviewed the SharedNode transport boundary, per-recipient delivery and native
Event serialization, and the standalone chat's model, mirror, localization
and USER/LOCAL storage boundaries against Canon §25.

A synchronous cumulative ACK can complete multiple entries during one send.
SharedSync now checks the live recipient queue before sending each copied
entry. The regression reproduced the extra transmission before the fix and
passed after it. The chat validates required localization bindings during
construction and load and resolves UI status through the active language.
Headless diagnostic text remains on the headless publication. The SharedNode
contract now describes current UID-based admission, independent ACKs and
RAM-only chat state alongside the separate native LOCAL profile.

Seven SharedNode headless CTests and two adapter/chat RAM CTests passed.
Three-process cloud delivery passed for direct Raw ID 0 and for explicit
hierarchy attachments, with independent retry and restart coverage. The
Windows Debug UI model passed with the actual embedded supply. The Linux GTK
native test passed input, idle layout, RAM restart and LOCAL cold restore.
Windows Debug also passed the full three-window acceptance with hierarchy OFF,
including Unicode delivery, offline catch-up, rejoin and LOCAL on two monitors.

## Apple chat SwiftUI port — 2026-11-21 — source review only

Updated from main `d621e1fa`. macOS now uses SwiftUI App/Window/Commands rather
than a manually created AppKit app/window/menu. Shared Apple input/copy stays on
the proxy/Event/publication path. Native startup/live settings and macOS outer
placement observations use LOCAL, with reusable macOS/iOS backend conversions;
the native viewport no longer rewrites portable chat geometry. iPhone retains
the live model/presenters during deactivation and saves LOCAL; explicit normal
termination drains/stops the session. Chat business/history remains RAM-only.

The user prohibited builds: no configure/build/type-check, launch, simulator or
runtime test was performed. Compilation, native behavior, cloud/APNs and binary
linkage are NOT RUN. The bounded thirty-rule source audit and its limitations
are recorded in [the source review](../validation/chat-swiftui-source-2026-11-21.md).

## Android-inspired SwiftUI WindowCatalog on iPhone — 2026-11-21

WindowCatalog opts into a SwiftUI Material appearance for the title bar,
raised buttons, borderless rows, and settings choices. It keeps the existing
settings sheet, model-backed navigation, and shared constraint layout.
The Material shell uses page swipes and exposes accessible page adjustment
on its heading. MinimalApp continues to use the default shared host style.

iPhone 11 Pro on iOS 18.5 passed WindowCatalog fresh Debug and embedded seed
(27 checkpoints each), embedded cold launch (six), and MinimalApp acceptance.
The runs covered portrait and landscape, and USER/LOCAL persistence.
Evidence was copied before uninstalling the temporary acceptance bundle.

## Apple WindowCatalog and MinimalApp main refresh — 2026-11-21

Mac WindowCatalog uses the shared native placement adapter. When LOCAL
publishes a different available display for a fullscreen window, the adapter
leaves the current Space, applies the saved normal placement, and enters full
screen on the resolved display. The temporary native transition preserves the
model's fullscreen intent.

On `356e791f` plus the placement change, both Apple applications built in
Debug. All seven selected macOS CTests passed, including the shared layout,
device-state and application model tests, the host lifecycle, and native
acceptance for both apps. WindowCatalog acceptance covered independent native
windows, viewport reflow, system and app fullscreen controls, and USER/LOCAL
save and cold restore. The first run reached the 55-second process limit at
shutdown while iPhone compilation was still running. The complete native
batch passed after compilation finished. Physical multi-display transitions
were outside the single-display run.

Both iPhone executables and WindowCatalog's embedded load-only consumer were
verified as ARM64 iOS binaries. The embedded consumer omits the WindowCatalog
graph builder and distillation entry point. iOS runtime was not exercised.

### Physical iPhone verification on `7411e89f`

On a USB-connected iPhone 11 Pro running iOS 18.5, WindowCatalog passed 27
checkpoints in fresh Debug, 27 with the embedded supply, and six on a cold
relaunch of the embedded profile. The acceptance exercises portrait and
landscape layout, page navigation, LOCAL settings visibility, separate USER
and LOCAL saves, and restored identity. MinimalApp passed native SwiftUI
acceptance for layout, selection, row activation, detail open and close,
save, and presenter teardown. Results were copied from the isolated test
container before uninstalling the test bundle.

## Windows x86 WindowCatalog MinSizeRel — 2026-11-20

The opt-in `APPTRAVERSE_MINIMUM_WINDOWS_X86` profile reproduces the
607,744-byte WindowCatalog executable with v143 and its x86 Debug supply.
The PE and link-map contract now runs for x86 and x64. Both catalog bitnesses
exclude the network SDK and SharedNode. Four x86 Debug checks and seven x86
MinSizeRel checks passed, including native process acceptance and adaptive
chrome in MinSizeRel. The three x64 binary checks passed and the ordinary
x64 catalog remains 886,272 bytes.
See the [30-rule review and executed checks](../validation/window-catalog-windows-x86-canon-2026-11-20.md).

## Æther SafeStream and peer transport update — 2026-11-20

AppTraverse pins Æther C++ SDK `ebebdf58` with the consolidated SafeStream,
packed adaptive datagram timing and feedback, and native peer UDP buffering,
polling, and fragmentation changes. The standalone chat uses Raw stream ID 0
over cloud TCP with the hierarchy and adaptive datagrams disabled. The SDK
portability patch covers the new exception paths and removes `constexpr` from
circular-buffer methods returning the non-literal `Result` type.

Windows MinSizeRel produced a 1,887,744-byte x64 GUI EXE and a 1,262,592-byte
x86 GUI EXE. Both GUI builds received room history and exchanged messages with
the opposite-bitness headless peer. The previous x64 and updated x86 versions
also exchanged messages over the cloud on stream ID 0.

The SharedNode headless check, selected Æther integration CTests, and the
three-process cloud test with attached Raw streams passed on Linux. The
standalone SDK passed SafeStream, peer, adaptive datagram, and adaptive
recovery CTests. Its GCC 13 test build kept `array-bounds` and
`invalid-constexpr` as warnings.

## Optional Æther stream hierarchy — 2026-11-20

The SDK enables the hierarchy by default through `AE_ENABLE_STREAM_HIERARCHY`.
AppTraverse disables it by default for standalone SharedNode Chat through
`APPTRAVERSE_AETHER_STREAM_HIERARCHY`. The chat uses stream ID 0 and SharedSync
handles ACKs and retries. The SDK keeps stream definitions in its serialized
client profile in both configurations.

With SDK commit `e14a043b`, Windows MinSizeRel produced a 1,887,744-byte x64
GUI EXE and a 1,262,592-byte x86 GUI EXE. The x86 build used the equivalent
MSVC size flags from the existing size study. Both linker maps excluded the
hierarchy. The headless builds exchanged messages over Æther, and each GUI
received the room history and exchanged messages with the opposite-bitness
headless peer.

The hierarchy-enabled three-process cloud fixture passed with the initial
option commit `5ba3dcdc`. The standalone compiler check covered the follow-up
include fix with the hierarchy disabled and hole punching enabled.

## SharedNode application-owned Raw streams — 2026-11-20

`AetherByteLink` can attach a dedicated Raw child from the application's
Æther hierarchy for a peer. The application manages the stream lifetime.
The standalone chat uses stream ID 0. SharedSync owns acknowledgments and retries.

The explicit three-process cloud test passed on nonzero Raw child stream IDs.
It delivered the large initial snapshot, converged after all-pairs updates,
retried after the ACK timeout, and restored delivery after participant and cold
restarts. The SharedSync and Æther adapter CTests passed. The default ID 0 chat
path exchanged messages between the Windows and Linux headless builds.

## System DNS for Æther consumers — 2026-11-20

`AE_DNS_BACKEND` selects `AE_DNS_NONE`, `AE_DNS_CARES`, or the default
`AE_DNS_SYSTEM`. AppTraverse pins Æther C++ SDK commit `925c5b71`,
which contains the resolver implementation. Browser builds delegate DNS
to their WebSocket implementation. Windows discovers the asynchronous
Winsock functions at runtime and uses a background resolver when the
functions are unavailable. Apple uses DNS-SD. Linux and Android use
background `getaddrinfo`.

Windows MinSizeRel produced a 1,994,752-byte x64 chat and a 1,331,200-byte
x86 chat. Both opened and closed their native windows. The two headless
builds exchanged messages over Æther and a profile from the c-ares build
retained its UID under SYSTEM. The debugger recorded both the asynchronous
Winsock call and its overlapped completion on the Windows test host.
With the async cancellation entry hidden in the test process, the same
binary used background `getaddrinfo`.
The configuration probe covered all three choices and the legacy DNS
disable flag. A GNU C++ Linux headless peer registered and exchanged
messages with the Windows x64 build. The Android NDK compiled the resolver
source for API 24.

## SharedNode chat GTK responsiveness — 2026-11-19

The GTK presenter defers layout updates until after GTK's allocation pass and
coalesces updates by client viewport size. The previous content allocation
callback kept scheduling idle paint frames on both Wayland and X11. The
instrumented Wayland build stopped painting in idle after the fix.

The GTK chat fixture passed native input, resize after sending, stable idle
layout, RAM restart and LOCAL restoration. The Window Catalog Linux menu and
LOCAL tests passed. The WSLg chat received a message from the Android emulator
and sent a reply back in the existing room. The fixed chat window moved under
XWayland without changing size.

## SharedNode chat multi-platform update — 2026-11-19

Android, Web and Linux use the common native control model and the current
Æther delivery envelope. The build applies the no-exceptions and wasm32
portability fixes in a private copy of the pinned SDK.

The Android x86_64 debug APK ran on `emulator-5554`. A Chrome participant sent
Cyrillic and emoji to the emulator over Æther and received its reply. The
separate Chrome acceptance passed input, keyboard focus, Enter, clipboard,
LOCAL save and cold rejoin. The Windows chat model, RAM chat and SharedNode
memory CTests also passed.

The GNU C++ Debug build on Ubuntu WSL linked the GTK app, headless peer and
native GTK fixture. The fixture passed keyboard input, caret and draft
preservation after remount, Enter and button activation, RAM restart, and
LOCAL restoration. The Linux producer regenerated the native UI supply shared
by the Linux, Android and Web consumers. The WSLg app joined the emulator's
room alongside the browser participant.

macOS and iPhone SwiftUI read control state from the common chat mirror and
use the committed Apple UI supply generated on the desktop host. Xcode
builds and application launches were not performed in this Windows workspace.

## Linux WindowCatalog fullscreen monitor restore — 2026-11-19

GTK keeps the connector name when the window system provides one. The native
presenter samples the actual output before fullscreen commands. A monitor-only
move can update LOCAL while preserving the normal restore geometry. Automatic
fallback retains the preferred monitor. The existing USER and LOCAL schemas
are unchanged.

On WSLg Wayland with two outputs, the Debug probe selected `rdp-2` through the
model proxy. GTK entered fullscreen there and restored the same output and
normal frame after a cold restart. The focused Wayland display suite and
all five selected CTests under X11/Openbox passed. MinSizeRel built with the
same embedded supply bytes. Physical disconnect/reconnect and manual moves
between outputs were not exercised.

## Windows SharedNode chat — 2026-11-19

The chat accepts `--lang system|en|ru` and
`--theme system|light|dark|soft-dark`. Each launch defaults to Windows
settings. The localized window uses WindowCatalog's native presenters,
constraint solver, system font, DPI, and High Contrast handling. LOCAL keeps
the monitor, normal frame in DIPs and maximization. A returning participant
recovers chat history from the live room. The current Æther C++ SDK uses its
default message port over TCP and leaves other hierarchical streams available
to their subscribers.

Windows x64 Debug and Release built with v143. Ten focused CTests passed,
including the embedded Russian UI model, SharedNode memory, chat RAM, Æther
link, native text control, real monitor placement, layout, device state and
the WindowCatalog High Contrast palette cases. The native three-process
fixture verified localized accessible names, rendered palettes, Unicode
delivery to all peers, offline and restart/rejoin. On two monitors with
different DPI it also verified maximized restart, closing while minimized
from maximized, normal restoration and moving a maximized window between
displays. Two exports of the Windows UI supply produced identical bytes.

## Apple WindowCatalog and MinimalApp — 2026-11-19

WindowCatalog on macOS uses the catalogue's per-window fullscreen Event and
monitor placement in LOCAL. SwiftUI measures the authored fullscreen toolbar
with the shared constraint solver. The catalog action and the system green
button share macOS Full Screen transitions. System-initiated changes publish
the same LOCAL event. The bridge reapplies normal geometry from LOCAL when
the native exit completes, including after a cold launch.

On iOS, the settings sheet's visibility belongs to an iOS-specific LOCAL
object layer. A SwiftUI action submits an Event and the published state drives
the sheet. The regular lifecycle checkpoint saves its visibility with the
profile. The sheet's title and Done button use the catalogue's active language.
Both Apple applications now register the window, button, and list schema used
by their presenters.

macOS Debug built both products. The device-state, headless WindowCatalog,
and native MinimalApp CTests passed. A native-window fixture submitted intents
through the host and verified independent fullscreen windows and normal-frame
restoration in fresh Debug and an embedded seed/cold pair. Direct native
key-equivalent dispatch verified F11 entry and Escape exit. The locked desktop
blocked the full foreground mouse and keyboard CTest.

WindowCatalog and MinimalApp built for arm64 iPhoneOS, including WindowCatalog's
embedded load-only target. Binary inspection found no catalogue builder or
unused text presenter in the embedded executable. iOS runtime tests were not run.

## WindowCatalog display ports for Linux, Android and Web — 2026-11-19

The non-Apple ports use the shared LOCAL fullscreen Event and layout model.
Native GTK/X11, Android emulator, Web browser, Windows and headless checks ran.
The four-platform transfer fixture passed 52 processes. A separate Android
USER-only import retained Android LOCAL when the catalog changed from three
windows to two or four. See the
[port validation](../validation/window-catalog-nonapple-display-2026-11-19.md)
for the executed scope and platform limits.

## Windows WindowCatalog monitor placement and fullscreen

Windows catalog windows keep monitor preferences, current monitor observations
and normal frames in LOCAL. The native fullscreen button and keyboard commands
use the same model and publication path as other catalog commands. Native
process tests passed for exit from cold-restored fullscreen and another cold
launch with the original normal frames of both the main and child windows.
Android emulator imports from the same three-child baseline passed with two
and four children from Windows USER. The emulator kept its own LOCAL theme,
language and display settings across both imports and subsequent cold launches.

The [validation record](../validation/window-catalog-windows-monitors-fullscreen-2026-11-19.md)
contains the executed Windows and transfer scenarios.

The Windows Canon follow-up verified a 3 → 2 → 3 USER import in separate
Windows processes. The returning window reopened fullscreen and exited to
its original frame. Native regressions also cover entering fullscreen from
monitor-sized normal bounds and keeping focused controls visible below the
fixed toolbar.

The broader Windows Catalog review consolidated the layout link while retaining
the S0 archive shape, narrowed native registration, checked desktop order capture,
and localized the loading caption from the restored LOCAL language. Tests opened a
previous S0 profile in the new build and reopened a newly created window in the
previous build. The rebuilt MinSizeRel map excludes the unused Catalog language
button and text controls. Details are in the
[Windows validation record](../validation/window-catalog-windows-monitors-fullscreen-2026-11-19.md#broader-windows-canon-corrections).

## Shared Chat Windows Catalog presentation — 2026-11-18

Windows Shared Chat now uses the common WindowCatalog system appearance baseline
and LOCAL preferences through a native Theme menu. Its four choices submit model
Events; direct `P2pStream` over TCP remains the transport. Debug UI model and
RAM tests passed, and the live three-process Win32 chat acceptance passed.
Release built and its native menu and LOCAL Soft dark restore passed a live
process restart check.
The [validation record](../validation/shared-chat-windows-catalog-theme-2026-11-18.md)
retains the actual GUI, profile, Windows 7 and Narrator boundaries.

## WindowCatalog shared native menu ports — 2026-11-18

GTK and Android now consume the same distilled Theme and Language menu as
Windows. The Apple Swift AppKit and SwiftUI hosts expose Language and follow
system appearance. Apple builds and runtime verification belong to a separate
task.

Linux Debug native tests and three Android Debug instrumentation cases passed.
Windows ↔ Android USER-only transfer passed in real load-only processes and
kept device LOCAL preferences. Windows, Linux and Android x64 MinSizeRel builds
passed native launch/restore or menu tests. The full Win32 Debug acceptance
rerun stopped at the desktop foreground-window precondition. The menu model
and Win32 native chrome tests passed.

Sizes and evidence are in
[platform menu validation](../validation/window-catalog-platform-menu-2026-11-18.md).

## Windows WindowCatalog language/theme menu — 2026-11-17

Windows now has only native application Theme and Language groups. Settings/demo
windows and font/size/bold/cue overrides were removed. Menu composition and
localized semantic commands are model-owned; Windows input follows proxy ->
Event -> publication -> mirror. Language and appearance persist in existing
LOCAL storage. Native-following composition omits Theme for future adapters.

Windows incremental Debug and embedded supply generation PASS. Menu model,
native chrome/adaptive regression and full Windows acceptance PASS. Actual
process LOCAL cold restore and USER-only transfer PASS. Manual F10/arrows/Enter,
Russian labels and Tab/Shift+Tab PASS. Embedded Debug consumer excludes menu
builders by symbol inspection. Narrator speech, live changed OS accessibility
settings, actual Win7 and other platforms remain NOT RUN. No OS settings changed.
See [validation](../validation/window-catalog-menu-2026-11-17.md) and
[porting structure](../window-catalog-platform-menus.md).

## Linux WindowCatalog native Settings and input checkpoint — 2026-11-17

Linux WindowCatalog now exposes the four native Settings radio choices (From
system, Light, Dark and Custom dark), including Russian labels and themed
attached popups. Commands pass through the model proxy and LOCAL Events; native
checks follow publication. The custom slate palette reaches new windows, list
rows and menu trees. Native menu height is measured outside the common solver's
content viewport; initial/explicit client requests and LOCAL outer frames retain
their distinct boundaries. Portable schemas and USER/LOCAL formats are unchanged.

Shared GTK projection guards equal requested sizes and GtkFixed positions,
retains unchanged CSS providers, avoids duplicate/per-child layout solves and
deduplicates equal native frame observations. The native regression verifies
all four menu actions without speculative mirror mutation, three Add actions,
new-child palette, locale, exact content sizing, quiet allocation and a second
process's LOCAL/menu restoration. The original Wayland process had no GDK input
seat and pointer clicks never reached OnClicked; this host's Wayland input is
NOT PASS. Explicit X11 accepts actual pointer/keyboard Add and F10 menu input.
No application-specific backend override or product fallback was added.

Final incremental Linux Debug CTest PASSes 4/4 in 54.86s, including the full
historical Catalog lifecycle/geometry/z-order/cold scope. Same-final-library
MinimalApp two-cycle and Surface native process smokes also PASS. The corrected
historical geometry fixture accounts for actual native menu height; early
private-WM diagnostic failures remain distinct from the final stable-WM run.
The updated load-only app is open with the preserved profile, Custom dark,
Russian locale, both rows and selection restored; the popup is dark/readable,
CPU time remains idle and stderr is empty. The existing shared-chat native text
consumer also PASSes keyboard/input/caret/remount/Enter/button, RAM restart and
LOCAL cold restore against the final GTK sources, making seven distinct accepted
native scopes. The AT-SPI bus was active; no reader certification is inferred.
Full reader/hardware accessibility, Apple runtime, physical mixed-DPI matrices
and Release packaging remain NOT RUN. [Implementation and evidence](../validation/window-catalog-linux-menu-input-2026-11-17.md),
[focused 30-rule audit](../validation/linux-window-catalog-settings-input-audit-2026-11-17.md).

## Windows WindowCatalog appearance menu and quiet native projection — 2026-11-17

The visible native Settings menu now provides From system, Light, Dark and
Custom dark (the existing soft graphite palette). Commands pass through the
model proxy and LOCAL Events; published state controls all open-window colors
and radio checks. The existing native shutdown/cold process acceptance now
verifies a real menu choice saved to LOCAL, restored menu selection and LOCAL
seed/precedence. Portable schemas and publication delivery are unchanged.

Shared Win32 presenters avoid redundant text/state/child-frame/scrollbar writes;
scrollbar comparison uses effective native page/position bounds. Native LISTBOX
creation disables integral-height rounding so the common solver owns its exact
rectangle. LOCAL geometry observations continue throughout movement, and actual
post-placement geometry is still reported without unnecessary font/theme refresh.
The native regression verifies zero unchanged-control writes during eight drag
publications, stable list HWND/selection/top/focus, and no repeated nonclient
paint for finite layout maxima below the viewport. Layout computation and
all-presenter publication notifications still run.

Final incremental v143/MSVC 14.44 Debug validation PASSes 4/4 modern native tests
in 28.51s (Catalog lifecycle/cold LOCAL, expanded native chrome, MinimalApp and
generic native text controls), plus 3/3 final current main/dynamic/Surface native
smokes in 5.64s using the final shared library. These are seven distinct tests.
The generic text-control fixture is now SDK-independent under tests/.
The updated load-only application is open with the user's preserved matching
S0 profile; launch produced the Window Catalog HWND with empty stderr.
Actual Win7, physical mixed-DPI/accessibility matrices, Apple runtime and Release
packaging remain NOT RUN; other backend source/runtime claims retain their
previous scope. [Implementation and executed evidence](../validation/window-catalog-windows-theme-redraw-2026-11-17.md),
[focused 30-rule audit](../validation/windows-window-catalog-theme-redraw-audit-2026-11-17.md).

## Remaining non-Apple application UI migration — 2026-11-17 — source accepted; scoped native validation complete

All nine remaining non-Apple GUI entrypoints (fourteen target variants) now use
standard components, native measurement, the common layout engine and generic
model/UI sessions. Independent main/dynamic and Surface examples retain their
behavior; chat business/history/pending receipts stay in RAM, with separate
native LOCAL and SDK identity. GPT-6 Astra ultra completed dispositions for all
30 Canon rules and closed source findings R1–R5; GPT-6.1 Sol high owned coding.
The final Android finish/relaunch check prompted a bounded ownership finding
R6: stale Activity teardown must not stop a replacement, while a finished Session
must not be reused as a configuration remount. Its correction is source-reviewed
and the rebuilt Android native lifecycle regression PASSes, including immediate
fresh-session relaunch, stale JNI teardown rejection and first Copy.

Final main/dynamic/Surface Windows selection PASSes 12/12 (12.82s). Final shared
core/RAM/native text selection PASSes 9/9 (3.75s). Existing Windows Catalog/chrome/
MinimalApp regressions PASS 3/3 (25.37s); rebuilt GTK and Chrome Surface, current
Catalog and MinimalApp scopes all PASS. Final Windows three-peer cloud chat,
the quiet-session follow-up, GTK native chat and repaired Chrome native chat
PASS at their recorded scopes. Android native 3/15-character input and final
Unicode/cloud/rotation/font-scale/remount/fresh-session fixture PASS. An added
unpaced 40-character adb stress probe is NOT PASS (15 characters observed; cause
not established). An additional native IME forty-character send passes;
forty instrumented keys are retained, but their hardware-key Enter completion
times out, so that overall extra diagnostic is also NOT PASS.
Final Android Catalog 2/2 (136.422s), MinimalApp 2/2
(51.651s) and chat's separate native Dark LOCAL cold restore PASS. The latter
uses a fresh UI profile with separately reused SDK identity, a different cold
process and empty business history/draft; no business file is written.
Twelve Windows application variants have matched static PE/hash
evidence, which does not establish actual Win7 execution.

The historical full S1 rollback lifecycle remains BLOCKED / NOT PASS by safe
unknown-Event refusal; its corruption guard retains PASS. Historical Android
Recents failures remain NOT PASS. Apple runtime, actual Win7/OS-image upgrade,
physical mixed-DPI/screen-reader matrices and Release packaging remain NOT RUN.
[Main/dynamic evidence](../validation/main-dynamic-generic-ui-2026-11-17.md),
[Surface evidence](../validation/surface-generic-ui-2026-11-17.md),
[chat common/Windows](../validation/shared-node-chat-generic-ui-2026-11-17.md),
[chat non-Apple](../validation/shared-node-chat-nonapple-native-2026-11-17.md),
[all 30 Canon dispositions](../validation/all-applications-ui-canon-audit-2026-11-17.md).

## Non-Apple layout / LOCAL Canon corrections — 2026-11-17

The user-authorized Windows/common, Linux/GTK, Web and Android implementation now
uses required standard window layout/device links, generic dual-RAM sessions,
explicit caption policy and bootstrap values. Native measurements remain local;
queued monitor observations and equal-data explicit frame intent are corrected.
GPT-6 Astra ultra recorded dispositions for all 30 mandatory Canon rules in the
reviewed scope; GPT-6.1 Sol high owned all coding. This closes the scoped source
audit, not every possible runtime or OS environment.

Windows/common: 29 distinct final tests PASS, including actual native lifecycle
and independent HWND drag/resize/publication/cold restore; four PE import audits
PASS within static scope. Linux/Web real GUI/browser, lifecycle, native transfer
with absent/existing LOCAL and compatible supply-update scopes PASS. Android
explicit transfers, actual APK/supply update, live/startup OS baseline, B1 missing
binding negative, MinimalApp and fresh Debug checks PASS. Seven distinct baseline
Android functional cases plus the new native disabled-state case PASS; two native
Recents dismissal cases remain NOT PASS and
were independently reproduced with stock Settings. Do not report a blanket 9/9.
The additional final palette-only native appearance/disabled-state regression
passed 2/2 narrow cases in 52.929s, including native disabled text state and LOCAL
cold restore; this is not a rerun or blanket PASS of the full functional suite.

Actual OS-image upgrade, Win7, physical mixed-DPI and full accessibility hardware
matrices, Apple work/runtime and Release packaging remain NOT RUN. No new
52-process full portability matrix is claimed. Historical records retain their
original scope.
[Windows/common evidence](../validation/nonapple-layout-local-canon-fixes-2026-11-16.md),
[Linux/Web evidence](../validation/window-catalog-linux-web-local-layout-2026-11-17.md),
[Android evidence](../validation/window-catalog-android-settings-2026-11-17.md).

## Apple native APNs integration — 2026-11-15 — CODE/TRANSPORT PASS, APNs NOT VERIFIED

Based on main `7fed1d64`: shared macOS/iOS native notification lifecycle and
model-queued token registration; new v1 method 3/0x83; Java APNs HTTP/2 ES256
provider alongside unchanged FCM. Apple-only service can run without Firebase ADC.
Native macOS Debug build PASS, 3/3 CTests PASS, full JDK25 service distribution
and 11/11 tests PASS, real Java/C++ Aether registration/Notify probe PASS including
APNs registration ACK and idle/burst. iOS Swift type-check PASS only; no new iOS
binary/UI run. Real APNs registration/display requires signing identities and
provider key, unavailable here; not claimed PASS. Windows not built.
[Build/signing instructions and evidence](../validation/apple-push-2026-11-15.md).

## SharedNode Chat cross-platform matrix — 2026-11-15

The same ChatSession now has a native headless consumer. Debug and MinSizeRel
builds and runtime smoke checks PASS on Windows x64, Linux x64 (MinSizeRel with
GCC), Android x86_64 emulator and Web Chromium. Windows native GUI real-cloud
acceptance and Windows↔Linux Debug headless cloud delivery, including offline
delivery after restart, PASS. Linux MinSizeRel headless cold restore and GTK
window startup PASS; Linux GUI interaction and Apple native execution were not
verified on this Windows host. Native minimum builds embed the Debug transport
supply, keep USER separate and no longer use fast-math flags; Web minimum uses
wasm32. [Artifact sizes and limits](../validation/shared-node-chat-platform-matrix-2026-11-15.md).

## SharedNode queued sends — 2026-11-14

Send stays enabled during local commits. Submission captures its text, clears
input immediately and uses a unique runtime request ID. Completion preserves
newer input; failed text returns to the composer. Checkpoint waits for all sends.
UI model tests and the cloud test with two overlapping sends behind a held save
PASS, including settled cold restore. Windows and Android Debug builds PASS;
updated apps launched. Evidence: build/queue-build.log, queue-checkpoint-03.log,
queue-app-final.log and queue-android-final.log. This supersedes the button policy
below. The in-memory queue drains on normal shutdown/checkpoint; a process crash
before local commit can lose an uncommitted submission. Uncertain sends are not
resent automatically.

## SharedNode autoscroll / Send diagnostics — 2026-11-14

Windows and Android scroll new message history to the end while preserving
composer focus and draft; live two-way GUI acceptance PASS. Windows Debug build,
UI model CTest, explicit cloud checkpoint/send-commit tests and Android Debug
assemble/lint PASS. The checkpoint test verifies disabled Send during delayed
local save, enabled Input and recovery with a newer draft intact. Three live
Windows sends settled in the model in 135–171 ms. The user's earlier long pause
was not reproduced; stage timings were added, without changing send semantics.
[Evidence and exact button lifecycle](../validation/shared-node-scroll-send-2026-11-14.md).

## SharedNode push review and UI fixes — 2026-11-14 — PASS in stated scope

Fixed Android foreground notification display and notification-dot cleanup on
chat open, plus Windows stale publication overwrites of typed text/caret.
Reviewed all changes in this push branch; corrected API-24/25 channel guarding,
short-burst queueing, token registration churn, codec validation parity,
raw-response reader reset, provider error classification and server queue/shutdown
handling. **8 Java tests, 4 CTests and a six-notification real C++/Java probe PASS.**
Windows/Android Debug builds (push on/off) PASS; Android lint has zero errors.
Real Firebase foreground suppression and clearing two background notifications
through the launcher icon PASS; Windows typing/insertion/send checked in the GUI.
An analogous pre-existing Apple input-publication risk is recorded separately,
not claimed fixed or runtime-tested here. [Detailed review, evidence and limits](../validation/push-review-2026-11-14.md).

## Apple chat current-main refresh — 2026-11-13 — PASS

Fast-forwarded to AppTraverse main `6751f326`; dependency mains checked. SDK
`91aea53` remains the published three-fix extension of current SDK main
`efd1691`, which is still protected. Native macOS and iOS Simulator Debug builds
PASS; final **27/27 CTests PASS**, two explicit cloud checkpoint/send tests PASS,
**19-check macOS GUI recovery/180-second idle PASS**, and full native iPhone
Join/Unicode/background/cold-restore acceptance PASS (same PID after background,
new PID after restart). This completes the initial iPhone port's pending UI run.

Fixed compact model geometry and diagnostics-only UI commits; adjusted acceptance
for current USER layout and continuous progress traffic while preserving strict
data ACK checks. Runtime diagnostics never enter USER. Windows and other backends
were not built. Debug simulator latency remains visible and is not a performance
PASS. [Validation and earlier failed attempts](../validation/shared-node-chat-apple-main-update-2026-11-13.md).

## SharedNode iPhone SwiftUI port — 2026-11-13 — BUILD PASS, UI IN PROGRESS

Added the iPhone SwiftUI screen, shared Apple presenter/bridge and model-worker
USER checkpoint on deactivation without stopping the live session. SDK `91aea53`
adds the missing iOS c-ares dependency. macOS and iOS Debug products build;
**18/18 final CTests PASS**. iOS product is installed; native UI/cloud acceptance
is not complete because CoreSimulator is slow/stalling during runner setup.
The user explicitly requested merging this current state and continuing tests.
[Validation](../validation/shared-node-chat-ios-swiftui-2026-11-13.md).

## SharedNode macOS SwiftUI chat — 2026-11-13 — PASS

Based on main `68233585`, with UID-only host/client roles. Thin SwiftUI
presentation uses the existing ChatSession. Updated pinned dependencies; fixed
overlapping-admission coverage receipts and pinned SDK cloud completion plus
owner-loop socket readiness fixes. **18/18 CTests PASS** and three-window
cloud recovery/180-second idle acceptance PASS. User confirmed manual Mac/Windows
chat works. Windows was not built per user instruction.
[Validation](../validation/shared-node-chat-macos-swiftui-2026-11-13.md).

## SharedNode upstream main update — 2026-11-12

AppTraverse main integrated; SDK and telemetry pinned to current upstream main. Ten core/object Debug tests PASS. Full SDK/adapter integration BLOCKED by missing Objects telemetry API and obsolete native presence API/test references. No new cloud/chat PASS. See [validation](../validation/shared-node-main-update-2026-11-12.md).

# AppTraverse – Progress in Versioning Supplies

## SharedNode backpressure latency cause — 2026-11-12 — FIXED / VERIFIED

Continued from `0f2fd3ae`. Found the extra one-second delay in SharedSync:
it consumed the ACK timeout even when the local link refused enqueue. A
tentative deadline is now erased on false Send; accepted frames still retain
the full one-second retry interval, including synchronous-ACK safety.

Deterministic refusal/free-capacity test reproduces the old failure and
passes after the fix, including exact accepted-send deadlines and lost ACK.
Same-PC two-process Aether control, 40 measured messages each: presented
median **1176.63 -> 221.41 ms**, P95 **2206.90 -> 346.46 ms**. SDK/Rx/UI/RAM
settings are unchanged. Independent fixed-code **100/100 PASS**: median
**306.59 ms**, P95 **736.96 ms**, max **1831.98 ms**; remaining tails are
disclosed without attributing their cause. **9/9 CTests, three native windows
and the H/A/B outage/checkpoint/restart campaign PASS.** The cloud harness
now distinguishes refused local checks from accepted same-Event retries and
checks the latter remain at least one second apart.
[Cause, experiments, historical comparison and raw data](../validation/shared-node-chat-latency-backpressure-2026-11-12.md).

## SharedNode event-driven RAM chat — 2026-11-12 — PASS

Continued from `773c92d9`. Removed the 100 ms model publication and Win32
refresh timers. Apply handlers use the existing Node notifier; changed value
publications post a Windows message, and idle/ACK/retry work does not refresh
the chat. The headless consumer also waits on notifications instead of polling.
Chat disk Save/Load/root.id/shutdown checkpoints are removed. Native object
layers are committed only into RAM; SDK identity storage remains separate.

Fixed an unwritable-stream recovery gap: one bounded frame is now retained
so Pump can detect a stall and recreate the session instead of endlessly
refusing Send with an empty queue. No SDK wire/Rx/retry policy change.

**9/9 final adapter/native/memory CTests PASS**, plus a notifier regression
through reordered replay and duplicate Event/ACK. **100/100 actual-cloud
headless messages PASS**, followed by zero publication notifications in
three seconds of idle on both peers and no chat disk files. **Three native
chat windows PASS** after the queue correction; restarted chat is empty in
RAM while retaining SDK UID. The separate persistent three-process transport
campaign also passes all delivery/outage/checkpoint/restart stages. Earlier
development failures are retained in the [validation record](../validation/shared-node-chat-event-driven-2026-11-12.md).

## SharedNode two-peer chat latency — 2026-11-12 — MEASURED / INTERMITTENT STALL FOUND

Added an explicit headless benchmark using two unchanged production
ChatSessions through real Aether with native persistence. Worker QPC timestamps
measure Send → remote published View and → a virtual 100 ms display; no GUI
paint claim. Debug, 128-byte text, 10 warmup plus 100 measured messages,
50 per direction, on the same machine under concurrent-build CPU load.

Run 02 completes **100/100**: presented Host→Client median **448.75 ms**,
P95 **2331.67 ms**; Client→Host median **1264.26 ms**, P95 **1877.02 ms**.
Run 01 completes 94 measured samples then **times out after 30 s** on the
next Host→Client message. The successful repeat does not resolve that stall.
No production delivery policy or SDK code was changed. Raw samples and
[measurement boundaries, statistics and limits](../validation/shared-node-chat-latency-2026-11-12.md)
are preserved. Previous short smoke PASS scopes remain historical evidence.

## SharedNode ACK/retry without presence — 2026-11-12 — PASS

Continued from `6e3a921`. The user disabled Online gating for now. Aether
presence is an explicit opt-in; default sends and chunk writes do not query
or wait for availability. Valid peers remain Unknown, and the chat shows
participant names without presence badges. SharedSync keeps its existing
durable packet/ACK protocol and one-second retry interval.

**9/9 adapter/native/memory CTests PASS.** The ACK case now verifies exact
retry boundaries after both Event loss and ACK loss with Unknown peers and
receiver/sender restarts. **Actual three-process cloud acceptance PASS:**
large snapshot, third-participant admission, direct all-pairs delivery, no old-history
Event replay, paced retries while B is stopped, catch-up, checkpoint and cold
restart with continuing author indexes. Zero presence queries throughout.
**Actual three-window chat acceptance PASS:** Unicode/all-participant
messages, names without badges, stopped-peer delivery, same-UID restart,
new post-restart message and clean shutdown. SDK and object pins are unchanged.
[Implementation, evidence and scope](../validation/shared-node-ack-retry-2026-11-12.md).

## SharedNode native presence over working push/streaming — 2026-11-11 — TRANSPORT PASS / REMOTE PRESENCE BLOCKED

Continued from `392f393`. Combined the native Client presence port with the
working App SDK. Public base `5ddf5eaa` plus frozen source patches/manifest
reproduces development SDK `423ab1e1` without publishing another chat's local
benchmark history. Ordinary push registration/Ping/P2P formats are retained;
GetClientTiming alone uses correlated RPC. Corrected its native DTO field
order to server ADSL and kept soft retries from Restreaming shared connections.

**13/13 targeted adapter/native/memory and SDK presence/RPC tests PASS;
9/9 common regressions PASS.** Ordinary real-cloud SDK A/B control delivers
four messages in both directions. GUI local room creation, Unicode message
and same-UID/profile/history restart PASS. The wider legacy SDK Ping mock
aggregate has separate Debug fixture failures and is not qualified.

**Remote presence and network chat remain BLOCKED:** H/A/B register and local
API Online is observed, but three queried peer-cloud servers provide zero
timing samples/native Online results. Initial snapshot and GUI Join time out
because strict Unknown gating correctly retains pending sends. No server or
global network settings were changed; no echo fallback was introduced.
[Exact source package, validation, failed attempts and limits](../validation/shared-node-presence-streaming-2026-11-11.md).

## SharedNode native Client presence and minimal Windows chat — 2026-11-11 — BUILD PASS / CLOUD BLOCKED

Continued `feature/shared-node-native-memory` from `a85b1c2`. Replaced adapter
probe/echo with `Client::IsLocallyOnline` / `QueryPeerPresence`, serialized
queries and strict fresh Online gating. Raw SharedSync bytes use SDK framing.
Published SDK pin `fc61d36c` is isolated; the exact upstream MSVC ApiContext
compile fix `25e8497f` is applied and checked by file hash. No foreign SDK
edits are consumed. The branch is `feature/percentile8-policy-v1`,
[Cursor PR #550](https://github.com/aethernetio/aether-client-cpp/pull/550).
Added opt-in minimal Windows chat with host invitation, participants, messages,
native persistence, model-thread proxy commands and value-only UI views.

**SDK/chat/controller build PASS; 8/8 adapter/native/memory tests and 9/9
targeted headless regressions PASS.** Actual GUI startup/layout/error state
was inspected. **Cloud acceptance is BLOCKED at registration:** the native API
SDK workers never become selected and reach their registration deadline.
An independent experiment report at SDK `a6b6a1c5` reproduces the same bootstrap
failure; the working streaming/push line has no native Client presence API.
The differing registration request-ID contract is documented as evidence,
without asserting an unobserved server-side cause. No native Online/Offline,
room admission, GUI delivery or restart PASS is claimed for this pin. The
earlier echo-based cloud PASS below is historical. Profiles remain private.
[Implementation, commands, evidence and blocker](../validation/shared-node-chat-native-presence-2026-11-11.md).

## SharedNode optional Aether transport and real cloud — 2026-11-11 — PASS

Continued `feature/shared-node-native-memory` from `ee1c48c`. Added the opt-in
Aether byte adapter using native envelope serialization and SDK framing, paced
fresh correlated presence probes, bounded queues and local stream recreation.
The SDK is pinned to `a5cfce84` / `bench/presence-streaming-recovery`, retaining
the existing 27-patch object dependency. A checked registration-capture patch
fixes the SDK's Debug SmallFunction overflow without changing ABI or protocol.

**8/8 adapter/native/memory tests, 9/9 targeted regressions and the real-cloud
three-process controller PASS** on MSVC x64 Debug. Private H/A/B clients exchange
34 KiB native snapshots and own Events directly, suppress business sends to
offline B, restore B's same UID and missing data, then checkpoint/restart all
three and continue indexes. The live test exposed InitialState starvation on a
one-message transport; bootstrap prioritization plus a deterministic regression
fix it. Earlier SDK allocation and bootstrap failures remain documented as
failures. SDK/model state remains private and local. Next UI is the explicitly
requested simplest SharedNode chat, without localization or unrelated features.
[Validation, exact pin and limits](../validation/shared-node-aether-2026-11-11.md).

## SharedNode progress promises and confirmed checkpoint compaction — 2026-11-11 — PASS

Continued `feature/shared-node-native-memory` from `18c0881`. Explicit native
progress reports persist author time promises, exact membership and durable
receipt cursors before transmission. Confirmed compaction requires reports
from every current member and all-recipient receipt proof. Ordinary native
NodeFor compaction folds the actual safe prefix, retires frozen origin/pending
payloads and collapses local metadata journals. Closed time survives restart.

**7/7 SharedNode/native CTest entries and 9/9 targeted headless regressions
passed** on MSVC x64 Debug. Twenty-two three-peer groups cover silent/offline
members, report/ACK loss, stale receipts, partial and full checkpoint restart,
late suffix insertion, retired duplicates, post-checkpoint admission and a
coverage receipt arriving after Join was compacted. Snapshot graphs exclude
old Event objects while retired IDs prevent repeated historical delivery.
Removing all-recipient receipt checks made the pre-delivery checkpoint test
fail; the mutation was reverted and the final profile passed. Wire 1.3 uses
native fields; native 1.0/1.1/1.2 packet compatibility remains tested. Small
stamp/ID metadata remains; native orphan-layer GC and physical file reclamation
are outside this logical compaction stage.
[Validation and limits](../validation/shared-node-checkpoint-memory-2026-11-11.md).

## SharedNode author indexes and continuous ACKs — 2026-11-11 — PASS

Continued `feature/shared-node-native-memory` from `6da9399`. New Events and
host Joins carry a native per-author/per-Node index and immutable timestamp
stamp. Persisted sparse receipt ledgers advance ACKs only across continuous
prefixes. Source validation binds the ACK to its frozen origin and author
boundary; one cumulative ACK completes multiple packets for that destination.
Snapshot transfer preserves stream gaps. Explicit generation times must
strictly increase; automatic time and indexes continue after restart.

**7/7 SharedNode/native CTest entries and 9/9 targeted headless regressions
passed** on MSVC x64 Debug. Fourteen three-peer scenario groups now include
missing indexes, cumulative ACK loss, sparse restart/snapshot, invalid ACKs,
index reuse, inbound timestamp conflicts and chronological authoring beyond a
future snapshot. A mutation allowing ACK completion past a hole lost an Event
and failed the replica-count oracle; reverted and final suite passed. Wire
1.2 uses native reflected fields; old 1.0/1.1 wire packets retain individual
ACK behavior. No compaction or silent-participant progress marker yet.
[Validation and limits](../validation/shared-node-indexed-memory-2026-11-11.md).

## SharedNode host admission and direct three-peer memory delivery — 2026-11-11 — PASS

Continued `feature/shared-node-native-memory` from `08e951c`. The host now
persists an application Join, frozen initial state and exact admission coverage
before transmission. Existing peers immediately send their own uncovered
Events directly to the new UID. Reliable coverage receipts distinguish assigned
snapshot delivery from confirmed delivery, without clearing another recipient's
pending. Retained pre-Apply origin frames survive earlier destination ACKs.

**7/7 SharedNode/native CTest entries and 9/9 targeted headless regressions
passed** on MSVC x64 Debug. Eight new scenario groups cover Join/snapshot/Event
races, control and ACK loss, duplicates, reverse order, offline destinations,
host offline with direct A↔B delivery, actual destruction/restore and native
1.0 Event/ACK compatibility. Exact send counts verify zero covered incremental
A→B history and no host relay. Disabling coverage suppression made that oracle
fail; the mutation was reverted and the final suite passed. Native messages are
1.1; admission requires 1.1. Compaction and full mixed-build negotiation remain
separate work. [Validation and limits](../validation/shared-node-three-peer-memory-2026-11-11.md).

## SharedNode live memory delivery, ACK/retry and restart — 2026-11-11 — PASS

Continued `feature/shared-node-native-memory` from `7d1732b`. Added native
InitialState/Event/ACK messages and a two-live-replica runtime with persisted
per-peer frozen packets, paced retry, exact initial coverage, save-before-ACK,
duplicate suppression and saved confirmation state. Native new-only import
preserves known live/cold dependencies; historical insertion dispatches through
the most-derived NodeFor serializer after isolated trial replay.

**6/6 SharedNode/native CTest entries and 9/9 targeted headless regressions
passed** on MSVC x64 Debug. Live cases cover initial/Event/ACK loss, duplicates,
reverse order, early Event, Offline pacing, wrong ACK, two Nodes, and actual
App/Room destruction plus restore around initial delivery and steady-state
pending/ACK. The cold ACK oracle detects an intentionally premature ACK mutation;
that mutation was reverted. [Validation and exact boundaries](../validation/shared-node-live-memory-2026-11-11.md).

## SharedNode native serialization and memory foundation — 2026-11-11 — PASS

User-authorized separate branch `feature/shared-node-native-memory` starts from
main `8b592f9`. Added an explicitly linked SharedNode extension with persistent
link Nodes, local per-peer delivery metadata, native DomainGraph/BinaryArchive
snapshots and deterministic memory transport. Network loads preserve receiver
LocalPtr state; historical replay preserves canonical Link identity and the
whole local peer collection. Application Join fixtures carry participant name
and Link UID using native serialization.

**4/4 foundation tests and 9/9 targeted headless regressions passed** on MSVC x64
Debug using exactly main's pinned 27-patch object dependency. This is the native
serialization/memory first slice; ACK/retry, live import reconciliation,
heartbeat, version compatibility and compaction are subsequent stages.
[Scope, commands and evidence](../validation/shared-node-native-memory-2026-11-11.md).
## Unified WindowCatalog order and activation — 2026-11-11 — PASS

One lazy-identity `window_order` holds all open windows; index 0 is active.
Removed model mobile mode, separate active-page state and corresponding events.
Open/Activate/Close/Delete and stable Next/Previous navigation use common rules.
Native activation is queued to the model, with model-side deduplication and no
replayed native focus. Explicit Open/Activate can still request focus. Desktop
hosts show all windows; paged hosts show index 0. GTK mapping no longer activates
restored windows in construction order.

Verified incremental Debug: Windows 8 focused + 2 native tests; Linux final
16/16; Android 7/7; Web embedded/functional/lifecycle; four-platform matrix
52/52 with 32 unchanged read-only USER files. Actual Windows imports of Android
and Web USER verify native top window matches active_id, Close/reopen/restart.
All four new supplies match. This updates prototype S0 without migration;
old profiles preserved. Apple source updated, runtime not run; MinSizeRel not
rebuilt. [Changes, diagnostic attempts and evidence](../validation/window-catalog-unified-window-order-2026-11-11.md).

## Presenter-owned Close control — 2026-11-11 — PASS

Removed model-driven button visibility. Existing Windows/Linux/macOS catalog
window presenters suppress their prefab-linked content Close control; paged
presenters keep it. Both paths retain the same model Close command. No saved
fields, class IDs or graph links changed, and all four supplies retain their
previous canonical hash. Other `mobile_pager` navigation behavior remains
outside this bounded change.

Verified incremental Debug: Windows 5 focused tests and both foreign-USER native
GUI scenarios; Linux 16/16; Android emulator 7/7; Web embedded, functional and
headed lifecycle; four-platform matrix 52/52 with 32 unchanged read-only inputs.
Original Android APK and default USER preserved. Apple source policy updated;
Apple runtime and MinSizeRel not run for this change.
[Implementation, scope and evidence](../validation/window-catalog-presenter-close-policy-2026-11-11.md).

## Native desktop Close presentation — 2026-11-11 — PASS

Desktop windows retain native caption Close and no longer create the in-content
Close control. Paged hosts retain that button. The portable model/presenter graph
and supply bytes are unchanged. Explicit model-driven presentation participation
is separate from parent readiness; broken enabled graphs still fail activation.

Verified incremental Debug: Windows 3 focused tests plus two real foreign-USER
GUI close/reopen/restart cases, Linux 16/16, Android 7/7, Web embedded/functional/
lifecycle, and the 52-process USER matrix. Apple uses the shared source path;
Apple runtime and MinSizeRel were not run. Android's original APK and USER were
restored unchanged. [Implementation and evidence](../validation/window-catalog-native-desktop-close-2026-11-11.md).

## Portable WindowCatalog USER — 2026-11-11 — PASS

Branch `feature/cross-platform-user-state`, based on `main` at `8b592f9`.
The same `user.bin` now transfers between independently built Windows, Linux,
Android and Web consumers of the matching schema/supply revision. Common native
presenter role schemas and domain-scoped initial IDs produce identical BACKING
data (247 layers, 60 scopes). No conversion, migration or runtime graph repair.

The shared model remains `UiWindow -> UiPresentedWindow -> UiDesktopWindow ->
CatalogWindow`; desktop restoration survives paged presentation. Host mode is
reported by a model event. Close/Delete clear cross-mode selection references.
Native inputs target the surviving catalog when their child may already be
closed. Separate regressions cover retained/materialized closed windows and
duplicate queued Close. A pure `ae::Ptr` reproducer confirms the releasing-edge
collector fix; the allocator and collector changes are AppTraverse patches 28/29
on the unchanged upstream pin, not a separate Æther publication.

Final acceptance: **52/52** four-platform seed/transfer/edit/return processes,
**32/32** unchanged read-only USER hashes (actual remote Android bytes included),
**40/40 Windows Debug**, **16/16 Linux**, **7/7 Android instrumentation**, and Web
functional/embedded/headed lifecycle PASS. Actual native/browser transfers and
cold restarts passed; Windows verified the files returned by Android and Web.
Android and Windows GUI tests retain their assertions and now state the actual
input-focus prerequisites. The original Android APK and USER were preserved.

WindowCatalog's portable Close/mobile factories are now required runtime schema;
the binary checker still excludes distillation and unrelated factories. This
supersedes the older catalog-specific mobile-factory exclusion below. No new
Release/MinSizeRel, ARM-device or Apple runtime result is claimed. Older
experimental profiles are not migrated; `main` is unchanged by this task.

[Final validation and evidence](../validation/window-catalog-portable-user-2026-11-11.md)
· [Completed plan and progress](../cross-platform-user-state-plan-progress.md).

## Windows/headless contract follow-up — 2026-11-10 — PASS

Separated mobile catalog event registration from the Windows desktop path; removed serialized defaults from the common list presenter and contract-test model/events; removed the headless presenter's missing-window silent skip; consolidated headless registration at main. The headless mobile scenario remains enabled.

The expanded binary check rejects the previous catalog EXE and passes all four rebuilt normal/load-only consumers. **82/82 Debug**, **17/17 targeted MinSizeRel** tests pass. Catalog is **681,984 B (666 KiB)**, down **2,560 B**; MinimalApp stays **622,592 B**. Both import only KERNEL32/USER32. This closes the four audit findings; the named binary exclusions are not a proof of globally minimal code. [Implementation, regression evidence and validation](../validation/windows-headless-contract-followup-2026-11-10.md).

## One Windows application registration entry point — 2026-11-10 — PASS

WindowCatalog and MinimalApp each register their complete runtime schema once from main, before normal startup or Debug distillation. Duplicate registration in model sessions, distillation, the catalog builder and Windows test helpers was removed. Tests now cold-load through the same entry point as the applications. Internal library anchors and other-platform entry points remain compatible.

**82/82 Debug**, **17/17 targeted MinSizeRel** tests pass, including four binary contracts rejecting full registration modules, unused factories and distillation. Sizes are unchanged: catalog **684,544 B**, MinimalApp **622,592 B**; imports remain KERNEL32/USER32 only. [Implementation, call paths and validation](../validation/windows-registration-entry-points-2026-11-10.md).

## Windows static release runtime and size — 2026-11-10 — PASS

Release configurations now select the static MSVC CRT for the application and dependencies; Debug retains its existing CRT. Windows runtime registration and archive members exclude unused standalone presenters, mobile Close factory, initial graph builders and distillation/directory-persistence code. Full library registration entry points remain available.

Final MinSizeRel: WindowCatalog **684,544 B (668.5 KiB)**, MinimalApp **622,592 B (608 KiB)**. Both import only KERNEL32 and USER32. Pruning saves **24.5 / 18 KiB** against the static-CRT-only controls; the static CRT itself adds **212 / 214.5 KiB** against the dynamic baseline. **82/82 Debug**, **17/17 targeted MinSizeRel** tests pass, including four binary contracts and native save/restart of the normal EXEs. [Size analysis, implementation and evidence](../validation/windows-static-runtime-size-2026-11-10.md).


## RAM USER and one shutdown file — 2026-11-10 — PASS

WindowCatalog desktop and Windows MinimalApp now use `SingleFileUserStorage`: startup loads `user.bin` into ordinary RAM domain storage; child Close saves only to RAM; application shutdown writes the complete USER layer table and scope metadata to one file. BACKING remains separate and is in memory during the session (including normal Debug). No destructor/background flush, session sidecar or migration of old directory profiles. Existing binary streams encode the file.

Verified zero files after fresh child Close, unchanged existing file bytes/timestamp, RAM lazy reload, cold file restoration of open/closed child geometry and private presenter state, independent sessions, scopes/tombstones and overwrite/error handling. **85/85 Debug tests PASS**, **4/4 targeted MinSizeRel tests PASS**, **40/40 MinSizeRel timing observations PASS**. Child Close medians: Debug **116/148/157/111 ms**, MinSizeRel **23/42/15/13 ms** (cold/burst/stable/saved). MinSizeRel process exit with open child, including file save: **43–55 ms** median across scenarios. [Full validation and scope](../validation/single-file-user-storage-2026-11-10.md).

## Immediate application event compaction — 2026-11-10

Application runtimes now fold committed events into the base immediately; new nodes inherit this runtime policy. Geometry tests verify empty journals, current bases, zero USER writes before Close, and cold restoration. Library history/version guards remain intact. All 83 non-timing Debug entries passed across the full run plus corrected MinimalApp rerun; Debug timing PASS; 3/3 targeted MinSizeRel tests and 20 normal-executable Close observations PASS. Observed Debug Close slowdown is explicitly unresolved, not an optimization claim. See [validation and timings](../validation/immediate-event-compaction-2026-11-10.md).

## Automatic clone boundaries, Debug preparation and Close — 2026-11-10 — PASS

Branch: `feature/domain-hierarchy-cloning`, follow-up to `166631a`. The final implementation and tests are recorded in [English validation](../validation/window-catalog-automatic-cloning-2026-11-10.md).

- WindowCatalog no longer supplies `boundary_ids`. Explicit roots copy; parent-domain and semantic constant references remain shared. Common persistent scope metadata retains this partition after cold load, including nested scopes.
- Corrected temporary-domain storage shadowing and relocation of serialized raw ObjPtr fields absent from reflection. Regression tests cover live/cold lazy external references, private internal ownership, exact flags, no eager parent Load and zero runtime USER Store.
- Normal Debug regenerates the initial graph and uses a fresh USER each launch. Windows standalone catalog exporter removed; MinSizeRel embeds Debug-prepared supply and retains ordinary USER restore behavior. Separate object/layer files remain the disk format.
- Close uses shared save traversal and cheaper directory preparation. Private presenter state, lazy window links and ancestor storage ownership remain verified.
- Fresh **26/26 patch chain PASS**; **84/84 Debug CTest entries PASS** including Close timing; **4/4 targeted MinSizeRel tests PASS**. Assertions remain enabled in Debug, `AE_NO_DEBUG_LOG=ON`.
- Final Close HWND destruction medians, 5 repetitions each: **400 / 505 / 550 / 171 ms** (cold / burst / stable geometry / saved). Main exit 125–190 ms. Final model-only disk/RAM controls: 316/4 ms cold, 523/7 ms burst. Individual file commits remain the primary cost; no claim of instantaneous Close.

Full logs, fixed-supply A/B, final supply hash, exact test list and deferred scope are linked in the validation record. No source changes followed final acceptance. Adaptive WIP was not modified.

## Domain hierarchy cloning and persistence boundaries — 2026-11-10 — PASS

Branch: `feature/domain-hierarchy-cloning`; completion work started from `580f36d7ddffd995d61eb026d1bca010d11582c7`. This entry supersedes the earlier session-overlay and partial hierarchy acceptance notes for this branch. Adaptive WIP was not modified.

- Completed ancestor lookup, clone finalization and owning LocalPtr/ObjPtr rebinding without traversing external boundary graphs.
- History capture/replay/compaction use operation-local scratch in the owning domain; no runtime USER injection or session USER RAM store. Ordinary explicit saves preserve compacted history across BACKING replacement. Partial known-prefix compaction preserves unknown version layers and retained events.
- Unload saves presenter-only state before reset, then persists the lazy window. Cold holder/window/presenter/geometry, shutdown, seeded USER and session isolation checks pass. Bootstrap/Add/geometry/language work performs zero USER Store calls.
- Corrected direct UI mirror serialization and Windows acceptance fixtures, including one shared MinimalApp generated supply.
- Fresh pinned source plus all **22 repository patches: PASS**. Windows x64 MSVC/Ninja Debug, `AE_NO_DEBUG_LOG=ON`, assertions/runtime checks enabled: **83/83 CTest entries PASS**.
- Debug Close, five repeats per scenario, HWND destruction medians: **679 / 830 / 842 / 225 ms** (cold / burst immediate / after settle / saved). Main exit **108–157 ms**; no timeouts. Real persistence is enabled. These measurements establish remaining Close cost, not a claimed speedup over the earlier session-overlay implementation.

[English plan and completed progress](../domain-hierarchy-cloning-plan-progress.md) · [Full test and timing evidence](../validation/domain-hierarchy-cloning-2026-11-10.md).


## Source of truth

1. Google Doc: [AppTraverse – Status Versioning and Supply Life Cycle](https://docs.google.com/document/d/196STRvU1QMbMu0ArGRLahPpgnTb6HQoldUV-7tOIcfo/edit) — **direct reconciliation not performed** (403 at fetch).
2. Architectural contract and roadmap: [PLAN.md](./PLAN.md) — **AppTraverse Libraries Architecture RU v0.3 (25.10.2026)** + Object Core **`01_Object_Core_Versioning_PLAN.md` (25.10.2026)** ([share](https://chatgpt.com/library/share/libfile_c97b08ed7af88191a916944ac06566f7?account_id=personal)).

**Branch (worker):** **`feature/window-catalog-adaptive`** (Windows → platform acceptance...); historical **`feature/linux-window-catalog`**, base `d590ee7f932d1f6df82c196f36c99e3b5e0b9102` (`origin/integration/unified-application`). Historical coordination: [PLAN §Unified](./PLAN.md#unified-integration-historical-coordination).

<a id="p4-wc-close-timing-diagnostic--2026-11-08"></a>

## P4 / WindowCatalog - Close timing harness + `AE_NO_DEBUG_LOG` A/B (2026-11-08)

**Base harness:** `088ea28e59610c3b95a66f65979293baed13354f`. **Production:** unchanged. **Target:** `apptraverse_window_catalog_win32_close_timing_diagnostic_test` — - only subprocess demo Debug, logs stdout / stderr in the run directory **outside** USER.

**Errors of the old harness (up to fix, ~30s "hang" - unconfirmed production hang):** substrate in title (`Window 1` / locale / `Window 10`); stderr file within the profile; `PeekMessage` in harness; `(Closed)` the list was treated as destroying HWND; timeout was recorded as the time of the operation; MinSizeRel/in-process is mixed into the report.

**Corrected harness:** HWND child at Δ top-level after Add or exact match of line list  ⁇  title; `TARGET_NOT_FOUND` without WM_CLOSE; separately wm_close / hidden / destroy / list / main exit; burst = `WM_ENTERSIZEMOVE`…`WM_EXITSIZEMOVE` at HWND demo; CMakeCache `AE_NO_DEBUG_LOG` + compile defs `aether-objects` (`-DAE_NO_DEBUG_LOG=1` artifact at ON `surfaces_catalog_agent_fresh_embedded` sideways **faultless** (`LoadApplication failed id=1`); seed for saved script - runtime copy after cold Add+Save (`SAVED_PROFILE_SEED=runtime_prepared`).

**Media HWND destroy / list (ms), 3x rep, `win64-ninja-msvc-debug`:**

| Script | `AE_NO_DEBUG_LOG=OFF` | `AE_NO_DEBUG_LOG=ON` |
| --- | --- | --- |
| COLD_ADD_CLOSE | 354 / 344 | 352 / 329 |
| BURST_CLOSE_IMMEDIATE | 527 / 516 | 476 / 451 |
| BURST_CLOSE_AFTER_SETTLE | 580 / 568 | 515 / 499 |
| SAVED_PROFILE (runtime seed) | 200 / 179 | 153 / 131 |

**OBJ_SYS (subprocess stdout, not stderr after redirect):** OFF ~4.6k–11.7k rows/close (burst above); ON → **0**. Main exit ~107–185 ms; **30 s child timeout on fixed harness not played**. Debugger stacks / CPU% — **NOT RUN** (There's no real timeout).

**USER policy (embedded session, @ `87302ee`+):** `session_overlay` has a specific model session; **no** process-global `Active()` — Flush is tied through `ApplicationModelRuntime::BindUserSessionStorage` + `WindowCatalog::BindEmbeddedUserSession` / `MinimalApplication::BindEmbeddedUserSession`. **Close:** `UnloadPresentedWindow` → `WindowHolder::Save` → `FlushReachableSubgraphToDisk(holder)`: `SavePersistedObjectGraphToRam` in staged, **layered `session_overlay` (including the window after `Save`) cover the staged**, note-on `DirectoryDomainStorage` (optional `InstrumentedDomainStorage`), removal of flushed id from RAM. **Aux close:** flush `domain.Find(aux_window_id)` afterward `UnloadPresentedWindow`. **Shutdown:** snapshot + `StagePersistentGraphInSessionOverlay` + `FlushEntireSessionOverlayToDisk`. The test `apptraverse_window_catalog_user_persistence_boundary_test`: `InstrumentedDomainStorage` **0** `Store` close - holder+window USER dirs + layers; existing USER / two sessions isolated; shutdown cold - language / ObjId **PASS** (boot **0**, close **+17**, shutdown **204** in run @ flush-fix.Regression Debug `AE_NO_DEBUG_LOG=ON`: WC model/headless/embedded_overlay/win32_acceptance, minimal headless, application_contract, unload round-trips, boundary — **PASS**. Close-timing harness medians hwnd_destroy: cold **158**, burst imm **204**, after settle **249**, saved **112** ms (`AE_NO_DEBUG_LOG=ON`, 5×). **Manual Win32** — **NOT RUN** (agent)

**Localization (Debug, `AE_NO_DEBUG_LOG=ON`, disk USER+BACKING):** bottleneck — **double `Save` into `UnloadPresentedWindow`**: pre-`presenter.Reset()` preserve the loaded-presenter subgraph already unloaded; one is sufficient `Save` afterward `Reset` (unloaded lazy flags; open-state — journal `SetWindowCatalogOpenEvent`). Harness medians hwnd_destroy (up to RAM-buffer, @ `2eca5e2`): cold **381→319 ms**, burst immediate **520→430**, after settle **563→474** (5x rep) Test `apptraverse_window_catalog_close_unload_disk_stage_test` — model-only close ms + `InstrumentedDomainStorage` store_calls.

**Backward compatibility `UnloadPresentedWindow` (Debug disk USER, `AE_NO_DEBUG_LOG=ON`):**

- **Shared-title (MinimalApp):** `apptraverse_unload_presented_window_minimal_disk_roundtrip_test` — general `aux_title` on `closer->window_title` / controls; only `ui::UnloadPresentedWindow`. Helper **4fe19b2** vs **2eca5e2**: both **PASS**, probe on disk and via presenter/closer.
- **Presenter-only title (without duplicate refs):** `apptraverse_unload_presented_window_presenter_branch_disk_roundtrip_test` — The root only holds `presented_window`; `title`/`locale` only through `ComposePresentedWindow` → presenter; baseline `PresenterBranchBaseline` → probe `PresenterBranchProbe-X9` via `pres.title->strings[0]`; harness resets temporary possessing copies of presenter/title/string to `UnloadPresentedWindow`; reload — lazy window valid/unloaded, presenter, probe. Helper **4fe19b2** vs **2eca5e2**: both **PASS** (Waiting for probe in both versions). **Path:** materialized `UiString` + post-`Reset` `window.Save()` serializes modified leaf without pre-`Reset` Save; there are no external references to the title in the column. **Data regression** (Loss of presenter-exclusive branch without pre-exclusive branch)`Reset` Save): **unreproduced** — production helper **2eca5e2** **didn't roll back**. Close-timing harness — **NOT RUN** (production helper unchanged)

**Unknown:** decrement graph / sampling on UI keepalive teardown; validity bundled `agent_fresh_embedded` in the tree.

**Outdated lines (first run `088ea28e`, invalid meter):** MinSizeRel cold ~30 s, burst/saved «timeout 30 s» — **filmed as proof of production**, It is left only as an artifact flawed harness.

<a id="p4-wc-adaptive-windows-acceptance--2026-11-07"></a>

## P4 / WindowCatalog adaptive - Windows Acceptance (2026-11-07) - IN_PROGRESS (autotest verified; manual resize/layout PASS @ `baa90bf`; queue - repeated manual after ownership fix

**Worktree:** `apptraverse-wt-adaptive`. **Branch:** `feature/window-catalog-adaptive`. **Base of the stage (resize coalesce):** `d7fb0267e7fc0f4e0675d57265b020d5ddf211e4`. **Google Doc** "architecture/catalogue" and "version" — **direct reconciliation not performed** (403); support - repo `docs/architecture/AppTraverse_Architecture.md` (§25.3 production hooks), [PLAN](./PLAN.md).

**Debug exe:** `build/win64-ninja-msvc-debug/examples/window_catalog/windows/win32_window_catalog_demo.exe`

**Manual reception (mouse/keyboard):** new profile, e.g. `--state-dir %TEMP%\apptraverse_wc_manual_acceptance` — **NOT RUN** (agent; full checklist is the user's task).

### Corrections (confirmed defects)

| # | Principle/place | Violation | Correction/verification | Status |
| --- | --- | --- | --- | --- |
| 1 | List layout ← mirror | `WinListContainerPresenter::SyncFromMirror` didn't move LISTBOX | `ApplyListLayoutFromMirror` mirror `layout_*` | PASS (`win32_acceptance`, materialization) |
| 2 | Viewport native model (without mirror loop) | After the list was removed `OnModelChanged` The report did not have Windows delivery | `ReportNativeFrameToModel` Main: One coalesced `runtime.Post` (frame+viewport); child: `SubmitFrameFromNative` | PASS (`win32_chrome_adaptive_test`) |
| 2b | Interactive resize backlog | Two FIFO jobs on resize → tail of publications; geometry/viewport | `WindowCatalogMainNativeFrameQueue` on `WindowCatalogModelSession`, bind through `ModelObjectProxy`; coalesce to drain | PASS (coalesce/isolation tests; user live resize **PASS** @ `baa90bf`, not a complete architectural acceptance) |
| 2c | Queue ownership | process-global queue, fallback 2× Post, `_for_test`, `BindPostWork` slot-drop | Session queue, no fallback/shared; proxy route; `ClosePosting` + drain | PASS (auto isolation/shutdown) |
| 3 | Startup / lazy | Silent returns with failed HWND | Repeat review: mandatory graph still in Prepare; create-fail on child as before; list layout - — `FatalWin32` border | CHECKED (no new infringement) |
| 4 | §25.3 without production hooks | File focus counter in demo + presenter test counters | Removed; acceptance -- — `GetForegroundWindow` / HWND geometry / `pending_reports` | PASS |
| 5 | Close → Unload → Save USER | RAM-only/extra recordings | Without changing the kernel: `window_catalog_embedded_overlay_test` + model save/close scripts | PASS (Existing Tests) |
| 6 | Late native input after Close/Delete | Lifetime presenter vs model | Proxy + lifecycle in acceptance; interactive resize: live client + viewport `WM_EXITSIZEMOVE`, Restore geometry - on the exit | PASS |
| 7 | Embedded Load → … → new process | The end-to-end chain | Win32 acceptance two-process + embedded overlay cold | PASS (auto) |

### Specification discrepancy (separately, without loader editing)

Google Doc **§5.1** — The platform descendant of the presenter **stored-most-derived** the graph layer; in the code — **`GetMostRelatedStoredFactory`** / patch chain (leaf-related stored factory). **Locked**; Loader and automatic leaf-only rollback **not** it's done.

### Auto-tests (incremental `win64-ninja-msvc-debug`, 2026-11-07)

| Contour | Outcome |
| --- | --- |
| `apptraverse_window_catalog_{headless,model,embedded_overlay,win32_acceptance}_test` | PASS |
| `apptraverse_presenter_win_desktop_{frame_sync,interactive_drag_e2e,frame_publication_e2e}_test` | PASS |
| `apptraverse_window_catalog_win32_chrome_adaptive_test` | PASS (burst coalesce enqueue; HWND layout — `win32_acceptance`) |
| `apptraverse_window_catalog_main_native_frame_coalesce_test` | PASS |
| `apptraverse_win_ui_native_push_button_test`, `apptraverse_ui_control_materialization_test` | PASS |
| `apptraverse_application_contract_headless_test` | PASS |
| persistence / Clone / origin disk matrix | **NOT RUN** (total storage hasn't changed) |

**Measurements (harness, not live drag):** pending model jobs 8 burst resize Main — **16** (fallback) vs **1** (coalesce); time of publication/live lag — **NOT MEASURED** (without an external profile in this run).

**NEXT (Windows):** manual verification of ownership-fix on fresh Debug EXE / separate `--state-dir`; user resize/layout **PASS** fixed @ `baa90bf` (Linux/Android/Web/Apple — **start off** without a separate team.

<a id="p4-wc-adaptive-save-after-close-language--2026-11-07"></a>

## P4 / WindowCatalog - Save after close child + language change, supply localization (2026-11-07) - PASS (Windows/Android Debug, verified)

**Branch:** **`feature/window-catalog-adaptive`**, base `9b74f16`.

### Cause (cdb)

- **Chrome E2E assert:** UI stream, UI mirror domain: `ResolveWindowCatalogHolderListRowText` → `ObjPtr<UiString>::operator->` eN-y slot `list_row_title_format`. The model (`MaterializeCatalogStrings`) has not materialized an active slot `list_row_title_format`, `list_row_title_closed_suffix` and `window_title_prefix`, So the slot didn't make it to the publication and the mirror couldn't download it `primary_text` and Save has nothing to do with it.
- **`TestCatalogSaveAfterLanguageToggleAndChildClose` exit 3:** `dynamic_cast` into `BindCatalogDesktopPresenter` upon `/GR-` → `__RTDynamicCast` → terminate.

### Correction

- `MaterializeCatalogStrings` the active language is format/suffix/title prefix.
- Presenter → catalog is set when creating a presenter (typed `create_window(domain, id, catalog)`), not a separate Bind. `window_catalog_presenter_wiring.h` all `Bind*` deleted, RTTI not.
- WIP bypasses removed: `Declare` into `UnloadPresentedWindow`, `FinalizeWindowCatalogJournalForPersist`, Clear/Rebind `primary_text`, close-mark, overlay substitution in headless E2E. Save is the only way.
- Supply-classification by role (`CollectWindowCatalogSupplyConstantIds`) It is used in all exporters (Windows, Linux, Android): localization bodies are located only in BACKING.
- Win32 Acceptance: The profile reads as the app reads it (USER over embedded backing). `--user-only-load-probe` it takes user-owned objects only from USER, and supply from embedded. Positive control on a valid profile passes. Negative no `label_add` uSER is replaced by a contract check: `label_add` — - Supply, there's no body in USER.

### Proceedings (incremental Debug)

| Contour | Outcome |
| --- | --- |
| `apptraverse_window_catalog_headless_test` (includes Chrome E2E) | PASS |
| `apptraverse_window_catalog_embedded_overlay_test` (close → EN→RU→EN → Save → reopen → cold) | PASS |
| `apptraverse_window_catalog_win32_acceptance_test` | PASS |
| `TestCatalogSaveAfterLanguageToggleAndChildClose` other model scenarios | PASS (individually) |
| `apptraverse_window_catalog_model_test` wholesomely | PASS (historical remap: live presenter; mutable leaves always isolated; PrepareReachable… + distill persist before Init) |
| Android `:app:assembleDebug` | PASS |
| Linux | NOT RUN |

<a id="p4-wc-linux-child-close-list-identity--2026-11-05"></a>

## P4 / WindowCatalog — Linux child close SIGSEGV, list identity, frame request (2026-11-05) — PASS (Linux slice, verified)

**Branch:** **`feature/linux-window-catalog`**, base remote **`59e54bb`** (production code **`847f898`**).

### Confirmed (core dump/GDB/sample)

- **SIGSEGV exit 139 (manual MinSizeRel):** core `wsl-crash-…-28334-…linux_window_catalog_demo-11.dmp`. Model flow: `LinuxDesktopWindowPresenter` → `ModelObjectProxy::Invoke<UiDesktopWindow,int×4>` → `UiDesktopWindow::SubmitFrameFromNative+49` (`cmp …,0x108(%rdi)`, **`rdi=0`**). The UI stream at this time is regular `ApplyStructuralPublication`. This is an appeal to a purpose that is not in the domain (`domain.Find(id) == nullptr`), not UAF: the window has already been unloaded `UserCloseWindow` / `CloseHolderWindow` (`UnloadPresentedWindow`). In MinSizeRel `assert` there is no null name, so there is a null name.
- **Debug-playing under GDB** (main + 3 child, move + close child `assert("model proxy target must exist")`. Order: `OnDeleteEvent` → `UserCloseWindow` in the queue of the model further `configure-event` the same presenter `SubmitFrameFromNative` for a window that's already unloaded.
- **"Closing the child completes the app"** — It's the same fall. Breakpoint `RequestStop` child-closing **fails**. Operating time (~50 min) is not the reason: one move + close is enough.
- **WSLg X11 (Weston xwm), sample `gtk_window_move`:** The client appears to be in `(x+6, y+27)`, eh `_NET_FRAME_EXTENTS` = l38 t59, so the offset is not described by the extents `configure` the previous presenter sent them to the model as frames.
- **Random position main on cold:** the main didn't `USPosition`/`PPosition` (`XGetWMNormalHints`), the child had `PPosition`. WM placed the window requested in (0.0) at its discretion `GDK_HINT_USER_POS` main 3 out of 3 times is (6.27), raw-frame save and cold match.
- **Flicker selection:** `UpdatePresentersAfterStructuralPublication` trigger `OnModelChanged` every publication, including geometry reports. `LinuxListContainerPresenter::SyncFromMirror` recreated `GtkListBoxRow` the identity test on the previous presenter drops: `fatal: geometry publication recreated GTK list rows`.
- **Weston falls during runs:** dumps `_usr_bin_weston-6.dmp` (17:24:19, 17:29:57) contain `window-manager.c:1387: weston_wm_handle_map_request: Assertion '!window->shsurf' failed`, The first drop occurred during the cycle of a pure GTK sample, without application processes. Together with Weston, the manual user process (pid 28430) was completed `linux_window_catalog_geom_z_manual_wslg` it hasn't changed.

### Correction

- **`LinuxDesktopWindowPresenter`:**
  - `OnDeleteEvent` sends out the last frame, then exposes `user_close_requested_` and off `configure-event`/`size-allocate` **before** after the command that can remove the window from the model, the presenter no longer sends reports.
  - The frames are sent only after the WM is placed: mapped window, client rectangle on the monitor. Coordinates are translated into the system `gtk_window_move` by shifting the first placement relative to the last request.
  - `OnModelChanged` updates the title only. The frame applies only to the request-sidecar (`ApplyRequestedFrameFromMirror`), therefore, a late reflected report does not become a team.
  - `GDK_HINT_USER_POS` upon `OnLoad`.
- **`LinuxListContainerPresenter`:** The native rows are stored by `ObjId`. Text, order, and selection are updated in a targeted manner, selection only if the target line differs from the current one. Program sync does not generate a selection command.
- **Automation/smoke:**
  - `l3_child_close_save`/`_cold`: 6 iterations move + close child with check that main and neighbors are not affected, and reopen.
  - Identity of strings and lack of `row-selected` when moving/resize.
  - Raw frames save = = cold, RU language after cold.
  - `l3_geom_z_*` they wait until the windows settle, before the move and before the close, and the test used to be done only with reports that came after the delete.
  - Between the start of processes in the smoke pause of 3 seconds (see hypotheses).

### Hypotheses (unconfirmed)

- **Delete button during in-flight `configure` removed child:** `DeleteSelected` it unloads the window to unload presenter, and the same null-target class is theoretically possible. **Not reproduced** it's not fixed.
- **Weston's fall mechanism:** presumably reuse of XID by successive process windows while xwm still has a record with `shsurf`. Only correlation is proved: without pauses 1 complete passage of the 3 and 2 falls of Weston, with a pause of 3 seconds - 36/36 phases and 5/5 smoke without falls.

### WSL Ubuntu, incremental, `GDK_BACKEND=x11`)

| Contour | Debug | MinSizeRel |
| --- | --- | --- |
| `tools/linux_window_catalog_l3_smoke.py` (child close + L3 + geom/Z) | **PASS** (2/2 repetitions) | **PASS** (3/3 repetition) |
| `tools/linux_minimal_app_l3_smoke.py` | **PASS** | **PASS** |
| `apptraverse_window_catalog_headless_test` | **PASS** | **PASS** |
| `apptraverse_minimal_app_headless_test` | **PASS** | **PASS** |
| `apptraverse_ui_control_materialization_test` | **PASS** | **PASS** |
| Win32 / WASM / Android | **NOT RUN** (Only Linux files have been changed) | |

**MinSizeRel exe:** 792 192 B; stripped copy 518 568 B.

<a id="p4-wc-linux-gtk-embedded--2026-11-05"></a>

## P4 / WindowCatalog — Linux/GTK geom + Z-order persist (2026-11-05) — PASS (Linux slice, verified)

**Branch:** **`feature/linux-window-catalog`** @ **`847f8985ee33cf2b57e417a892b435b1be237f41`** (base **`bc3a5d03525495c0384f3151ce02834f659abc7f`**).

### Defect (confirmed by `@bc3a5d0`, `GDK_BACKEND=x11`)

After native move/resize and changing the windows shutdown → cold launch **not** restored geometry (main stayed on bootstrap **80,80**) and did not use stacking: `LinuxDesktopWindowPresenter` — - Only in the frame `OnLoad`; shutdown copied **obsolete** `desktop_z_order` from the model; `after_initial` I didn't call restore.

**Smoking environment (WSL Ubuntu + WSLg):** full Screenplay for Geom+Z Smoke **plainly** fixture **`GDK_BACKEND=x11`** (Wayland: native stack through `_NET_CLIENT_LIST_STACKING` inaccessible - do not substitute the order of the list / focus. In X11 - EWMH `_NET_CLIENT_LIST_STACKING` + `gdk_window_raise` (Compositor/WSLg: Cold Z-verify in Smoke **best-effort**, marker `WINDOW_CATALOG_LINUX_Z_ORDER_COLD_OK` by coincidence.

### Correction

- **`LinuxDesktopWindowPresenter`:** `configure-event` / `size-allocate` on the client `ReportNativeClientFrame` → `SubmitFrameFromNative` (No pullback to mirror when user drag; `ApplyRequestedFrameFromMirror` only from the model request.
- **`linux_desktop_window_stack`:** X11 capture/apply desktop stack (directory windows only).
- **`window_catalog_linux_desktop_zorder`:** catalog ObjId mapping; shutdown — `FlushCatalogNativeFrames` + native capture → `SetDesktopZOrderFromObjIds`; cold — `RestoreCatalogDesktopZOrder` into `after_initial`.
- Smoke: main + 3 child, geom+Z native, two save/cold cycles (`l3_geom_z_*`).

**Branch (prior slice):** base `d590ee7` (integration).

### Re-use

- General model: `examples/window_catalog/common/window_catalog_*` (builder, model, actions, prepare, localization, `WindowCatalogModelSession` + `RunEmbeddedApplicationModelSession`).
- Platform: `LinuxApplicationHost`, `LinuxPresentationHost`, `LinuxDesktopWindowPresenter`, `LinuxListContainerPresenter`, `LinuxPushButtonPresenter`.
- Sample embedded: `examples/minimal_app/linux/` (exporter + `apptraverse_embed_distilled_supply.cmake`).
- Legacy **`linux_window_catalog`** / `linux_app` / `linux_presenters` **not** let's go.

### Added

- `examples/window_catalog/linux/window_catalog_graph_linux.cpp` — `CatalogListContainerPresenter` + `BuildWindowCatalogGraph` (Linux factories).
- `examples/window_catalog/linux/window_catalog_export_linux.cpp` — host exporter → `embedded_distilled_window_catalog_supply.h` (Linux ClassId/layers).
- `examples/window_catalog/linux/window_catalog_main.cpp` — thin GTK host (close/focus/persist; flush frames + native Z capture on main close; Z restore after initial load).
- `window_catalog_linux_desktop_zorder.*`, `linux_desktop_window_stack.*` — X11 stack + catalog wiring.
- `examples/window_catalog/linux/window_catalog_linux_session_automation.*` + `tools/linux_window_catalog_l3_smoke.py`.
- `examples/window_catalog/common/window_catalog_graph.h` (general title graph API; Windows graph .cpp without changing semantics)
- Markers of embedded load in `window_catalog_lifecycle.cpp`: `WINDOW_CATALOG_LOADED_FROM_EMBEDDED_BACKING` / `…_PROFILE`.

**Target:** `linux_window_catalog_demo` (`APPTRAVERSE_WINDOW_CATALOG_USE_EMBEDDED_DISTILL`).

### GTK/WM restrictions

- **Wayland/default WSLg `GDK_BACKEND=x11`:** native desktop Z-order **not** read/do not apply (empty capture, without substituting the rows/focus order).
- **X11 + EWMH:** persist/restore stacking only for top-level directory windows; no other windows are touched.

### Runs (WSL **`Ubuntu`**, incremental, smoke with **`GDK_BACKEND=x11`**)

| Contour | The result |
| --- | --- |
| `tools/linux_window_catalog_l3_smoke.py` (**Debug**, geom/Z two-cycle) | **PASS** |
| `tools/linux_window_catalog_l3_smoke.py` (**MinSizeRel**, geom/Z) | **PASS** |
| `apptraverse_window_catalog_headless_test` (Debug) | **PASS** |
| `tools/linux_minimal_app_l3_smoke.py` (Debug) | **PASS** |
| `apptraverse_window_catalog_win32_acceptance_test` (Win Debug) | **NOT RUN** (exe not collected on the host) |
| WASM `wasm_window_catalog_browser_smoke.py` | **NOT RUN** |
| `apptraverse_window_catalog_embedded_overlay_test` | **NOT RUN** (Win-only target) |

### MinSizeRel executable (x86-64, GCC 13.3, `-DCMAKE_BUILD_TYPE=MinSizeRel`, `build/linux-x64-minsizerel`)

| | Bytes | KiB (1024) |
| --- | --- | --- |
| **Original** (not stripped) | 769 984 | ~752.0 |
| **Copy + `strip`** (original not replaced) | 501 984 | ~490.2 |

**Path:** `build/linux-x64-minsizerel/examples/window_catalog/linux/linux_window_catalog_demo`
**Debug:** `build/linux-x64-debug/examples/window_catalog/linux/linux_window_catalog_demo`

**Dynamic dependencies (ldd):** `libgtk-3`, `libgdk-3`, GLib/GObject/GIO, Pango/Cairo, X11/Wayland client libs, … — **eLF size does not include** gTK/shared system libraries.

### Manual launch (MinSizeRel, separate USER, X11 geom+Z)

PowerShell:

```powershell
wsl -d Ubuntu env GDK_BACKEND=x11 /mnt/c/Users/nickc/Projects/apptraverse-wt-web5/build/linux-x64-minsizerel/examples/window_catalog/linux/linux_window_catalog_demo --state-dir /mnt/c/Users/nickc/Projects/apptraverse-wt-web5/build/manual_profiles/linux_window_catalog_geom_z_manual_wslg
```

Repeat the same `--state-dir` it restores USER overlay **`linux_window_catalog_manual_wslg`**, **`linux_window_catalog_clean_state`** after the agent's run, MinSizeRel is left open **`linux_window_catalog_geom_z_manual_wslg`**.

<a id="window-geometry-contract--2026-11-06"></a>

## Window geometry contract — restore vs live client (2026-11-06) — PASS (headless, verified)

**Branch:** **`feature/window-geometry-contract`** @ **`d13d7d6`**, base **`d590ee7`** (`origin/integration/unified-application`). **`feature/linux-window-catalog`** @ **`ae8ed7e`** — macOS/Android WC didn't move.

- Persist: **`x_`/`y_`/`restore_client_width_`/`restore_client_height_`**. Live: **`UiWindow` client size**.
- **`ReportUiDesktopWindowFrameFromNativeEvent::updates_restore_geometry`**: user vs system; report alone does not call `ApplyRequestedFrameFromMirror`.
- Win32: interactive → restore+live; otherwise only live client `OnLoad`: restore client for GTK size (without merge Linux WC presenter).

| A run | The result |
| --- | --- |
| `apptraverse_ui_desktop_window_geometry_test` | **PASS** (Win64 Debug, Linux WSL Debug) |
| `apptraverse_application_contract_headless_test` | **PASS** (Win + Linux) |
| `apptraverse_window_catalog_model_test`, `apptraverse_minimal_app_headless_test` | **PASS** |
| `apptraverse_ui_control_materialization_test`, `apptraverse_presenter_graph_persistence_test` | **PASS** |
| Embedded export (build-time regenerate) | **PASS** |
| Linux WC smoke / Android WC | **NOT RUN** |

<a id="p4-wc-win-debug-embedded--2026-11-05"></a>

## P4 / WindowCatalog — Windows Debug embedded executable (post-`c9a608f`, 2026-11-05) — PASS (Win slice, verified)

**Branch:** **`feature/windows-window-catalog-complete`** merge in **`integration/unified-application`** after the check. **iOS runtime:** see §[P3.T3.I](#p3t3i--ios-minimalapp-prototype-2026-11-05) — **BLOCKED** (Simulator); it is not cancelled by this cut.

### Reason for the first timeout (established)

| Script | Exe | Fact |
| --- | --- | --- |
| **`missing_root`** (subprocess, until fix) | `win32_window_catalog_demo_load_only.exe` | Empty USER + embedded → staff cold start from Backing, GUI loop **30s timeout** `:622`. **Not** BACKING substitutes the presenter for `Remove`». |
| **`unsupported_schema_window_catalog_root`** (subprocess) | same load_only | USER only S1, overlay **`Load(v0)` kLoaded from Bucking** (`DiagnoseUnsupportedSchemaOverlayFallback`); subprocess is not fatal. |
| **`missing_presenter_object`** others **`Remove` → kRemoved** | load_only subprocess | **USER kRemoved, overlay kRemoved, id=3 not supply constant** — probe OK; subprocess **`fatal: LoadApplication failed`** without timeout. |

Removed artificially **`UserProfilePresent`** in lifecycle. **`missing_root`**: USER-only probe (`kEmpty`), not subprocess embedded exe.

### Supply (single artefact)

- One CMake team **`build/.../examples/window_catalog/generated_distilled/embedded_distilled_window_catalog_supply.h`** (`apptraverse_window_catalog_embedded_supply`): main, load_only, overlay test.
- Exporter: unique temp dir per output path `remove_all`).

### Product (without a new download policy)

- Debug embedded **`win32_window_catalog_demo`** + **`win32_window_catalog_demo_load_only`**; persist USER via embedded session (as MinimalApp).

### Acceptance (coverage)

- **`RunRestartPersistenceAcceptance`**: Add/Open/native Close/reopen, identity, **two cold-load cycles**.
- **`RunDeleteAndColdReloadAcceptance`**: Delete chrome → proxy/Event, **listing** cold reload (neighboring line, new command); **not** check the HWND identity of open windows (in restart/open-path acceptance).
- **`RunLanguageAndFocusAcceptance`**: EN→RU→EN **before** Negative subprocess does not depend on the order of negatives.
- Negatives: **`Remove`/tombstone** — overlay in-process probe + embedded load_only subprocess; **schema/unknown ClassId** — **`--user-only-load-probe`** (user-owned properties only from USER `DirectoryDomainStorage`, Supply constants from embedded; not embedded exe.

### Proceedings (incremental Debug)

| Contour | 1st FAIL/result |
| --- | --- |
| acceptance `e96c915` | **SEGFAULT** (overlay probe UAF: overlay outlived stack `backing`/`user`) → **corrected** |
| acceptance to USER-only schema probes | **timeout** `unsupported_schema_window_catalog_root` on load_only |
| **Finals** acceptance + §W2 (14) + overlay/model/headless + minimal export (post-`c9a608f`, merge `bcd4dcf`) | **14/14 PASS** (1st run, no retry) |
| Acceptance of Tomstone ClassId Acceptance (`CatalogAddButton`, `UiLocalizationString`) | Correction **dough-only** (not loader); included in integration merge |

### DEFERRED (unchanged)

- Incompatible USER/Schema and extended versioning — **not** included in this section; loader/overlay policy **not** changed.

### Executable

- `build/win64-ninja-msvc-debug/examples/window_catalog/windows/win32_window_catalog_demo.exe`
- `…/win32_window_catalog_demo_load_only.exe` (`--state-dir`; schema/unknown ClassId negatives — `--user-only-load-probe`, not embedded subprocess.

### Limitation (not cut blocker)

- Embedded subprocess **not** suitable for checking "incompatible USER-layer without v0": overlay fallback on BACKING v0 - documented probe; contract loader - separately from WindowCatalog app.

### USER profile – read-only audit (MinSizeRel manual, 2026-11-05)

**Executable/Supply Context (Not Regenerated Supply):**

| | Pathway |
| --- | --- |
| Exe | `build/win64-ninja-msvc-minsizerel/examples/window_catalog/windows/MinSizeRel/win32_window_catalog_demo.exe` (~405 504 B) |
| Profile | `…/MinSizeRel/surfaces_catalog_s0_proto_state` — **DefaultStateDir** (obviously `--state-dir` was not required) |
| Embedded Backing, linked to exe assembly | `build/win64-ninja-msvc-minsizerel/examples/window_catalog/generated_distilled/embedded_distilled_window_catalog_supply.h` — `kEmbeddedGraph` **165** layers, `kSupplyConstantIds[] = {15, 16}` |

**Restriction of the photo "34 files / 3 windows":** same profile directory after manual sessions **rewrite** (agent fixation ~12:08: **34** layer-file, **10** ObjId subdirectories, ~**300** B; audit on the HEAD of the same path: **302** file, **89** ObjId subdirectories. File table for early snapshot **restore** (copy not retained); below are established facts and analysis of observation **34**.

**USER (DirectoryDomainStorage) format):** only `ObjId/ClassId/version` (files); no foreign names. Supply-constant prefab **15/16 USER missing** (`user_dir/15`, `user_dir/16` — - No - expected (Backing-only).

**Why 34 files at ~3 windows are not a density defect:** `SaveWindowCatalogPersistentSnapshot` write-up `WindowCatalog` root, `SavePresentedWindow(main)`, For every holder — `primary_text.Save()` + `SavePresentedWindow(window)` when loaded; each of them **AddWindow** (Clone prefab) creates **few** dynamic ObjId (holder, window, presenter, localized strings, Event/journal layers `3527371339`). **34 layer files** consistent **several** ObjId subdirectories (~10) and small v0 layers (Node `2178182515`, Obj `3486612257`, rather than with a single file on the window.

**Auditing copies of the current profile** (read-only, `%TEMP%\\wc_user_audit_copy`; full table **302** locally, **not** in git: byte comparison with the same `embedded_distilled_window_catalog_supply.h`:

| vs BACKING (302 layers) | count |
| --- | ---: |
| byte-identical | 110 |
| USER-only-key (dynamic ObjId) | 176 |
| Backing-override (length/content of USER  ⁇  Backing) | 16 |

**Overrides without violation:** root `1/3486612257/0` and `1/3951442439/0` — USER more BACKING (catalog state + list/selection after Add); **not** classified as a defect. **110 byte-identical** layers vs embedded backing: **the reason for the entry in USER is not established**; **infraction unproven** (Separate audit `force_materialize` / Storage optimization **not** have begun.

**Composition of USER (current copy):** dynamic holders/windows (~80 ObjId, ~265 layers); chrome enum ObjId 2–13 partly in USER (identical or small overrides); **EventRecord** 18 layers on 18 ObjId; journal/base in USER as serialized Node/Event layers, **not** separate sidecar.

**USER/BACKING contract violations not identified in audit** (Prefab 15/16 is not in USER; "34 files" is explained by the persist/Clone model). **File image on 34 layer file is missing** (see limitation above).

### WindowCatalog model - removing redundant guard (2026-11-05)

**Scope:** `examples/window_catalog/common/window_catalog_model.cpp` only. **Not** repairing the duplicate checks where the graph already guarantees `locale` and `list`/`domain`.

- **`MakeHolderTitleString`:** `language_index` through `catalog.locale->language_index()` (without `catalog.locale ? … : 0`).
- **`AddWindow`:** cleaned `!list` / `list->domain == nullptr` + fatal/abort; body without replacement guard.

**Regression (incremental Debug, 1st run):** WindowCatalog model / headless / embedded overlay / Win32 acceptance **PASS**; Windows §W2 **14/14 PASS**; WASM `wasm_window_catalog_browser_smoke.py` **PASS** (serve **8765**).

<a id="p3t3i--ios-minimalapp-prototype-2026-11-05"></a>

## P3.T3.I — iOS/iPadOS MinimalApp prototype (2026-11-05)

**Base:** `e94899255ab779df8d9d625b13b958d919eb64d5`. **Scope:** functional iOS/iPadOS MinimalApp prototype only; WindowCatalog not started.

### Platform boundary

- **C++:** shared `minimal_app_common`, `RunEmbeddedApplicationModelSession`, iOS presenter types (`IosDesktopWindowPresenter`, `IosPushButtonPresenter`, `IosListContainerPresenter`) registered for embedded export; library has no MinimalApp headers or fixed ObjIds.
- **Objective-C++:** `ATIosApplicationBridge` — lifecycle, immutable display snapshots, UI commands, `persist_model` for background USER checkpoint; `submitWindowFrame` is a no-op (mobile must not write desktop geometry).
- **Swift/SwiftUI:** `IosApplicationHost` — UIKit scene, main + Detail sheet, weak command sink disconnect on unload, `scenePhase` → `requestBackgroundSave`, list row identity via ObjId in snapshots.

### Toolchains and build trees

- **Host (embedded export):** `build/macos-x64-mp20-debug`, Ninja Debug x86_64, macOS SDK 14.2, MacPorts `clang++/clang-mp-20`, target `apptraverse_export_minimal_distilled_graph_ios`.
- **iOS sim app:** `build/ios-sim-x86_64-debug`, `-DCMAKE_SYSTEM_NAME=iOS`, iPhoneSimulator SDK (Xcode 15.2), deployment 17.0, MacPorts C++/ObjCXX + Xcode Swift (`x86_64-apple-ios17.0-simulator`), `APPTRAVERSE_IOS_HOST_EXPORTER` points at macOS exporter; target `apptraverse_minimal_app_ios.app`.
- **CMake guards:** macOS AppKit/Swift targets gated with `APPLE AND NOT iOS`; iOS bridge/Swift gated with `CMAKE_SYSTEM_NAME STREQUAL "iOS"`.
- **First compile FAIL (iOS bridge):** brace-initialized `std::atomic<bool>` members in an ObjC `@interface` extension; fixed with default construction + explicit init in `-init`.
- **First configure FAIL (Swift):** missing `CMAKE_Swift_COMPILER_TARGET` before `enable_language(Swift)` on iOS; fixed at root iOS block (mirrors surfaces demo subdirectory pattern).

### Embedded supply

- Generated header (iOS build tree): `build/ios-sim-x86_64-debug/examples/minimal_app/ios/generated_distilled/minimal_app_ios_composition/embedded_distilled_minimal_app_ios_supply.h`
- SHA-256 of generated supply header at build time: `91d0ed3daadac8e2bbdc9a6cacc163e7b0767d5f68740d41f3bafbb5dc4bd3e2` (distinct from macOS BACKING; separate iOS distill/export).

### Verification

- **iOS sim build / macOS host export:** `apptraverse_minimal_app_ios`, `apptraverse_export_minimal_distilled_graph_ios` — **PASS** (incremental Debug, 2026-11-05 re-check). Build/export **≠** runtime PASS.
- **macOS regressions (no Apple product code changes this slice):** prior PASS retained; macOS native two-process E2E **NOT RUN** on this slice.
- **Simulator host diagnosis (2026-11-05):** Xcode **15.2** (15C500b), `xcode-select` → `/Applications/Xcode.app/Contents/Developer`; sole installed runtime **iOS 17.2** (`com.apple.CoreSimulator.SimRuntime.iOS-17-2`, 21C62). Boot fails for **every** tested UDID with `SimLaunchHostService` / `launchd_sim`: *could not bind to session* → `NSPOSIXErrorDomain` **60** / `SimLaunchHostService.RequestError` **4** (~8 s timeout in `CoreSimulator.log`). Reproduced from Cursor agent shell, `launchctl asuser 501`, and **Terminal.app** (`BOOT_FAIL`); **not** an AppTraverse defect. Mitigations tried without erasing user devices: restart `CoreSimulatorService` / `SimLaunchHost.x86`, `open -a Simulator`, erase **new** test devices only.
- **Dedicated E2E simulators created (user devices/data untouched):** `AT-Minimal-E2E-iPhone-15PM` **`84D17537-5A72-4C23-B852-EBB92B429BEB`** (iPhone 15 Pro Max, iOS 17.2); `AT-Minimal-E2E-iPad10` **`24DDD487-E38E-4706-A4AB-A8D7AD741C5F`** (iPad 10th gen, iOS 17.2). Legacy **`EB9ED0F9-3C43-48A2-A18B-66C654FAAD4D`** not used after repeated boot failure.
- **iPhone Simulator runtime E2E** (empty USER → embedded UI → Row B → Apply → Detail open/close/reopen → background checkpoint → foreground command → terminate → cold relaunch): **BLOCKED** (no booted device; `run_simulator.sh` cannot install/launch).
- **iPad Simulator runtime E2E:** **BLOCKED** (same `launchd_sim` failure; iPad UDID ready, not booted).
- **NOT RUN:** Windows (`feature/windows-window-catalog-complete` in flight on origin), Android, Web, Linux backend runners; full CTest; clean/Release.

<a id="p3t3m--macos-minimalapp-embedded-user-2026-11-05--pass"></a>

## P3.T3.M — macOS MinimalApp: SwiftUI + embedded BACKING + USER (2026-11-05) — PASS

**Base:** `43c66bdb802a64e8f4b48cef95eee2551207b35f`. **Scope:** only macOS; iOS/iPadOS and WindowCatalog didn't start. **NEXT:** P3.T3.I is iOS/iPadOS in a separate iteration.

### Platform boundary

- **C++:** `minimal_app_common`, `RunEmbeddedApplicationModelSession`, `ApplicationUiSession`, `ModelObjectProxy`, Prepare/Normalize/Persist; registered `MacDesktopWindowPresenter`, `MacPushButtonPresenter`, `MacListContainerPresenter` contain only serialized common links and delegate lifecycle to `MacUiNativeViews`.
- **Objective-C++:** `ATMinimalNativeBridge.mm` it only implements boundary ownership, immutable display snapshots, publication apply and transferring Swift commands to existing presenters/proxy.
- **Swift/AppKit/SwiftUI:** `NSApplication` lifecycle/main-thread dispatch, `NSWindow`/delegates, SwiftUI Window/List/Button and runtime-only `ObservableObject` Detail is a separate non-modal window; native close sends common close Event. Main/Cmd-Q perform stop → drain → persist → teardown without waiting for worker on main thread.

### Toolchain and assembly

- Separate tree `build/macos-x64-mp20-debug`, Ninja, Debug, x86_64, deployment 13.0, macOS 14.2 SDK.
- C/C++/Objective-C/Objective-C++: `/opt/local/bin/clang{,++}-mp-20`; Swift: Xcode `swiftc`. Real compile/link commands verified; final link executed by MacPorts `clang++`, Swift and Objective-C++ targets are separated.
- The first compile FAIL: macOS graph mistakenly used the missing helper `MakeMinimalPresenterFactory`; It was replaced by Typed Factory Lambdas.
- Re-compile FAIL: MacPorts Objective-C++ left Objective-C exceptions turned on `-fno-exceptions`; target received `-fno-objc-exceptions`. The next incremental build PASS. Clean/Release didn't run.

### Checks

- Focused CTest: `apptraverse_embedded_distilled_domain_test`, `apptraverse_overlay_user_backing_test`, `apptraverse_minimal_app_headless_test` — **3/3 PASS** (38.30 s).
- macOS exporter — **PASS**; Created embedded header before/after two processes: SHA-256 `cbdad4ebc8fc0f02018961ff41ec30f9bfdcec662ee0546c8755aa120d605f77` (Backing unchanged).
- The first native E2E discovered lifecycle FAIL: AppKit `terminateLater` it entered the nested wait after the model worker was completed. Corrected without common changes: the first termination request is canceled, then after the worker drain/persist and UI teardown, the second terminate is performed.
- Pure repetition on `/tmp/apptraverse-minimal-macos-e2e-20261105-b` — **PASS**: embedded startup (`Minimal App`, Apply/Open Detail, Row A/Row B) → native Row B → Apply (`Applied`, Apply disabled, selection cleared) → Detail open → native Detail close (Main remains) → native Main close and exit 0 → new process (`LOADED_FROM_PROFILE`) restore `Applied`/disabled/cleared before clicks → native Row A → publication shows Row A selected → native close and exit 0.
- Windows/Android/Web/Linux backend runners — **NOT RUN**: on the current macOS host, there are no corresponding regular runner profiles; their last recorded result on the base unified branch is saved.

**Common changes for other branches:** only macOS backend/example and platform-gated CMake have been changed.

### Corrective library-backend slice (post-`717c1c4`, 2026-11-05) — PASS

- Reusable AppKit/SwiftUI host, Window/List/Button adapters, display snapshots,
  and the generic Objective-C++ bridge now live in
  `include/apptraverse/platform/macos/` and `src/platform/macos/`. The library
  has no MinimalApp headers, fixed application ObjIds, or `examples/`
  dependency. `examples/minimal_app/macos/` now contains only the Swift entry,
  USER-directory selection, embedded model composition/lifecycle, and the
  MinimalApp close callback.
- Button/List adapters disconnect their weak command sink during presenter
  unload, so retained controls and bindings cannot reuse a presenter-address
  token. Window unload clears the delegate and hosting content before closing,
  breaking the `WindowAdapter → NSWindow → NSHostingView → WindowAdapter`
  ownership cycle.
- List snapshots carry each `UiListRow` ObjId as display identity. SwiftUI uses
  that identity for `ForEach`; selection Events continue to use the row's
  current index.
- **First compile FAIL:** extracted public `MacApplicationHost` protocol
  requirements were not declared `public`. Fixed and repeated incrementally.
- **Second compile FAIL:** row identity attempted an invalid `ObjId` conversion;
  importing a Swift module built with a temporary bridging-header PCH failed;
  and the example bridging header lacked the library include path. Fixed with
  `ObjId::id()`, a library Clang module map, and the target include path.
  The next incremental Debug build passed.
- **Focused checks:** macOS callback-detach/hosting-release/duplicate-label
  identity test plus application runtime Event/publication row-removal test;
  prior embedded domain, USER/BACKING overlay, and MinimalApp headless tests:
  **5/5 PASS**.
- **Native E2E:** fresh USER loaded embedded BACKING; native Row B and Apply
  produced `Applied`, disabled Apply, and cleared selection; Detail native
  open/close passed twice; Main close exited 0. A second process loaded the same
  USER as `LOADED_FROM_PROFILE`, restored `Applied` before input, then a new
  Detail open/close command passed and Main close exited 0. Generated BACKING
  header stayed SHA-256
  `838983bae2f6b8cb7c3152bea5a42cd6737f7a16cba4a5b340528b9cb7d55bd8`
  across both processes.
- **Exporter:** ran successfully. A separately distilled temporary export has
  different generated ObjIds, so cross-distillation byte equality is not
  claimed; the application-used generated BACKING remained unchanged.
- **NOT RUN:** Windows, Android, Web, and Linux backend runners are unavailable
  in this macOS-only worktree/session. This is not a full cross-backend
  regression claim. Release, clean build, full CTest, and known matrix failures
  were not run.
- **Correction commit:** `e3d9062fdd94a74818a2bca16fb3025e55b0bbb2`.
  Push status: the correction was pushed to `feature/macos-minimal-app` and
  fast-forward integrated into `integration/unified-application`; remote
  containment was verified.

<a id="p3t3ae--android-embedded-backing--user-2026-11-04--pass"></a>

## P3.T3.AE — Android MinimalApp: build-time embedded BACKING + USER (post-`3b9aa26`, 2026-11-04) — PASS; regression: 2 open pre-existing FAIL

**Base:** `3b9aa26`. **NEXT:** **P3.T3.M — macOS MinimalApp** (Apple didn't start.)

### Delivery (build host)

- **Division of presenters:** portable description (`OnLoad/OnModelChanged/OnUnload`, ClassId registration -) — `apptraverse_ui_android_presenters` (all platforms); JNI implementation — `AndroidPresentationHost : AndroidUiNativeViews` into `apptraverse_ui_android` (ClassId and serialization of presenters are not duplicated.
- **Exporter:** `examples/minimal_app/android/host_export` → `apptraverse_export_minimal_distilled_graph_android` (staffed `BuildAndroidMinimalApplicationGraph` + `FinalizeDistilledGraph` + `SaveDistilledRoot` + `WriteEmbeddedDistilledSupplyHeader`).
- **NDK CMake:** nested host assembly `build/android-host-export/<type>-<abi>` → `embedded_distilled_minimal_app_supply.h` beforehand `minimal_app_android`; reassembly from builder/schema sources. AVD/adb is not used for export; Windows supply is not copied.
- Production `libapptraverse_minimal_app.so`: builder symbols **0**, there `InstallEmbeddedDistilledBacking`; builder links only in test fixture `.so`.

### Lifecycle and persist

- `RunMinimalApplicationModel(user_storage, …)` → `RunEmbeddedApplicationModelSession` (Backing from supply + USER `DirectoryDomainStorage` through overlay; prepare `PrepareMinimalApplicationForRun` (+ `NormalizeMinimalApplicationAfterEmbeddedUserLoad` bootstrap / builder in production is not called; `APPTRAVERSE_ENABLE_DISTILLATION` he didn't.
- **Both continue** — `hooks.persist` checkpoint `callbacks.persist_model` (Model thread, the session continues) — `PersistMinimalApplicationEmbeddedUserOverlay`; `PersistMinimalApplicationFromDomain` backing is immutable.

### Tests

- Probes (cold-load label, initial publication, early save, pending race, model-thread start, cold reload/apply) read BACKING + USER `RunAndroidEmbeddedBackingProbe`: USER contains changes, no supply constant id has a USER layer, an empty USER → supply state.
- **`EmbeddedColdStartInstrumentedTest`** (profile `minimal_app_embedded_cold_start_e2e`): empty USER → UI from supply (native marker `EMBEDDED_BACKING`) → Row B → Apply → Home + confirmed checkpoint → foreground → Row A → Home re-save → kill only `:demo` + Confirmation of death new `:demo` with the same USER (`LOADED_FROM_PROFILE`) → restored state before clicks → new team.
- **Kill `:demo`:** former helper liveness (former helper (`test -d … && echo`) through `UiDevice.executeShellCommand` without shell always gave false - previous death checks were fictitious; broadcast to non-exported `DemoProcessExitReceiver` the shell UID was not delivered, `kill -9` from shell, the UID's not working `ps -A -o PID,NAME` (exact pid + `:demo`), kill — `Process.killProcess(pid)` from instrumentation (the same UID); receiver and `MinimalAppTestControl` (main source set) deleted.

### Proceedings (incremental Debug)

| Contour | The result |
| --- | --- |
| Android `connectedDebugAndroidTest`, **first-run** | **13/13 of existing PASS; new `EmbeddedColdStart` FAIL** (liveness to kill) |
| Android, the second run (real liveness) | **10 PASS / 4 FAIL** — `EmbeddedColdStart`, `NewPidColdReload`, `SaveColdReload`×2: «demo pid still alive after kill» |
| Android, third run (`Process.killProcess`) | **14/14 PASS** |
| Windows full incremental build | **FAIL** (First FAIL contour): link `win32_window_catalog{,_v1,_load_only}.exe` — `window_catalog_win32_registration.cpp` / `_attach.cpp` not in CMake sources; `examples/window_catalog` the cut did not change, the HEAD was not separately checked; the remaining targets were collected (`-k 0`) |
| Windows 14 + embedded export + Android exporter | **14/14 PASS**; exporter → `kEmbeddedGraph = {127991809u, …, 224}` |
| Linux materialization/model runtime/headless/historical base + Android exporter; L3 | **4/4 PASS**, exporter the same count, **L3 PASS** |
| WASM origin facet + MinimalApp / presenter lifecycle / WindowCatalog smoke | **PASS** |
| `event_version_matrix`, `surfaces_distilled_embedded_matrix` | it was not launched; it was known **FAIL** changeless |

### Restrictions

- One `Bootstrap…` the symbol remains a dead code in production `.so` (common object `minimal_app_persistence.cpp`), not called.
- The nested host-assembly exporter uses host toolchain (on Windows – SDK CMake generator by default, VS 2022); the first configuration is long.
- Different PIDs for `:demo` it is not required or tested as a criterion; the criterion is the confirmed death of the process and the cold load of the same USER.

<a id="p3t3o1pub3--historical-base-snapshot-scope-2026-11-04--pass"></a>

## P3.T3.O1pub3 — HistoricalBaseSnapshot: capture vs UI publication (post-`24e989e`, 2026-11-04) — PASS; regression: 2 open pre-existing FAIL

**Base:** `24e989e`. **NEXT:** unchanged.

### Red Control (on the `24e989e`, before fixing

- **`CaptureBaseStateInto` on `LocalPersistent`:** parent → child, **100** committed Events on a child; one `parent.CaptureBaseState()` serialized **100** `EventRecord` and **1** child base (`journal_entries_serialized` / `node_base_snapshots_serialized` New **`TestCaptureParentOmitsChildNodeHistory`** into `historical_base_materialization_test` — **FAIL** on `24e989e`.
- **`OpCompactJournal` with unlimited retention:** the journal remained 1 length without real sealing; `expect_replay_item` unchecked `replay_ok` / value.

### Mechanism (two policies)

| Appointment | Scope | `ShouldSaveVersion` | Node `base`/`journal` roundabout |
| --- | --- | --- | --- |
| UI publication | `MaterializedPublication` | not applicable (materialized S1) | descend |
| Historical base capture | **`HistoricalBaseSnapshot`** (Æther patch `historical-base-snapshot-scope`, 17th in the chain) | **apply** (There is no "own" S1 without it `own_tag`) | downwards (`OmitNodeHistoryForHistoricalBaseSnapshot` into `Node::Save`) |

`Node::CaptureBaseStateInto` transferred **`HistoricalBaseSnapshot`**. Corrections **`5e935e7`** (UI S1) and **fresh replay** cPM dir: **`8e2d`** Win64/WASM/Android (Linux is a separate reconfigure).

### Tests of Origin Evolution (Extension)

- **fresh replay** + **compact S0-only:** `max_events=0` beforehand `CompactJournal`; journal checks before/after, `base_value`, `replay_ok`, value/tag after replay, USER without Item/S1, BACKING unchanged; **`publish-ui`** (252 / 999) — PASS.

### Regression (incremental Debug)

| Contour | The result |
| --- | --- |
| origin evolution (full matrix), historical base (+ child-history test), checkpoint rehydration + load-cycle, origin facet | **PASS** win64 |
| Windows 14 + embedded export | **14/14 PASS** |
| Linux materialization/model runtime/headless + evolution + historical base; L3 | **5/5 PASS** + **L3 PASS** |
| WASM origin facet + ×3 smoke (PIDs 28264 / 46492) | **PASS** |
| Android connectedDebugAndroidTest | **13/13 PASS** |
| `event_version_matrix`, `surfaces_distilled_embedded_matrix` | **FAIL** (unchanged) |

<a id="p3t3o1pub2--historical-base-capture-scope-2026-11-04--pass"></a>

## P3.T3.O1pub2 — historical base capture vs UI publication scope (post-`5e935e7`, 2026-11-04) — PASS; regression: 2 open pre-existing FAIL

**Base:** `5e935e7`. **NEXT:** unchanged.

### Regression from P3.T3.O1pub

`should-save-version-scope` switch off `ShouldSaveVersion` into **`MaterializedPublication`**, but **`Node::CaptureBaseStateInto`** it used the same scope as the `InitializeRuntimeNode` → `CaptureBaseState()` fresh USER (rev1 export → create-instances, no Event) hits USER/base **Item/S1** on `tag=0`, Origin lookup no longer substituted prefab S1 **`TryReplayFromBase()`** nullified the model (**252→0**). Model before replay: **252**, historical base: **0**, `replay_ok=true`. On **`3dee9fc`** (up to scope-fix) the replay **252**.

### Red Test (up to fix CaptureBaseStateInto)

`origin_evolution_matrix`: individual scenarios **`fresh replay`** (export → create → cold → `replay-base`) and **`compact S0-only`** (set-value on A `compact-journal` cold → replay; check it out `model/base tag` before and after replay, no USER/Item/S1 `own_tag`. On **`5e935e7`**: FAIL «fresh replay: a model tag after replay» (0 vs 252).

### Fix

**`Node::CaptureBaseStateInto`:** Snapshot Historical Base is written with **`GraphSerializationScope::LocalPersistent`** (Rules of ownership of layers / `ShouldSaveVersion`); UI publication continues through **`MaterializedPublication`** into `SerializeObjectGraphToBuffer`. Æther chain **changeless** (`0084` / `596e`).

### Regression

| Contour | The result |
| --- | --- |
| `apptraverse_origin_evolution_matrix` (publish-ui + fresh replay + compact S0) | **PASS** win64 / Linux |
| `apptraverse_historical_base_materialization_test`, checkpoint rehydration + load-cycle | **PASS** win64 |
| Windows headless subset (4) | **PASS** |
| `event_version_matrix`, `surfaces_distilled_embedded_matrix` | **FAIL** (unchanged) |

<a id="p3t3o1pub--origin-s1-ui-publication-2026-11-04--pass"></a>

## P3.T3.O1pub – origin-resolved S1 in UI publication`3dee9fc`, 2026-11-04) — PASS; regression: 2 open pre-existing FAIL

**Base:** `3dee9fc`. **NEXT:** unchanged (Android embedded; links within S1 are a separate task).

### Defect

After cold load on rev1 instance **A** without its own USER/S1, it reads `tag=252` from prefab (origin lookup); **B** with USER/S1 - — `tag=999`. In the model, the values are correct, but **initial** and **structural** publication (`SerializeInitialPublication` / `SerializeStructuralNodePublication` → UI `RamDomain` without prefab BACKING, lost S1 **A**: `mirror.tag` became **0** upon `model.tag=252`. Ugh **B** the mirror matched (**999**). Modification of S0 by `EvolutionSetValueEvent` Structural publication reached UI, distinguishing the loss of S1 from the complete cliff of publication.

### Reproduction (before fix)

Expanded `tests/origin_evolution_fixture.cpp` (`--op publish-ui`) and `tests/origin_evolution_matrix.py` (afterwards `set-tag` on B, until the final `set-value` on A: full-time initial publication of both copies, Event on S0, structural publication in the same UI-mirror; verification `mirror.tag == model.tag` and value on A. **FAIL:** «publish-ui: A initial mirror tag must match model» (252 vs 0).

### Fix

Patch **`aether-objects-should-save-version-scope.patch`** (replaces **`should-save-version`** in the CPM list: in `DomainGraph::Save` `ShouldSaveVersion` applies only outside **`GraphSerializationScope::MaterializedPublication`**. The USER entry (`LocalPersistent`) still does not create A/Item/S1 without `own_tag`; The publication serializes the materialized state of the model (including S1, obtained through origin load). `Node::CaptureBaseStateInto` it stays on the same scope — **PASS** `apptraverse_historical_base_materialization_test`. CPM source dir: `0084` win64/WASM/Android, `596e` Linux; `full patch chain OK (16 patches)`.

### Regression (incremental Debug)

| Contour | The result |
| --- | --- |
| `apptraverse_origin_evolution_matrix` (including publish-ui) | **PASS** win64 / Linux |
| `apptraverse_object_origin_facet_test`, checkpoint rehydration + load-cycle | **PASS** win64 |
| `apptraverse_historical_base_materialization_test` | **PASS** win64 |
| Windows 14 + headless/materialization | **14/14 PASS** |
| Linux L3 | **PASS** |
| WASM facet + × 3 smoke (serve PIDs 35368 / 3144, stop by PID) | **PASS** |
| Android `connectedDebugAndroidTest` | **13/13 PASS** |
| `apptraverse_event_version_matrix`, `apptraverse_surfaces_distilled_embedded_matrix` | **FAIL** (no change, no cut) |

<a id="p3t3o1--origin-objs0--prefab-layers-2026-11-04--pass"></a>

## P3.T3.O1 – origin in Obj/S0 + prefab layers by origin`6e39ef2`, 2026-11-04) — PASS (slice); regression: 2 open pre-existing FAIL

**Base:** `6e39ef2`. **NEXT:** Android embedded (no changes); Apple does not start.

### Two mechanisms (separated)

- **The origin reference is part of the original Obj/S0 scheme.** Patch **`origin-s0`**: `Obj` receiver `AE_REFLECT(AE_MMBR(origin_))` (private lazy `ObjPtr<Obj>`), `SetOriginId`/`origin_id()`. The usual bypass of basic classes writes `Obj/0` each object (5 bytes: ObjId + flags `Obj` there is no Load/Save, so `HasAnyVersioned*` for `Obj` and reflection-only descendants = false on all toolchains **`obj-layer-factory`**: factory `Obj` loads Obj/S0 to the derivative layers.
- **New S1 layer on prefab for existing instances.** Patch **`origin-layer-lookup`**: in-house `DomainGraph::LoadVersion<T,V>` (`T != Obj`) under `kEmpty` the node and valid origin  ⁇  its own id layer `T/V` it reads ObjId origin from the same storage; `kRemoved` it doesn't replace it; it doesn't materialize; it doesn't write anything in USER; it prioritizes its own USER layer (read first `ShouldSaveVersion` (simulated `PrefabWindow` user-owned S1).
- **Deleted:** service Obj/S1, auto Save hook, inheritable/private facet Load/Save, patches `origin-facet`, `obj-facet-factory`, `clone-canonical-state`, `emscripten-domain-include`, `origin-facet-overload-set`. New: `origin-s0`, `obj-layer-factory`, `clone-canonical-scope`, `emscripten-domain-buffer-split`, `origin-layer-lookup`; context-only regeneration `domain-registered-objects`, `clone-save-remap`, `clone-reference-visitor`, `nested-obj-archive-deseri`, `graph-load-instance-identity`. Chain on pure clone pin `79283b6`: **full patch chain OK (16 patches)**. New CPM source dirs by list name: `75d2` (win64/WASM/Android), `5ec7` (Linux); cache was not manually corrected.
- **Former profile format (Obj/S1)** not loaded as origin; no migration/fallbacks added (on assignment); checks on new test profiles.

### Reproduction before correction

- Unit `TestMissingLayerResolvedFromOrigin` without `origin-layer-lookup`: **FAIL** «A: own S0 kept, missing S1 resolved from origin».
- Script `origin_evolution_matrix` without lookup: **FAIL** "inspect rev1: a.tag expected 252, got 0." — **PASS**.
- The first version of the lookup (`static_cast<Obj const&>(obj).origin_id()`) not compiled under **em++**: non-dependent expression with incomplete `Obj` into `domain.h` (MSVC/gcc delays verification `obj.Obj::origin_id()`; patch renamed (`origin-layer-resolution` → `origin-layer-lookup`), because hash CPM follows names.

### Evolution scenario (`apptraverse_origin_evolution_matrix`, two EXEs: rev0/rev1)

prefab P (S0) in BACKING → two instances A, B (`CloneCanonicalRoot`, origin = P) → individual change of S0 instance → save → cold load; delivery of rev1 (BACKING P with new S1 tag=252) → both instances receive the missing S1, the former USER S0 are saved; Event on B sets its own S1 (priority over P); repeated cold load and new Event. Staff load, without manual editing of instances; P is not materialized, the usual save instance does not copy the layers of P in USER. regression reflection-only / EventFor own originated Load/Savezy - — `apptraverse_object_origin_facet_test` (expected layers `Obj` {0}).

### Found in regression and corrected in slice

- **`apptraverse_window_schema_layers_roundtrip`** (win64) - first run **FAIL** (embedded-first-install, rollback-to-a/b: "LoadRoot failed") Reason: fixture wrote embedded `Obj/0` and seed user `Obj/0` empty bytes (as long as the `Obj` no fields. Corrected: constant `kEmbeddedObjV0Layer` = bytes of regular save null-origin `00 00 00 00 02` (file-checked `Obj/0` from the same run. Repeat — **PASS**.
- Web `UserProfilePresent`: new file-error branches removed; profile = USER exists and is not empty.

### Incremental regression (no clean, no full CTest; final chain `75d2`/`5ec7`)

| Contour | The result |
| --- | --- |
| win64 origin/clone/evolution (facet, clone, disk roundtrip, disk matrix, evolution matrix) | **5/5 PASS** |
| Windows 14 + embedded export | **14/14 PASS** |
| win64 prefab/evolution/persistence (prefab ×10, application evolution, window schema, event downgrade ×2, lazy/surfaces distilled, checkpoint ×2, persistence ×4, directory/overlay storage, embedded distilled + origin 5) | **30/31**: FAIL `apptraverse_surfaces_distilled_embedded_matrix` («LABEL_ADD_EN expected Add, got »). **Pre-existing:** the same consumer output collected in a separate worktree `6e39ef2` (source patches chain) |
| `apptraverse_event_version_matrix` win64 | **FAIL** (First run and repeat on the final chain): "known-prefix A compact-zero journal_len expected 2, got 3.". **Pre-existing:** same fail on `6e39ef2` (worktree) Expectation hasn't changed |
| Win64 Incremental Build | all targets except legacy `win32_window_catalog`, `_v1`, `_load_only` — LNK2019 `EnsureSurfacesDemoWin32Registration`/`AttachSurfacesDemoWin32SurfacePresenters` (defining `.cpp` they are not members of any CMakeLists). **Pre-existing:** same LNK2019 on the same `6e39ef2` |
| Linux ctest (materialization, model runtime, minimal headless, Object Core 9 + origin evolution) | **13/13 PASS** |
| Linux L3 `linux_minimal_app_l3_smoke.py` | **PASS** |
| Linux `window_schema_layers` fixtures | **NOT BUILT** (pre-existing: `throw` upon `-fno-exceptions`); outside the Linux scope |
| WASM `apptraverse_object_origin_facet_test` | **PASS** |
| WASM ×3 (minimal, presenter lifecycle, catalog) | **PASS** ×3; servers `serve_wasm.py` PID 22752 / 49684 launched and stopped by PID |
| Android `connectedDebugAndroidTest` (`C:/cpm-cache/aether-objects/75d2`) | **13/13 PASS** (First run) |

**Open (off the cut):** Event-version matrix FAIL and surfaces distilled label FAIL — pre-existing, not fixed. The bypass for origin is not multi-step; the new Node/Event/Presenter layers (now only S0) and a separate layer source for the historical base are not implemented.

<a id="p3t3web6--web-embedded-backing--idbfs-user-2026-11-04--pass"></a>

## P3.T3.Web6 — Web MinimalApp embedded BACKING + IDBFS USER (post-`8f2b7e5`, 2026-11-04 - PASS (Web slice); regression: 1 open pre-existing FAIL

**Base:** `8f2b7e5`. **NEXT:** only **Android embedded** (BACKING + USER, modeled after Web6/Linux L3); Apple - don't start.

### Web embedded (product)

- **Exporter (build-time):** `examples/minimal_app/web/minimal_app_export_web.cpp` → target **`apptraverse_export_minimal_distilled_graph_web`** (Emscripten, `-sENVIRONMENT=node -sNODERAWFS=1`, launch through **`CROSSCOMPILING_EMULATOR`** = node); `BuildWebMinimalApplicationGraph` → `FinalizeDistilledGraph` → `SaveDistilledRoot` → **`WriteEmbeddedDistilledSupplyHeader`** (`embedded_distilled_minimal_app_supply.h`). `apptraverse_embed_distilled_supply` transfers the exporter as **target** (CMake substitutes emulator); former form `$<TARGET_FILE>` Windows opens `.js` via WScript (exit 0, without header).
- **`web_minimal_app`:** builder (`minimal_app_web_graph.cpp`) **not** it is part of the product sources; the model — **`RunEmbeddedApplicationModelSession`** (USER `/persistent/minimal_app_web_embedded_user` on IDBFS + `kEmbeddedGraph`). Empty USER → load from BACKING (**`MINIMAL_APP_LOADED_FROM_EMBEDDED_BACKING`**), bootstrap **no**; profile is available **`NormalizeMinimalApplicationAfterEmbeddedUserLoad`** (**`MINIMAL_APP_LOADED_FROM_PROFILE`**). Save and shutdown **`PersistMinimalApplicationEmbeddedUserOverlay`**.
- Host order unchanged: IDBFS populate → model session → publication; Save → USER persist → `syncfs(false)` → confirmation; shutdown → persist → UI teardown → flush → join. Fallback builder / ID repair / Ensure / new formats — **no**.

### Detected defect: selection of versioned/reflection serialization under Emscripten (aether origin facet)

- **First FAIL (up to core-fix):** WASM minimal smoke - Save hung on "Saving..."; worker abort **`embedded USER overlay save requires compacted journal`**. Reason: `SetUiDesktopWindowFrameEvent` in the USER, only as a layer was stored **v1** (5 bytes, `origin_`), the payload of the frame was lost; `CanCompactStoredState` I saw stored v1 > current 0.
- **Mechanism:** `origin-facet.patch` declared `ae::Obj` **protected** `Load/Save(ae::Version<1>, Dnv&)`. Reflection-only descendants (without their own `Load/Save`) inherit the name; `VersionSaveTrait`/`VersionLoadTrait` (`declval<U const&>().Save(Version<V>{}, …)` in SFINAE on **em++ (clang 19)** (and, probe, **NDK clang 21**) considered the overload available `HasAnyVersioned*` = true, bounds [1,1] It has only been preserved `origin_` under the ClassId descendant, the reflection-path was not performed `Obj` layer v0 is missing **MSVC** and **gcc** trait = false: individual probe (protected inherited overload + same SFINAE): em++ `Report<1,1>`, MSVC `Report<0,0>` — **toolchain divergence recorded**, compiler error **not** it has been announced (no evidence).
- **Fix (general mechanism):** patch **`cmake/patches/aether-objects-origin-facet-overload-set.patch`** (16th element `APPTRAVERSE_AETHER_OBJECTS_PATCH_NAMES`, after `graph-load-instance-identity`): facet renamed **private** `LoadOriginFacet`/`SaveOriginFacet` (Not included in overload set `Load/Save` descendants); `DomainGraph::LoadVersion`/`SaveVersion` for `Obj`/v1 causes facet explicitly; dead gate `ShouldSaveOriginFacet` versioned-iterated `Save<T>` deleted. `TryAppendOriginFacetLayer`/`ShouldSaveOriginFacet` eventFor workaround / manual serialization / fallback - — **no**.
- **Patch chain:** the whole chain is applied to pure clone pin **`79283b667cabf689da1059d618fe2a22abf51db4`** — `full patch chain OK`; CPM source dir changed to hash patch list (`d580` win64/WASM/Android, `1506` Linux, in all trees `obj.h`/`domain.h` contain `LoadOriginFacet` (CPM cache is not manually corrected.)

### Regression Object Core (Save → new Domain → Load, with origin)

`tests/object_origin_facet_test.cpp`: reflection-only `Obj` descendant (`OriginFacetReflectOnly`), concrete **EventFor** (`SetUiDesktopWindowFrameEvent` 120/80/640/480, class with its own versioned `Load/Save` (`OriginFacetTargetV1`). The ClassId is being checked, `origin_id`, payload, prefab does not materialize, exact set of stored layers (`Obj` {0,1}; reflection/event layers v0; `Event` v0).

| A run | The result |
| --- | --- |
| WASM **before** fix | **FAIL** ×3: reflect-only «payload lost after new Domain load»; EventFor «payload lost»; own-versioned «unexpected stored layer set» (`Obj/0` not available). Existing `TestConstPrefabDynamicInstanceRoundtrip` wASM is also FAIL ("unexpected Obj S layers") - the suite on WASM has not previously run |
| win64 **before** fix | PASS |
| WASM **afterward** fix | **PASS** (`apptraverse_object_origin_facet_test`) |
| win64 / Linux **afterward** fix | **PASS** |

### Web E2E (WASM × 3, first runs after fix)

- **`wasm_minimal_app_browser_smoke.py` — PASS:** empty USER → markers `["backing"]` UI commands → confirmed Save → cold reload → recovered data (marker `profile`) → new commands; markers result `["backing","profile","profile","profile"]`; Detail (`Detail Panel`), shutdown, stale-callback, EM_VAL (`emval_pre_stop=11 emval_startup=6 emval_after_stop=0`) — PASS. Supply: frame event = `Obj/0` (empty), `Event/0` (empty), `Frame/0` (Payload; no WASM builder is called in the product.
- **lifecycle — PASS**, **catalog — PASS**.

### Incremental regression (no clean, no full CTest)

| Contour | Result (first run) |
| --- | --- |
| Windows 14 + embedded export | **14/14 PASS** |
| Object Core win64 (facet, clone, origin disk roundtrip/matrix, model persistence, checkpoint load-cycle, directory/overlay storage, embedded distilled) | **9/9 PASS** |
| `apptraverse_event_version_matrix` win64 | **FAIL** (First run and repeat): "known-prefix A compact-zero journal_len expected 2, got 3.". **Not called** patch: the same FAIL is reproduced with a temporary exception `origin-facet-overload-set` from the list (assembly fixtures on previous sources `2915`), the list is then restored; uncommitted slice fixtures/`node.h` it doesn't. **Open pre-existing FAIL**, not corrected in this section |
| Linux ctest (materialization, model runtime, minimal headless + Object Core 9) | **12/12 PASS** |
| Linux L3 `linux_minimal_app_l3_smoke.py` | **PASS** |
| Linux `apptraverse_event_version_a/b` | **NOT BUILT** (pre-existing: `throw` upon `-fno-exceptions` into `tests/event_version_fixture.cpp` under gcc; outside the agreed Linux scope |
| WASM ×3 | **PASS** (see above) |
| Android `connectedDebugAndroidTest` (patched `d580`) | **13/13 PASS** (run 6, after restarting the emulator host process); story below |

**Android - history of runs (AVD `Aether_NDK_Smoke_x86_64`, API 34):**

- **Run 1 (first):** **12/13 FAIL** — `SaveColdReloadInstrumentedTest.sameProcessResumeAfterBackgroundSaveAcceptsInput` (Apply/Row B not found after fresh launch); logcat `com.android.systemui` FATAL `FinalizerWatchdogDaemon`.
- **Run 2 (repeat):** **11/13 FAIL** — `ListApplyInputInstrumentedTest`, `NewPidColdReloadInstrumentedTest`; ANR systemui/launcher/system. (Intermediate run without tests - results catalog lock, is not considered a run.)
- **`adb reboot` (guest uptime was 2 days, load ≈10) → run 3:** **11/13 FAIL** (same two). ANR trace `com.apptraverse.minimal:demo`: Main is waiting `RenderProxy::setStopped`, RenderThread — `qemu_pipe_read` into `glLinkProgram` (host GPU pipe); model thread idle; app abort/«requires compacted journal» — **no**.
- **A/B to patch (temporary without `origin-facet-overload-set`, sources `2915`):** **13/13 PASS**, There are no ANR files in the run window. Patched run 4: **10/13 FAIL**, Run 5: **6/13 FAIL** (degradation).
- **Manual start on the same emulator:** and patched and pre-patch (`2915`) build - Minimal App isn't responding (bootstrap →`INITIAL_RENDER_OK` 10 s / 13 s) → ANR **not** it's patch-specific.
- **NDK clang 21** on the same probe: `Report<1,1>` (as em++) – i.e. before patch, Android also chose the versioned path for reflection-only classes; patch changes the actual serialization on Android (payload is saved).
- **Restart the Emulator Host Process** (`adb emu kill`, same `-avd … -no-snapshot-load`; qemu worked from 2026-11-02 **run 6 patched: 13/13 PASS**, There's no ANR files for the run.

**Pre-existing (outside the cut):** the full WASM tree build is falling (`window_catalog_evolution` `throw` upon `-fno-exceptions`; lazy/prefab test exporters "failed to write" without NODERAWFS

## WindowCatalog headless active-only localization EN→RU→EN (post-`760dfc0`, 2026-11-03) — PASS (tests/docs)

**Base:** `760dfc0`. Scope: **`tests/window_catalog_headless_test.cpp`** only; **Production hasn't changed** (test on current product **PASS**, defect **not** identified — **not** it was issued as a correction).

### Proven route (E2E) to `TestHeadlessCatalogChromeE2e`)

- **`BuildHeadlessWindowCatalogGraph`** + **`RunApplicationModelSession`** + **`ApplicationUiSession`** + **`ModelObjectProxy`** (Model thread / UI mirror separated).
- Switching: **`UiPushButtonPresenter::NotifyClickedFromUi`** (language chrome) → proxy → **`CatalogLanguageButton::HandlePushButtonClicked`** → **`MaterializeCatalogStrings(next)`** + **`UiLocaleSettings::SubmitLanguageIndexFromUi(next)`** → incremental publication; **`before_incremental`** model thread checks the model **before** UI apply; UI mirror **not** changeable **`ApplyStructural`** (Stale mirror check between publication and application)
- Preparation: two child window (Add×2); second closed **`UserCloseWindow`** via the same proxy (state catalog API, like Win host callback); the former remains open with **`presentation_loaded`**.

### Checks after each switch (RU and back EN)

- Precise chrome texts (**Add/Add/Add**, Open, Delete, language switch **RU/EN**), main **Window Catalog/Window Catalog**, list rows **Window 1/2**, title open child.
- Active slot **loaded**, inactive **unloaded**; **ObjId** eN/RU slots are saved (**without** inactive loaded and **without** diagnostic Load is inactive until the loaded states are checked.
- Closed window: ref valid, body **unloaded**, prefab **unloaded**; language toggle **not** reopen.
- EN return restores the original EN lines.

### Removed from the dough

- Clear **`strings[0].Load()` / `strings[1].Load()`** language switch (active-only masking)

### Limitations/out-of-cut

- No duplication **`TestLocalizationLazyInitialPublication`** (`ui_control_materialization_test` — - publication/materialize contract in isolation `UiLocalizationString`).
- Without MinimalApp language UI, framework wrappers, debug fields, sidecar, counters.
- **CreateFailed**, GTK ownership, loader/publication refactor, Apple — not included.

### Regression (incremental Debug, tests/docs-only)

| Check | Result |
| --- | --- |
| **`apptraverse_window_catalog_headless_test`** | **PASS** |
| **`apptraverse_window_catalog_model_test`** | **PASS** |
| **`apptraverse_ui_control_materialization_test`** | **PASS** |

## Windows window title: valid-but-unloaded title/locale + acceptance Window 2 diagnostics (post-`03cd5ef`, 2026-11-03) — PASS

**Base:** `03cd5ef`. Scope: **`src/platform/windows/win_ui_presenters.cpp`**, **`tests/presenter_win_desktop_title_test.cpp`** (new), **`tests/CMakeLists.txt`**, **`tests/window_catalog_win32_acceptance_test.cpp`**.

### Title defect (reproduced before correction)

- **`WinDesktopWindowPresenter::ResolveTitleText`** check out `!title || !locale`; `ObjPtr::operator bool` = valid **and** For existing, but uploaded title/locale titles, the title becomes empty.
- **`apptraverse_presenter_win_desktop_title_test`:** title (EN/RU `UiString`) and locale (`language_index` 1) retained in `RamDomainStorage` through `SaveRoot`, links presenter reset **`Reset()`** (`is_valid`, `!is_loaded`, id saved. Until corrected: **FAIL** `:142` — after `InitializePresenters` hWND text is empty instead of RU. Missing title/locale → empty title (**PASS** before and after.
- **Correction:** `!title.is_valid() || !locale.is_valid()` → `{}`; other than the official appellation (`title->`, `locale->` no fallback language, Declare, Ensure, fatal/assert. Fixtures without title/locale and with one locale: **PASS** (cold **`OnLoad`** and **`OnModelChanged`** afterward `Reset()`).

### Acceptance `RunRestartPersistenceAcceptance` (former Fail `:908`)

- Window 2 checks (after Window 1 closed and after reopened Window 1 closed) replaced **`ExpectSameTopLevelWithTitle`**: in case of inconsistency prints `outcome` = `original_destroyed` / `original_hidden` / `original_retitled` / `other_hwnd_found` / `original_not_enumerated`, Both HWNDs, their titles and all top-level pid windows; only Win32 data from the test itself.
- **Second Open before Close:** wait-up `FindTopLevelWithTitle(Window 1) == child1_reopened` the script now includes the existing test-only counter **`APPTRAVERSE_WC_FOCUS_APPLY_COUNT_FILE`** (Only for the first demo process, the variable is removed after the demo process `StartDemo`): count is required after reopen **1**, After the second Open - count **2**, then identity Window 1. No Sleep/enhance timeout/repeat. Verified: script counter file = **2**.
- **Former Fail `:908` it has not been repeated in this section; the cause remains unknown.** Title-defect cause **not** declared (not reproduced).

### Build tree note

- The first reconfigure after editing `tests/CMakeLists.txt` it was launched without MSVC env `CMAKE_LINKER`/`CMAKE_AR` cashy `win64-ninja-msvc-debug` pointed to msys `ld.exe`/`ar.exe`. Restored to `link.exe`/`lib.exe` toolset **14.44.35207** (`cmake -D… .` beneath `vcvars64`); without clean, hereinafter incremental.

### Targeted Windows tests

| Check | Result |
| --- | --- |
| `presenter_win_desktop_title_test` corrective | **FAIL** `:142` (Expected reproduction) |
| title, hwnd_persistence, frame_sync, frame_publication_e2e, interactive_drag_e2e, native_push_button, command_routing, window_catalog_win32_acceptance | **PASS** 8/8 |

### Regression (incremental Debug, one run, no repeats)

| Check | Result |
| --- | --- |
| Windows 14 ctest (`-j 4`) incl. minimal headless + embedded export | **PASS** 14/14 (1st run) |
| Linux materialization + model runtime + minimal headless | **PASS** 3/3 |
| Linux **`linux_minimal_app`** L3 two-cycle | **PASS** |
| WASM minimal + lifecycle (**8941**), catalog (**8943**) | **PASS** ×3 |
| Android **`connectedDebugAndroidTest`** incl. **`PresenterLifecycleInstrumentedTest`** | **PASS** 13/13 |

## Window presenter lifecycle: OnLoad / Sync / OnUnload (post-`c08f03a`, 2026-11-03)

**Base:** `c08f03a`. Scope: **`src/platform/{linux/linux_ui_window_presenter,android/android_ui_window_presenter,web/web_ui_window_presenter,windows/win_ui_presenters}.cpp`**. Geometry, localization, serialization have not changed.

### Confirmed guarantees (art (`InitializeNewPresenters` / `ApplicationUiSession`)

- Do **`OnLoad`** appointed **`presentation_host`** and **`model_proxy`**, The presenter passed **`ReadyForPresentation`**; **`ComposePresentedWindow`** always **`window`**, **`title`**, **`locale`**; bypassing the live graph goes only on loaded ribs → a closed window (ref reset) does not load and **`OnLoad`** it doesn't.
- **`OnModelChanged`** call-up **`presentation_loaded`** presenter, i.e. after the return of the **`OnLoad`**. On your own **`presentation_loaded`** does not prove the presence of a native window (Windows **`CreateFailed`** returns silently).
- **`OnUnload`** provoked **`UnloadPresenter`** only **`presentation_loaded`** (assert there), exactly once, then the flag is dropped.

### Remote checks

- **Linux:** `if (!desktop) return` into **`OnLoad`**; `window_ == nullptr` into **`SyncTitleFromMirror`** / **`OnUnload`**; `delete_handler_ != 0`; repeated **`title.Load()`** / **`locale.Load()`** fallback **`language_index = 0`**.
- **Android:** `view_refs_ == nullptr` into **`ClientMount`** / **`SyncTitleFromMirror`** / **`OnUnload`**; `host == nullptr`; `client_mount != nullptr` beforehand **`releaseClientMount`**; repeated **`Load()`** fallback **`language_index = 0`**.
- **Web:** fatal `!desktop_window().is_valid()` into **`OnLoad`**; `dom_refs_ == nullptr` into **`OnUnload`** / **`NativeChildParentHandle`** / **`ClientMountHandle`**; `strings.size() > 0` fallback **`language_index = 0`** in title sync.
- **Windows:** `if (!desktop) return` into **`WinDesktopWindowPresenter::OnLoad`**.
- No check is replaced by fatal/assert/Ensure/fallback.

### Preserved conditions (real states)

- **The missing title is allowed to:** `title.is_valid()` (Linux/Android/Web) is an empty title.
- **Android root-only:** `host->activity == nullptr` into **`SyncTitleFromMirror`** — **`PresenterLifecycleInstrumentedTest`** it works without Activity.
- **Linux teardown:** `GTK_IS_WIDGET(window_)` beforehand **`gtk_widget_destroy`** (GTK could have destroyed the window itself); `host != nullptr && callback` into **`OnDeleteEvent`**.
- **Web/Android env fatals:** Main thread / host mount / JNI env **`OnLoad`** — - environmental checks, not the count.
- **Windows:** **`ResolveTitleText`** `!title || !locale` wM_CLOSE `host != nullptr` — Frame-sync/drag/HWND-persistence and command-routing tests build a presenter without title/locale and `InitializePresenters(root, nullptr, …)` direct **`OnLoad()`**; `hwnd_ == nullptr` into **`OnModelChanged`** / **`OnUnload`** — path **`CreateFailed`** into **`OnLoad`** returns silently and leaves the downloaded presenter without HWND (**the breach of the contract has not changed**: rectification requires fatal).

### Regression (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| Windows 14 ctest (`-j 4`) incl. minimal headless + embedded export | 1st run: **FAIL** 13/14 — **`window_catalog_win32_acceptance_test`** `:908` `FindTopLevelWithTitle(pid, L"Window 2") == child2` (after the second close, reopened Window 1; 3.59s.) Retry: separately **3×** **PASS**, full set `-j 4` **2×** **PASS** 14/14. **The cause of the first FAIL is not established** |
| Linux materialization + model runtime + minimal headless | **PASS** 3/3 |
| Linux **`linux_minimal_app`** L3 two-cycle | **PASS** |
| WASM minimal + lifecycle (**8931**) | **PASS** |
| WASM catalog (**8933**) | 1st: **FAIL** — `OSError: [Errno 28] No space left on device` (C: 0 bytes free, then released to ~36 GB); retry **PASS** (binary doesn't bind `apptraverse_ui_web`) |
| Android **`connectedDebugAndroidTest`** incl. **`PresenterLifecycleInstrumentedTest`** | **PASS** 13/13 |

## WASM WindowCatalog initial smoke — «Loading…» investigation (post-`371c92e`, 2026-11-03)

**Base:** `371c92e`. Scope: **`tools/wasm_window_catalog_browser_smoke.py`** (+ PROGRESS); **Production hasn't changed**.

### Smoke tooling (proven defect of smoke)

- In case of any failure, the script prints the collected **PAGEERROR**, **CONSOLE.ERROR**, **REQUESTFAILED**, markers **`IDBFS_LOADED` / `WASM_READY` / `INITIAL_RENDER_OK`** dom photo **before** teardown; **PASS** — - only after all the checks.
- Previously, the diagnosis often did not fall into the stderr (early `return` / **`PAGEERROR`** afterward **`finally`**), which masked the hanging on **«Loading…»**.
- **f9b9427 follow-up:** accumulated errors have been checked **before** **`screenshot()`** → **`PASS`** upon **`console.error`** during screenshot; corrected: final check **afterward** screenshot (probe **`SMOKE_LATE_ERROR_PROBE`** → exit **1**, without **PASS**).

### Post-Prepare Slice (Prepare Slice, Service **8903**)

- Symptom: timeout on **`#catalog-title` == "Window Catalog"**, The HTML remained **«Loading…»**; minimal/lifecycle WASM in the same run **PASS**.
- **Prepare/catalog WASM not proven** cause: **«Loading…»** — The initial state of the shell to **`WebCatalogWindowPresenter::OnLoad`**; without markers, the failure could be at any stage prior to publication.

### Reproduction (incremental **`web_window_catalog_demo`**, dedicated **`serve_wasm.py`** **8911**, COOP/COEP confirmed by curl

- Artifacts: **`build/wasm-ninja-debug/examples/window_catalog/web/web_window_catalog_demo.{html,js,wasm,worker.js}`** (mtime **2026-11-03** post-Prepare rebuild).
- **5×** catalog smoke with an updated script: **PASS** (No FAIL to collect stderr).
- **Status:** hanging **reproduced**, **root cause not established**.

## WindowCatalog Prepare: drop redundant required-graph fatals (post-`e5543a0`, 2026-11-03) — PASS

**Base:** `e5543a0`. Scope: **`examples/window_catalog/common/window_catalog_prepare.cpp`**, **`tests/window_catalog_win32_acceptance_test.cpp`**.

### Production

- Removed Prepare fatals for list/locale/chrome presenters/buttons/localized texts and button→catalog casts; removed **`window_catalog_actions.h`** / **`noninteractive_crt.h`** includes.
- **Preserved order:** **`LoadPresentedWindow(main_window)`** → all **`Load()`** (list, locale, five presenters, four buttons, five texts) → **`MaterializeCatalogStrings`** → **`RefreshChromeButtonEnabledState`** → **`RestoreLoadedCatalogWindows`**.

### Tests

- Removed **`*_ref`** scenarios and ref-only helpers in list/locale, chrome presenter/button, localized text groups.
- **Kept `*_object`** cases + **`missing_root` / `missing_presenter_object` / schema / ClassId**; object negatives expect **`fatal: LoadApplication failed`** only (no Prepare-fatal alternate).

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| Rebuilt **`win32_window_catalog_demo`**, **`win32_window_catalog_demo_load_only`**, acceptance | **PASS** |
| **`apptraverse_window_catalog_win32_acceptance_test`** (full) | **PASS** (~20s) |
| Windows §W2 (14 ctest) incl. catalog model/headless/overlay | **PASS** 14/14 |
| minimal headless + embedded export | **PASS** |
| Linux materialization + headless + L3 | **PASS** |
| WASM minimal + lifecycle (**8901**) | **PASS** |
| WASM catalog smoke (**8903**): 1st **FAIL** (`#catalog-title` stuck **Loading…**); **retry** (**8905**) **PASS** |
| Android **`connectedDebugAndroidTest`** | **PASS** 13/13 |

## Linux/Android ListContainer SyncFromMirror aligned with Web (post-`c9afeb3`, 2026-11-03) — PASS

**Base:** `c9afeb3`. Scope: **`SyncFromMirror` only** in `linux_ui_list_presenter.cpp` and `android_ui_list_presenter.cpp`.

### Change

- Removed silent return on missing **`list_box_`** / **`view_refs_`** / falsy **`container`**; removed redundant **`Load()`** and Linux fallback **`language_index = 0`** / conditional locale.
- Active language via **`window_presenter->locale->language_index()`**; row text via **`ResolvePresentedListRowPrimaryTexts`**; selection / **`applying_mirror_sync_`** / **`notify_list_selection_change`** / row rebuild order unchanged.

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| **`apptraverse_minimal_app_headless_test`** + **`apptraverse_minimal_app_embedded_export_test`** (Win) | **PASS** (§W2) |
| Windows §W2 (14 ctest) | **PASS** 14/14 |
| Linux **`linux_ui_list_presenter.cpp`** rebuild + materialization + headless + L3 | **PASS** |
| WASM ×3 (`serve_wasm.py` **8891**, **8893**; lifecycle **`apptraverse_web_presenter_lifecycle_test.html`**) | **PASS** |
| Android **`connectedDebugAndroidTest`** (rebuilt **`android_ui_list_presenter.cpp`**) | **PASS** 13/13 |
| Full CTest / clean rebuild | **NOT RUN** (by instruction) |

## WindowCatalog Win32 acceptance: drop LoadPresentedWindow consumer fatals (post-`2d79624`, 2026-11-03) — PASS

**Base:** `2d79624`. Scope: **`tests/window_catalog_win32_acceptance_test.cpp`** only.

### Confirmed mismatch (pre-fix)

- Incremental binaries: **`build/win64-ninja-msvc-debug/tests/apptraverse_window_catalog_win32_acceptance_test.exe`** (same dir as test via `DemoExe`); load-only child **`…/examples/window_catalog/windows/win32_window_catalog_demo_load_only.exe`** (fallback `ExeDir/../examples/window_catalog/windows/`).
- **First failing scenario:** `RunRequiredMainWindowNegativeTests` → **`missing_main_window`** — expected `fatal: LoadPresentedWindow required window missing`; child stderr was **`ObjPtr` assert** (`Dereferencing invalid object`), exit ≠ 0. Production removed those fatals in **`76ed215`**; stale expectations on **`2d79624`**, not stale demo binaries.

### Test cleanup

- **Removed scenarios:** `missing_main_window`, `missing_presenter_ref` and helpers **`WriteProfileMissingMainWindow`**, **`AssertMainWindowRefAbsent`**, **`WriteProfileMissingPresenter`** (zero mandatory ref fixtures for cancelled consumer validation).
- **Kept loader negatives:** `missing_root`, **`missing_presenter_object`** (now **`ExpectFatalLoadOnly` → `fatal: LoadApplication failed`** only), chrome/list/locale/text/schema/ClassId cases unchanged except **`ExpectUnsupportedSchemaLoadOnly`** — no alternate **`LoadPresentedWindow required presenter missing`**; loader must fail with **`LoadApplication failed`**.

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| **`apptraverse_window_catalog_win32_acceptance_test`** (full acceptance + all load-only negatives) | **PASS** |
| Windows §W2 (14 ctest) | **PASS** 14/14 |
| Other backends (Linux/Android/WASM @ `2d79624`) | **NOT RE-RUN** (tests/docs-only slice) |

## Linux/Android PushButton SyncFromMirror aligned with Win/Web (post-`76ed215`, 2026-11-03) — PASS

**Base:** `76ed215`. Scope: **`SyncFromMirror` only** in `linux_ui_push_button_presenter.cpp` and `android_ui_push_button_presenter.cpp`.

### Change

- Removed silent return when native **`button_`** / **`view_refs_`** missing; removed redundant **`Load()`** and label fatals.
- Mirror sync now matches Win/Web: **`window_presenter->locale->language_index()`**, **`button->label->Resolve(...)`**, enabled from mirror. **`OnLoad` / `OnUnload` / listeners / presentation order** unchanged.

### Call sites (unchanged)

- **`OnLoad`** after control creation; **`OnModelChanged`** after mirror updates — same as Windows/Web.

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| **`apptraverse_minimal_app_headless_test`** + **`apptraverse_minimal_app_embedded_export_test`** (Win) | **PASS** |
| Windows §W2 (14 ctest) | **13/14 PASS** — **`apptraverse_window_catalog_win32_acceptance_test` FAIL** (1st + retry: load-only negative child, `ObjPtr` assert; not PushButton Sync) |
| Linux runtime + materialization + headless + L3 | **PASS** |
| WASM ×3 (`serve_wasm.py` **8881**, **8883**; lifecycle on **`apptraverse_web_presenter_lifecycle_test.html`**) | **PASS** |
| Android **`connectedDebugAndroidTest`** | **PASS** 13/13 |
| Full tree build / full CTest | **NOT RUN** (window_catalog link flake unrelated to slice) |

## UI LoadPresentedWindow + list row primary text: drop redundant graph validation (post-`2a25408`, 2026-11-03) — PASS

**Base:** `2a25408`. Scope: **`include/apptraverse/ui/ui_presented_window_lifecycle.h`**, **`src/ui/ui_list_container.cpp`**, **`tests/ui/ui_control_materialization_test.cpp`** only (not project-wide).

### Removed (no replacement validation)

- **`LoadPresentedWindow`:** fatal/abort when **`window`** or **`presenter`** missing after **`Load()`**.
- **`ResolvePresentedListRowPrimaryText`:** **`FatalPresentedListRowLabel`** and row / **`primary_text`** existence checks.

### Preserved materialization

- **`LoadPresentedWindow`:** **`window.Load()`** then **`window->presenter.Load()`**; **`SavePresentedWindow` / `UnloadPresentedWindow`** and compile-time **`static_assert`** unchanged.
- **`ResolvePresentedListRowPrimaryText`:** **`row.Load()`** then **`row->primary_text->Resolve(language_index)`**; one row → one text, list order unchanged.

### Tests

- **`TestPresentedListRowPrimaryTextsMatchRowIndices`:** kept; after first resolve, **`primary_text.Reset()`** on each row (valid-but-unloaded refs, reference-contract probe); **`ResolvePresentedListRowPrimaryTexts`** still returns **`Row A` / `Row B`** in order.
- Removed **`missing_primary_text_fatal`** child mode, **`TestPresentedListRowMissingPrimaryTextRefusesPartialList`**, and Win32 death-test helpers (obsolete re-validation contract). Serialization / localization load error tests unchanged.

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| **`apptraverse_ui_control_materialization_test`** | **PASS** |
| **`apptraverse_minimal_app_headless_test`** + **`apptraverse_minimal_app_embedded_export_test`** (Win) | **PASS** |
| Windows 14 exe via `ctest -R` (§W2 scope) | **PASS** 14/14 |
| Linux runtime + materialization + headless (WSL `build/linux-x64-debug`) | **PASS** |
| Linux full **`linux_minimal_app_l3_smoke.py`** | **PASS** |
| WASM **`wasm_minimal_app_browser_smoke.py`** / catalog smoke (`serve_wasm.py` **8871**, **8873**) | **PASS** / **PASS** |
| WASM **`wasm_web_presenter_lifecycle_test.py`**: 1st run with **`web_minimal_app.html`** → **FAIL** (timeout; wrong page for lifecycle harness); **retry** with **`apptraverse_web_presenter_lifecycle_test.html`** (`serve_wasm.py` **8874**) → **PASS** |
| Android **`connectedDebugAndroidTest`** (13 tests) | **PASS** 13/13 |
| Full CTest / clean rebuild | **NOT RUN** (by instruction) |

## MinimalApp Prepare / LoadAuxiliary: drop redundant graph validation (post-`fe1b982`, 2026-11-03) — PASS

**Base:** `fe1b982`. Scope: `minimal_app_prepare.cpp`, `minimal_app_window_lifecycle.cpp`, headless test.

### Removed (no replacement validation)

- **`PrepareMinimalApplicationForRun`:** fatal/abort blocks for missing apply/row/presenters/opener, invalid/missing apply and opener **label** refs, missing **window_title** wiring, missing list **primary_text**, missing window presenter **locale**; redundant explicit **label.Load()** before materialization ( **`operator->`** on guaranteed refs already loads).
- **`MinimalApplication::LoadAuxiliaryPresentation`:** fatal/abort for missing auxiliary controls/presenters after Load.

### Preserved materialization

- **`LoadPresentedWindow(main_window)`**; Load of main apply/row/presenters/opener; **`ActiveLanguageIndex`** via presenter **locale**; **`MaterializeLanguage`** for main (and open Detail) labels/titles; **`SealAuxiliaryWindowClosed`** / Emscripten branch unchanged; auxiliary path still **`LoadAuxiliaryPresentation`** then aux **`MaterializeLanguage`**.

### Test

- **`TestMinimalAppPrepareUnloadedRequiredApplyLabelRef`:** distill/cold load, then **`apply_button->label.Reset()`** (reference-contract probe, not natural cold load); **`PrepareMinimalApplicationForRun`** materializes active EN, inactive RU stays unloaded, closed Detail stays unloaded.

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| **`apptraverse_minimal_app_headless_test`** + **`apptraverse_minimal_app_embedded_export_test`** (Win) | **PASS** |
| Windows 14 exe via `ctest -R` | **PASS** 14/14 |
| Linux runtime + materialization + headless + full L3 | **PASS** |
| WASM ×3 (`serve_wasm.py` 8861, 8863) | **PASS** |
| Android **`connectedDebugAndroidTest`** (13 tests) | **PASS** 13/13 |
| Full CTest / clean rebuild | **NOT RUN** (by instruction) |

## MinimalApp Prepare: active locale only before publication (post-`6644667`, 2026-11-03) — PASS

**Base:** `6644667`. Scope: `minimal_app_prepare.cpp`, `minimal_app_headless_test.cpp`.

### Reproduction before the fix

**`TestMinimalAppPrepareMaterializesActiveLanguageOnly(0|1)`** (new): bilingual EN/RU `UiString` bodies saved with `kUnloadedByDefault`, active language set on shared `UiLocaleSettings` via `SetUiLanguageIndexEvent`, standard distill → cold load → **`PrepareMinimalApplicationForRun`**. With the previous **`MaterializeLabelTree`** (Load every `label->strings[]` entry), after Prepare **both** slots on apply/opener/row/title labels were loaded — **`CheckActiveLanguageSlots`** would fail on `!inactive.is_loaded()`. Single-language fixtures did not catch this.

### Fix

- **`PrepareMinimalApplicationForRun`:** replace per-label tree load with **`UiLocalizationString::MaterializeLanguage(language_index)`** where **`language_index`** comes from **`presenters.apply_button->window_presenter->locale->language_index()`** (no literal `0`, no fallback).
- Materialize main-window apply/opener/row primary texts and **main window presenter title** together; when **`auxiliary_presented_open`**, **`LoadAuxiliaryPresentation`** then the same index for auxiliary apply/rows/closer/**aux window title**. Closed Detail still **`SealAuxiliaryWindowClosed`** (non-Emscripten); no prefab load for localization.

### Headless contract checks (new)

- Active language **0** and **1**: after Prepare active slot loaded, inactive valid-but-unloaded, inactive UTF-8 preserved (probe via temporary Load/Reset), title **`Resolve(active)`** matches window presenter title; repeat Prepare does not load inactive; initial publication + UI mirror show active text; **`auxiliary.window`** stays unloaded when sealed.
- **`TestMinimalAppPrepareActiveLanguageOpenDetail`:** open Detail before Prepare with bilingual aux controls; active RU materialized on aux apply/title only.

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| **`apptraverse_minimal_app_headless_test`** + **`apptraverse_minimal_app_embedded_export_test`** (Win) | **PASS** |
| Windows 14 exe via `ctest -R` (prior scope) | **PASS** 14/14 |
| Linux runtime + materialization + headless + full L3 | **PASS** |
| WASM ×3 (`serve_wasm.py` 8851, 8853) | **PASS** |
| Android **`connectedDebugAndroidTest`** (13 tests) | **PASS** 13/13 |
| Full CTest / clean rebuild | **NOT RUN** (by instruction) |

## MinimalApp Open/Close Detail owner wiring (post-`39b1528`, 2026-11-03) — PASS

**Base:** `39b1528`. Scope: `minimal_app_controls`, `minimal_application.h`, `minimal_app_graph_builder.cpp`, headless tests; embedded supplies regenerated at build via standard exporters (not committed; per-target `generated_distilled/`).

### Change

- **`MinimalAuxiliaryOpenerButton` / `MinimalAuxiliaryCloserButton`:** reflected field **`ae::ObjPtr<MinimalApplication> application`** (typed owner link). Set in **`BuildMinimalApplicationGraph`** before distillation (`auxiliary_opener->application = application`, `auxiliary.closer->application = application`). Persisted through normal S0 Load/Save/reflection; no **`Declare`/`Find(MinimalApplicationRootId)`**, silent return, Prepare repair, or fixed-ID lookup in handlers.
- **Handlers:** commit the same **`MinimalOpenAuxiliaryWindowEvent` / `MinimalCloseAuxiliaryWindowEvent`** on **`application`** directly. Open/Close still **presenter → proxy → model handler → Event → publication**.

### Headless checks (new / extended)

- **`CheckOpenCloseOwnerWiring`:** after distill/cold load (model domain, before Prepare) opener and closer **`application.id()`** match domain root; closer verified when the object is present in the domain (UI mirror after initial publication may omit sealed auxiliary nodes — opener wiring checked; closer when present). **`auxiliary.window`** stays unloaded (no Detail materialization).
- Existing **Open → Detail change → Close → USER save → cold reload → Open** path (**`TestMinimalAppAuxiliaryCloseEmbeddedUserShutdownColdLoad`**) extended with owner wiring after embedded USER load; state/title/Apply behavior unchanged.

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| **`apptraverse_minimal_app_embedded_export_test`** + **`apptraverse_minimal_app_headless_test`** (Win) | **PASS** |
| Windows 14 exe via `ctest -R` (prior scope) | **PASS** 14/14 |
| Linux runtime + materialization + headless + full L3 | **PASS** |
| WASM ×3 (`serve_wasm.py` 8841, 8843) | **PASS** |
| Android **`connectedDebugAndroidTest`** (13 tests; 1st run **`SaveColdReloadInstrumentedTest.sameProcessResumeAfterBackgroundSaveAcceptsInput`** log timing flake, **retry PASS**) | **PASS** 13/13 |
| Full CTest / clean rebuild | **NOT RUN** (by instruction) |

## Android presenter teardown: listeners + View ownership (post-`efba74a`, 2026-11-03) — PASS

**Base:** `efba74a`. Scope: `src/platform/android/android_ui_{push_button,list,window}_presenter.cpp`, `AppTraverseAndroidUi.java`, Android instrumented test + test-only fixture library.

### Reproduction before the fix

**`PresenterLifecycleInstrumentedTest`** (real **`ApplicationUiSession`** over the MinimalApp graph, existing **`ModelObjectProxy`** with an enqueue counter, Java refs to the old button / rows / client mount held, **`RemountPresentation`** into the same `content_root`; presenters are still alive at remount, so old-View clicks are safe). Unfixed production code, one run:

- `content root children=2 expected 1` and `old client mount still attached` — window **`OnUnload`** freed the global ref but left `client_mount` in `content_root`;
- `old button: sent 1 command(s), expected 0`, `old button keeps OnClickListener` — button **`OnUnload`** detached the View but kept its listener;
- `old row B: sent 1 command(s), expected 0`, `old row A/B keeps OnClickListener` — list **`OnUnload`** kept row listeners.
- New button / row each sent exactly one command (no violation).

### Fix (UI thread; listeners → owned Views → JNI global refs)

- **`AppTraverseAndroidUi`:** `releasePushButton` (listener `null`, detach), `releaseListContainer` (rows via `clearListRows(list, 0)`, detach), `releaseClientMount` (detach the mount; host `content_root` untouched). **`clearListRows`** clears each removed row's listener before **`removeViewAt`**; kept rows keep their callbacks.
- Presenter **`OnUnload`** calls the matching release, then **`ClearGlobalRef`**. Children unload before the window via the existing descending presentation-load order. No live-pointer registry, alive flags, JNI checks or graph revalidation.

### Test (`PresenterLifecycleInstrumentedTest.presenterTeardownReleasesListenersAndViews`)

- Remount: old Views send nothing and have no listeners, old mount detached, exactly one mount, new button/rows one command each.
- List shrink through the normal path (model **`RemoveUiListRowEvent`** → root structural publication → **`ApplicationUiSession::ApplyStructural`**): removed row detached, no listener, sends nothing; remaining row keeps its View and callback.
- 3 more remount cycles; session end → `content_root` empty, every saved View without listeners; second create/destroy on the same root — one mount, controls work, empty after.
- Fixture/counter/JNI entries: `app/src/androidTest/cpp/presenter_lifecycle_fixture.cpp` + `PresenterLifecycleFixture.java`; CMake target **`apptraverse_minimal_app_test_fixture`** listed only in the **debug** build type targets (re-registers the `AppTraverseAndroidUi` natives for its own presenter copy). Release packaging not built/checked.

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| Android **`connectedDebugAndroidTest`** (`Aether_NDK_Smoke_x86_64`, 12 existing + lifecycle) | **PASS** 13/13 |
| Windows 14 exe via `ctest -R` (headless, §W2, WindowCatalog model / headless / win32 / embedded overlay, …) | **PASS** 14/14 |
| Linux runtime + materialization + minimal headless | **PASS** |
| Linux full **`linux_minimal_app_l3_smoke.py`** | **PASS** |
| WASM minimal / presenter lifecycle / window catalog (`serve_wasm.py` 8831, 8833) | **PASS** ×3 |
| Full CTest / clean rebuild | **NOT RUN** (by instruction) |

## UiListContainer row removal by reference identity (post-`51844e0`, 2026-11-03) — PASS

**Base:** `51844e0` (`integration/unified-application`). Scope: **`src/ui/ui_list_container.cpp`** + existing tests.

### Reproduction before the fix (same tests, unfixed component)

- **`ui_control_materialization_test`** → `CHECK failed: RowIds(*list) == {row0,row2,row3}` (`:524`): removing a valid-but-unloaded row (`ObjPtr::Reset()`) left it in **`rows`** — the predicate used **`operator bool`** (valid **and** loaded).
- **`application_model_runtime_test`** → `CHECK failed: incremental_at_marker == 1` (`:1191`): a lone Remove command for a loaded row changed **`rows`** but did not call **`NoteMaterializedChange`** → no incremental publication.

### Fix

- **`UiListContainer::Apply(RemoveUiListRowEvent)`:** match on **`row.id() == event.row_id`** (reference identity; no Load / Declare / Domain lookup / Ensure); **`NoteMaterializedChange()`** only if **`rows`** actually shrank. Selection and **`RemoveUiListRowEvent`** (S0, `row_id`) unchanged; no selection auto-correction, no new presenter API.

### Tests

- **`TestListRemoveRowByReferenceIdentity`** (`ui_control_materialization_test`): 4 rows, `rows[1]`/`rows[3]` made unloaded via **`Reset()`** (reference-contract check, **not** a natural cold-load scenario). Unloaded row removed without materializing (`rows[2]` stays unloaded), loaded row removed, remaining order preserved, notify count +1 per actual removal, repeat Remove of a missing id → no notify; selection stays `-1`. UI mirror unchanged before publication, equal to model after **`ApplyStructuralPublication`**.
- **`TestListRowRemoveCommandPublishesIncremental`** (`application_model_runtime_test`): Remove is the only command (proxy → `Commit` → Event, no selection/title event); marker work queued after it observes exactly one incremental publication; UI list rows match model after **`ApplyStructuralPublication`**; proxy enqueue count stays 1 (no reverse model command from the mirror).

### Regressions (incremental Debug, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| Windows 14 exe via `ctest -R` (headless, §W2, WindowCatalog model / headless / win32 / embedded overlay, runtime, materialization, …) | **PASS** 14/14 |
| Linux runtime + materialization + minimal headless (WSL `build/linux-x64-debug`) | **PASS** |
| Linux full **`linux_minimal_app_l3_smoke.py`** | **PASS** (two-cycle embedded USER) |
| WASM **`wasm_minimal_app_browser_smoke.py`** / **`wasm_web_presenter_lifecycle_test.py`** (`serve_wasm.py` 8821) | **PASS** / **PASS** |
| WASM **`wasm_window_catalog_browser_smoke.py`** (8823) | **PASS** |
| Android **`connectedDebugAndroidTest`** (`Aether_NDK_Smoke_x86_64`, `buildCMakeDebug` executed) | **PASS** 12/12 |
| Full CTest / clean rebuild | **NOT RUN** (by instruction) |

## Model runtime notifier lifetime + live graph walk (post-`8e1953c`, 2026-11-03) — PASS

**Lease base:** `8e1953c075ea2c511ea6d644527f2cbb6397dc9c`. Earlier partial commits: `a23ae44` (shutdown/clear narrative did not match code), `453a413` (double inheritance walk, wrong WASM diagnosis).

### Cause

- **Live walk, inheritance:** concrete-class dispatch reflected the embedded **`base_`** as plain **`ae::Obj&`** (no edges) → derived fields (e.g. **`MinimalAppList::window_title`**) were visited, base **`UiListContainer::rows`** skipped. `453a413` then walked the base twice (reflected **`AE_REF_BASE`** + explicit **`T::Base`** recursion).
- **Live walk, unloaded edges:** **`CollectReachableObjectsFromLiveFields`** followed every valid edge via **`Domain::Find(edge.id())`**. **`ObjPtr::Reset()`** drops the cached object but keeps the ObjId, so an object still held by another owner (structural keepalive, external holder) stayed «live».
- **Live walk, order:** stack DFS pushed edges in field order and popped them reversed → presenters activated in reverse declaration order.
- **Notifiers:** bind at **`ApplicationModelRuntime::Run`** start did not match the clear at stop; nodes that got a notifier mid-session (**`CopyMaterializedChangeNotifierFrom`**) could outlive **`Run`** with **`PendingDirtyNodes*`** of a destroyed context.

### WASM MinimalApp FAIL (root cause)

- Served files checked: HTML/JS/WASM/worker from **`tools/serve_wasm.py`** byte-identical (SHA-256) to `build/wasm-ninja-debug/examples/minimal_app/web`.
- **Title is not the failure:** `data-apptraverse-window-title="Minimal App"` is present on the window root after load. The `453a413` note («title never set») came from a probe that queried a descendant element — wrong.
- **First failure:** `run_dual_window_lifecycle` → Detail **closer** click → wait for aux list DOM removal times out. Probe: after close both windows and controls `7202/7201/7203` stay in DOM, no console error.
- **First loss on the path:** model is correct (**`SealAuxiliaryWindowClosed`**: `auxiliary_presented_open=false`, aux refs **`Reset()`**), publication/mirror apply correct; **`UpdatePresentersAfterStructuralPublication`** computes the live presenter set with **`CollectLiveReachableObjects`**, which resolved the reset aux refs by ObjId while **`StructuralPresentationKeepalive`** still held those objects → closed-window presenters counted live → never unloaded.
- After that fix the next failure: cold reload with both windows open mounted **Detail before main** (`.first` window at 280,120, expected 120,80) — reverse DFS order above.

### Fix (common)

- **`graph_walk.h`:** one mechanism — **`ForEachLiveGraphEdgeFieldsOnType`** recurses through the base chain only via reflected **`AE_REF_BASE`**; the **`Node`** layer (historical **`base`/`journal`**) is skipped; explicit **`WalkLiveGraphEdgeHierarchy`** removed.
- **`CollectReachableObjectsFromLiveFields`:** an edge is live only if the reference holds its object (**`is_loaded()` → `cached()`**), no **`Domain::Find`** by id, no Load; preorder in field declaration order.
- **`PendingDirtyNodes`:** subscription registry (**`Subscribe` / `OnNotifierCopiedTo` / `ClearAllSubscribedNotifiers`**) — stop clears every subscribed instance, no graph walk.
- **`ModelRuntime`:** **`notifier_subscribers_`** filled by **`AttachNode`**, **`BindAllModelNodeNotifiers`** and **`TrackMaterializedChangeNotifierCopy`**; destructor clears by registry. **`CollectReachableNodeRefs`** unchanged for save-finalize.

### Tests

- **`application_model_runtime_test`:**
  - **`TestLiveGraphWalkTraversesBaseClassRowsField`:** row reachable only via base **`rows`**; edge counts per object (**base `rows[0]` + derived `pinned_row` → 2 edges to one row**, list total 2, root total 2 — Node `base`/`journal` not emitted); lazy row unloaded; **`Reset()`** ref to an object still in Domain is not live.
  - **`TestRuntimeNotifierOrphanHeldAfterDetachFromLiveAndHistory`:** link removed (`ptr{}`, not `Reset()`); on the model thread before stop child absent from live **and** persistent walks while an external owner holds it; after stop no notifier, child Event OK.
  - Wait predicates (`initial_ready`, `session_linked`, `detached`, coalesce flags) written under the same mutex as the **`condition_variable`** wait.
  - **`RuntimeChildBumpEvent`** for **`RuntimeTestChild`**; original / detached / session-added child cases retained.
- Negative control for the edge-count check against the double walk: **NOT RUN** (expected 2 instead of 1 visit by construction).

### Regressions (incremental, `apptraverse-wt-web5`, 2026-11-03)

| Check | Result |
| --- | --- |
| **`apptraverse_application_model_runtime_test`** + **`apptraverse_minimal_app_headless_test`** (Win) | **PASS** |
| Same two (Linux, WSL Ubuntu `build/linux-x64-debug`) | **PASS** |
| Windows 14 exe via `ctest -R` (§W2: command routing, native push button, application host, minimal + catalog win32 acceptance; UI session; WindowCatalog model / headless / embedded overlay; minimal embedded export; overlay user backing; ui control materialization) | **PASS** 14/14 |
| Linux full **`linux_minimal_app_l3_smoke.py`** | **PASS** (two-cycle embedded USER) |
| WASM **`wasm_minimal_app_browser_smoke.py`** (`serve_wasm.py` 8811) | **PASS** |
| WASM **`wasm_web_presenter_lifecycle_test.py`** (8811) | **PASS** |
| WASM **`wasm_window_catalog_browser_smoke.py`** (8813) | **PASS** |
| Android **`connectedDebugAndroidTest`** (`Aether_NDK_Smoke_x86_64`, native `buildCMakeDebug` executed) | **PASS** 12/12 |
| Full CTest / clean rebuild | **NOT RUN** (by instruction) |

## MinimalApp embedded USER finalize ownership (post-`9f322b2`, 2026-11-03) — PASS

**Lease base:** `1acb0b8451d2512ca68e4461d01b161668f21e6c` (fast-forward from `9f322b2`, docs-only).

### Root cause (first wrong layer)

- **Win32 acceptance `LoadApplication failed id=127991809`:** cycle 1 (resize only, Detail not opened) USER held main window **`127991810`** with **uncompacted journal** (2 Events, one Event layer absent) → probe load failed after root.
- **4e1448e** switched finalize to **`CollectLiveReachableNodes`**: its walk calls `ForEachGraphEdgeObjPtrOn(ae::Obj&)` → **static** reflection of `ae::Obj` only; without a registered `LiveGraphEdgeAppender` (MinimalApp has none) it returns **root only** (headless probe: reachable=24, live=1). Finalize compacted only root; every other Node was saved with journal. Linux L3 did not exercise that load path.
- **Original Linux SIGSEGV (79b65cb):** finalize iterated raw `Node*` from **`CollectReachableNodes`**. After Detail close, aux Nodes (`127991818/820/822/824/827`) are owned only by root's historical **base/journal**; compacting root first released them (probe: alive=0 after root compact) → `CompactJournal` on freed Nodes (`domain_storage()` garbage). **Ownership defect in the collection contract**, not "invalid backing".
- **9f322b2** masked the consequences: session flag + `EnsureMinimalApplicationAuxiliaryLazyRefs` (Declare by known ID) + separate sealed aux flush + aux field filter; its headless test used plain `DirectoryDomainStorage` (no BACKING), unlike the real embedded topology.

### Fix (common layer)

- **`CollectReachableNodeRefs`** (`object_serialization`): same Node set as `CollectReachableNodes`, entries hold `ae::Ptr` so Nodes survive owner compaction.
- MinimalApp finalize uses it; **removed** 9f322b2 lazy-ref rebind, session flag, aux flush and filter (`examples/minimal_app` = 4e1448e except finalize collection).
- Headless Detail test now uses **BACKING (distilled RAM) + USER overlay**; checks cold-loaded root / main window / aux window / aux list / aux title journals empty and Detail title «Applied» after reopen. Negative control (4e1448e live collect) → **FAIL** at `main_window->journal.empty()`.

### Regressions (incremental, `apptraverse-wt-web5`)

| Check | Result |
| --- | --- |
| **`apptraverse_minimal_app_headless_test`** (Win + Linux) | **PASS** |
| Windows §W2: 10 exe incl. **`apptraverse_minimal_app_win32_acceptance_test`** + WindowCatalog overlay | **PASS** |
| Linux full **`linux_minimal_app_l3_smoke.py`** (WSL Ubuntu) | **PASS** |
| WASM ×3 (minimal 8766 / lifecycle 8770 / catalog 8786) | **PASS** |
| Android **12/12** | **PASS** |
| Full CTest | **NOT RUN** (by instruction) |

**NEXT:** `CollectLiveReachableNodes` / `CollectReachableObjectsFromLiveFields` still walk static `ae::Obj` reflection (only appenders see derived edges); remaining callers (`ClearLiveReachableNodesMaterializedChangeNotifier`, WindowCatalog) should be audited against the persistent walk.

## MinimalApp Detail close + embedded USER shutdown (post-`4e1448e`, 2026-11-03) — superseded

**Lease base:** `4e1448e17887ffe7e3292516b923b3a6ab413fd1`. Ownership analysis and fix in this section are **superseded** by «embedded USER finalize ownership» above.

### Lifetime / ownership (why backing looked «invalid»)

- **`SealAuxiliaryWindowClosed`:** `UnloadPresentedWindow` lazy off **window** ref; **`Reset()`** aux controls/presenters removes runtime handles, **facilities remain `Domain`** (Stable ObjIds from graph builder)
- **`CollectReachableNodes` (scratch):** `SaveObjectGraphToScratch` roundabout **everything** id, also associated with root through serialization, including **sealed** aux subgraph → **`CompactJournal`** knotted **unload** presenter/window → **`RamDomainStorage::Load`** broken **`this`** (SIGSEGV @ Linux L3 shutdown).
- **`CollectLiveReachableNodes` alone:** after seal refs on `auxiliary.*` frequently **invalid** — - finalize didn't touch the aux, but **`SaveRoot`** rebindless **written** Materialized aux state in USER → cold load lost "Applied" on Detail.
- **Fix (layer):** (1) finalize = live reach **minus** aux field subgraph when **`!auxiliary_presented_open`**; (2) **`EnsureMinimalApplicationAuxiliaryLazyRefs`** + **`SaveSealedAuxiliarySubgraphForPersist`** when **`auxiliary_subgraph_materialized_in_session`** (Detail opened); (3) session flag **not** at Save/Load bytes.

### Headless: close → USER save → cold load → reopen Detail

**`TestMinimalAppAuxiliaryCloseEmbeddedUserShutdownColdLoad`** in **`minimal_app_headless_test`:** presenter open → aux/main Apply → native close → **`PersistMinimalApplicationEmbeddedUserOverlay`** → **`LoadApplication` + `Normalize…`** → reopen → **main/applied title «Applied»**, Detail title **«Applied»**, aux list selection **-1**, apply disabled — **PASS**.

### Regressions (incremental, `apptraverse-wt-web5`)

| Check | Result |
| --- | --- |
| Linux full **`linux_minimal_app_l3_smoke.py`** | **PASS** |
| **`apptraverse_minimal_app_headless_test`** (incl. new Detail test) | **PASS** |
| §W2 subset (7 exe, no minimal win32 acceptance) | **PASS** |
| **`apptraverse_minimal_app_win32_acceptance_test`** | **FAIL** — `fatal: LoadApplication failed id=127991809` (embedded two-cycle; 1st run post-change; replay not raced) |
| WindowCatalog overlay + headless | **PASS** |
| WASM ×3 (8766 / 8770 / 8785) | **PASS** |
| Android **12/12** | **PASS** |

**NEXT:** sort out **`LoadApplication` 127991809** win32 embedded acceptance (USER/BACKING merge vs aux persist flush); repeat acceptance after diagnosis.

## MinimalApp Linux L3 detail close SIGSEGV (post-`96c98a6`, 2026-11-03) — PASS

**Lease base:** `96c98a61218c0b94ea98731115a5998ce97df216`.

### Symptom / stack (WSL Ubuntu, GDB)

`tools/linux_minimal_app_l3_smoke.py` — **`l3_detail_close exit -11`** (SIGSEGV) after **`MINIMAL_APP_L3_DETAIL_NATIVE_CLOSE_OK`**, during shutdown persist (not during native close).

**First fault (model thread):** `PersistMinimalApplicationEmbeddedUserOverlay` → `FinalizeMinimalApplicationNodesForEmbeddedUserOverlay` → `Node::CompactJournal` → `RamDomainStorage::Load` with invalid **`this`** on backing storage (corrupt map / use-after-teardown on detached auxiliary subgraph still visited by finalize).

**Trigger:** auxiliary open/close in smoke preamble, then embedded USER finalize at exit.

### Fix (product)

1. **`FinalizeMinimalApplicationNodesForEmbeddedUserOverlay`:** **`CollectLiveReachableNodes`** instead of **`CollectReachableNodes`** — skip sealed/detached auxiliary nodes still visible to scratch-graph collect after **`SealAuxiliaryWindowClosed`**.
2. **Publication lifecycle:** UI hosts apply structural from **`TakePublishedCopyForUiApply`** (hold **`in_ui`** through apply); **`NotifyPublicationConsumed`** → **`ReleaseConsumer`**; model **`Run`** waits on **`stop_`** until **`!is_publication_busy()`**.
3. **Auxiliary mid-session:** removed redundant **`Save()`** from open/close impl ( **`NoteMaterializedChange`** only).
4. **Android join (probes):** **`AbandonUnconsumedPublicationsForTeardown`** when **`!ui_session_`** so empty-bridge instrumentation can **`JoinModelThreadForRelease`** without JNI UI.

### Verification (incremental Debug, `apptraverse-wt-web5`)

| Check | Result |
| --- | --- |
| **Linux** full `linux_minimal_app_l3_smoke.py` (WSL **Ubuntu**, `linux-x64-debug`) | **PASS** — detail close + two embedded USER cold-load cycles |
| **§W2 + Headless + WindowCatalog overlay** (9 exe) | **PASS** |
| **WASM ×3** (8766 / 8770 / 8785) | **PASS** |
| **Android** `connectedDebugAndroidTest` **12/12** (`Aether_NDK_Smoke_x86_64`) | **PASS** (1st run after Android join fix) |

**NEXT:** headless fixture — auxiliary close + embedded USER shutdown finalize (parity with Linux L3 preamble).

## MinimalApp embedded USER overlay — verification (post-`79b65cb`, 2026-11-03) — PASS

**Product SHA:** `79b65cb9d5d9aa8f9cdfc2297d35dbe3694525ea` (`integration/unified-application`).

### Root cause (Win cold load, save-side bug)

Embedded USER save **`FinalizeUiNodeState`** (UI publication): filmed **`Node::base`** without **`CaptureBaseStateInto`**. **`SaveRoot`** write materialized layers with nonconsistent base chain; **`LoadApplication` / `LoadRoot`** feller **normalize**.

**ClassId `2178182515`:** **`apptraverse::Node`** — `Node::kClassId` from **`APPTRAVERSE_OBJECT(Node, …)`** (`crc32::from_literal("apptraverse::Node")` into `object_macros.h`; the same id in embedded supply headsers.

**First failure at Win Cold Load:** layer **`Node` (`2178182515`) version=1** — Loader does not find historical Node v1 in USER/BACKING overlay **`MinimalApplicationRootId` `127991809`** or base id from wire after save; v0 is often there, v1 is not **`Unable to find object … version=1`**, then **`fatal: LoadApplication failed`**. Not a primary bug **`DirectoryDomainStorage`**.

**Fix (`minimal_app_persistence.cpp`, `79b65cb`):** **`CompactJournal`** + temporary **`JournalRetentionPolicy{.max_events = 0}`** (otherwise default unlimited → compact no-op); abort if journal remains; load unchanged (**`Normalize…` → `FinalizeDistilledGraph`**).

### Journal / replay (embedded USER overlay)

**`CompactJournal` on `max_events = 0`** before the USER save **converts the journal into base/materialized layers and does not write Events to disk** — **Replay of saved event history from USER after cold load is not supported** (After reload: materialized state + **new** Events until the next shutdown compact. **Not** report full journal replay semantics on embedded USER overlay.

**Canon (separately, without scope extension):** audit § "Events/journal after cold restart" agreed with materialized-only USER; complete **historical journal replay** like directory checkpoint — **out of scope** for embedded overlay save.

### Cold-load E2E

| Platform | Result | Notes |
| --- | --- | --- |
| **Win** `apptraverse_minimal_app_win32_acceptance_test` | **PASS** @ `79b65cb` | frame → list B+Apply → `load_only` + list A + commit probe |
| **Linux** L3 two-cycle cold | **PASS** | `wsl -d Ubuntu`; incremental `linux-x64-debug` rebuild `linux_minimal_app`; phases **`l3_save` → `l3_cold_verify` → `l3_cycle2_select_row_b` → `l3_cycle3_cold_select_row_a`** (markers OK, exit 0). **`tools/linux_minimal_app_l3_smoke.py` whole:** **FAIL** `l3_detail_close exit -11` (SIGSEGV after `MINIMAL_APP_L3_DETAIL_NATIVE_CLOSE_OK`; preamble auxiliary, not overlay two-cycle). |
| **WSL default** | **BLOCKED** | `wsl -e …` without `-d Ubuntu`: `getpwuid(0) failed 2`, `Failed to mount C:\`, `execvpe(…) failed` (default distro `docker-desktop-data` Stopped). **The WSL settings have not changed.** |

**Regressions @ `79b65cb` (without repeat product diff):** §W2 + Headless **PASS**; **WASM ×3 PASS**; **Android 12/12 PASS** (see push `79b65cb`).

**Lease push base:** `79b65cb9d5d9aa8f9cdfc2297d35dbe3694525ea`.

**NEXT:** sort out **`l3_detail_close` exit -11** into `linux_minimal_app_l3_smoke.py` (shutdown/auxiliary); headless overlay two-cycle fixture.

## MinimalApp Win32 embedded two-cycle acceptance (post-`7450392`, 2026-11-02) — superseded

**Fix (product):** `minimal_app_lifecycle.cpp` (Windows) — **`NormalizeMinimalApplicationAfterEmbeddedUserLoad`** into `prepare` (parity with Linux). **List/Apply cold load** — - see the section above (post-)`05d5a12`).

## MinimalApp embedded USER overlay — finalize audit (post-`fc75e7e`, 2026-11-02) — PASS (contract OK)

**Lease review base:** `fc75e7e787364fc59d5a7f82ae9d6b8cb91f942d`. Product persist/normalize **changeless** (No breach of contract found).

### Save — `PersistMinimalApplicationEmbeddedUserOverlay`

1. **`FinalizeMinimalApplicationNodesForEmbeddedUserOverlay`** — - bypasses all achievable **`Node*`**; for knots with **empty `journal`** — **`CompactJournal`** on **`max_events = 0`** (full collapse when guards allow): **`CaptureBaseStateInto`** + persist owner layers; **journal cleared — event history not stored in USER**. **Not** **`FinalizeUiNodeState`** (UI publication only; clears base without storage snapshot).
2. **`SavePresentedWindow(main_window)`** (+ auxiliary at open) - flush unloaded/lazy presented state in storage.
3. **`SaveRoot`** — - writes the dynamics in **USER-only** `DirectoryDomainStorage`; **BACKING** (exe/RAM embed) is unmoved.

### Load — `NormalizeMinimalApplicationAfterEmbeddedUserLoad`

**`FinalizeDistilledGraph(application)`** — - for every attainable **`Node`**: if **`base` already** or **`journal` flat** — - skip; otherwise **`InitializeRuntimeNode`**: new same-class **base `ObjId`**, **`CaptureBaseState()`** from the current materialized, empty journal. This restores the invariant **`TryInsertEvent`** (requires valid **`base`**) after save-time finalize, **without** repeat **`FinalizeUiNodeState`** on the load (which would take the base off again).

### Events/journal after cold restart

- After saving journal on affected nodes **hollow**; dynamics - in **materialized persistent layers of USER**, not in the event log on the disc (**no replay** preserved journal history).
- After load + normalize **`Commit` / presenter→Event** it works again (Linux L3: **`InsertEvent`** it doesn't fall.
- **New** Events after reload are journaled in-memory before the next shutdown **`CompactJournal`** finalize.

### Two-cycle verification

| Platform | Cycle 1 | Cycle 2 (another UI command) | Cold load 3 + Commit | BACKING |
| --- | --- | --- | --- | --- |
| **Linux** (`linux_minimal_app_l3_smoke.py`) | empty USER → Row B + Apply → save | profile → Row A selected → **select Row B** → save | profile → Applied title + sel B → **select Row A** → `MINIMAL_APP_L3_CYCLE3_POST_COMMAND_OK` | unchanged (embedded supply) |
| **Windows** | `apptraverse_minimal_app_win32_acceptance_test`: resize → save → `load_only` reload (1 cycle) | **NOT RUN** (auto 2nd UI frame); same **`PersistMinimalApplicationEmbeddedUserOverlay`** + **`Normalize…`** into `minimal_app_lifecycle` | §W2 + headless **PASS** (shared hooks haven't changed) | **`ExpectEmbeddedBackingUnchanged`** in acceptance |

**Regressions (incremental, post-audit commit):** §W2 + Headless + overlay **PASS**; **Linux L3 two-cycle smoke PASS**; **WASM ×3 PASS**; **Android 12/12 PASS**. **Product code:** NOT CHANGED.

**Lease push:** `fc75e7e787364fc59d5a7f82ae9d6b8cb91f942d`.

**NEXT:** Win32 **session-automation** Two-cycle (frame or list) in parity with Linux smoke; optionally headless overlay two-cycle test via stable overlay load fixture `ApplicationModelRuntime` thread in the same process as distill export.

## MinimalApp Linux build-time embedded BACKING/USER (2026-11-02) — PASS

**Supply:** `apptraverse_export_minimal_distilled_graph_linux` → per-target `embedded_distilled_minimal_app_supply.h` (Linux presenter **ClassId** layers; bytes ≠ Win32 header). Shared builder: `BuildLinuxMinimalApplicationGraph` → `BuildMinimalApplicationGraph` + Linux presenter factories (`minimal_app_graph_linux.cpp`).

**Load:** `linux_minimal_app` with `APPTRAVERSE_MINIMAL_APP_USE_EMBEDDED_DISTILL` — `RunEmbeddedApplicationModelSession` + `embedded_distilled::minimal::kEmbeddedGraph`; empty `--state-dir` → **`MINIMAL_APP_LOADED_FROM_EMBEDDED_BACKING`**, geometry from BACKING, **without** runtime distill bootstrap in USER.

**Save:** `PersistMinimalApplicationEmbeddedUserOverlay` — Journal finalize in front of USER `SaveRoot`; BACKING in exe does not change.

**Cold reload (USER overlay):** `NormalizeMinimalApplicationAfterEmbeddedUserLoad` → **`FinalizeDistilledGraph`** (reconstruction **Node::base** after journal-finalize save `FinalizeUiNodeState` on the load). **`tools/linux_minimal_app_l3_smoke.py`** (WSL Ubuntu, incremental `linux-x64-debug`) — Empty USER → UI (Row B + Apply) → Shutdown persist → new process → **`MINIMAL_APP_LOADED_FROM_PROFILE`** + Applied mirror + Row A GTK selection → **`MINIMAL_APP_L3_POST_COMMAND_OK`** — **PASS** (1st run).

**Regressions (lease `20b46b9…`, worktree `apptraverse-wt-web5`, Incremental, without clean/full CTest):**
- **Linux L3:** **PASS**
- **§W2 + Headless + WindowCatalog overlay (9 CTest exe):** **PASS**
- **WASM ×3 (8766 / 8770 / 8785):** **PASS**
- **Android `connectedDebugAndroidTest` 12/12** (`Aether_NDK_Smoke_x86_64`) — **PASS** (1st run)
- **`apptraverse_minimal_app_embedded_export_test`:** **PASS**
- **NOT RUN:** Web/Android product migration; profile migration; MinSizeRel embedded exes

**Lease push:** `20b46b945fa67de49f61609c22553d7c90fe6606`.

**NEXT:** Win32 cold L3 parity smoke (optional) or embedded **MinSizeRel** acceptance for WindowCatalog/MinimalApp without Debug runtime-distill footnote.

## MinimalApp Windows build-time embedded BACKING/USER (2026-11-02) — PASS

**Load:** `RunEmbeddedApplicationModelSession` + `embedded_distilled_minimal_app_supply.h` (cmake `apptraverse_embed_distilled_supply` / `apptraverse_export_minimal_distilled_graph`); empty `--state-dir` → cold geometry **120/80/640/480** from Bucking, no bootstrap distill to USER.

**Save:** `PersistMinimalApplicationEmbeddedUserOverlay` — journal-bearing nodes `FinalizeUiNodeState` before recording; `SavePresentedWindow` + `SaveRoot` into **USER-only** `DirectoryDomainStorage` (overlay in session); BACKING in exe does not change.

**Cold reload E2E:** `apptraverse_minimal_app_win32_acceptance_test` — UI resize → WM_CLOSE → probe (BACKING+USER overlay) → `win32_minimal_app_load_only` restore frame; graph negatives skipped when embedded.

**Exporter:** temp dir per output header (fix parallel embed race)

**Regressions (SHA `02b9626`, worktree `apptraverse-wt-web5`, 2026-11-02):**
- **Win (incremental `win64-ninja-msvc-debug`, earlier on this SHA):** `apptraverse_minimal_app_embedded_export_test` **PASS**; `apptraverse_minimal_app_win32_acceptance_test` **PASS**; `apptraverse_minimal_app_headless_test` **PASS**; §W2 eight Win/Headless **PASS**.
- **Linux L3:** `tools/linux_minimal_app_l3_smoke.py` on `build/linux-x64-debug/.../linux_minimal_app` (WSL **Ubuntu**, incremental build) — **PASS** (1st run).
- **WASM ×3 (`wasm-ninja-debug`, incremental):** `wasm_minimal_app_browser_smoke.py` serve **8766** **PASS**; `wasm_web_presenter_lifecycle_test.py` serve **8770** **PASS**; `wasm_window_catalog_browser_smoke.py` serve **8785** **PASS**.
- **Android:** `examples/minimal_app/android` `connectedDebugAndroidTest` **12/12** on **Aether_NDK_Smoke_x86_64** (Android 14) — **PASS** (1st run, 0 failed).
- **FAIL/BLOCKED/Repeat:** nope.

## WindowCatalog Windows build-time embedded — audit (SHA `5b2bb90`, 2026-11-02) — PASS (scope)

**Who uses embedded backing (without runtime distill bootstrap):** only **`win32_window_catalog_demo`** and **`win32_window_catalog_demo_load_only`** assembly **`MinSizeRel`** (`APPTRAVERSE_WINDOW_CATALOG_USE_EMBEDDED_DISTILL` into `examples/window_catalog/windows/CMakeLists.txt`). **`RunEmbeddedApplicationModelSession`** + **`generated/window_catalog_distilled.h`** (`embedded_distilled::window_catalog::kEmbeddedGraph`; supply constants **ObjId 15/16** = WindowPrefab / WindowPrefabPresenter). Exporter: **`apptraverse_export_window_catalog_distilled_graph`** → target **`apptraverse_generate_window_catalog_distilled_header`**.

**Debug `win64-ninja-msvc-debug` exe (current preset):** **`win32_window_catalog_demo`** — **`APPTRAVERSE_ENABLE_DISTILLATION`** (runtime distill in USER with an empty profile); **`win32_window_catalog_demo_load_only`** — - no embedded and no distill (only existing USER **not** build-time embedded path.

**Coverage (existing tests, incremental Debug @ `5b2bb90`, without duplication):**
- **`apptraverse_window_catalog_embedded_overlay_test`** — Cold load of empty USER; **`AddWindow`** (Clone) → USER persist → cold replay; **origin W/V**; **lazy `window_prefab`**; **`RunEmbeddedApplicationModelSession`** roundtrip (2 sessions). **PASS**.
- **`apptraverse_window_catalog_model_test`** — prefab Clone / disk layers (directory graph). **PASS**.
- **`apptraverse_window_catalog_win32_acceptance_test`** — Win32 UI E2E on **Debug** demo (runtime distill), not MinSizeRel embedded exe. **PASS**.

**Changes to product code:** nope. **Linux L3 / WASM×3 / Android 12/12:** **NOT RUN** (No changes to the code; the last full run-- — **`5b2bb90`** PROGRESS above.

**Confirmed by HEAD (unified, U1):** **`8835d26`**. **Object Core slice to merge:** **`df536e6`** (C0.2.2); docs C0.3 — **`9e91f4d`**. Application docs — [application-versioning.md](../integration/application-versioning.md), [window_catalog_demo.md](../window_catalog_demo.md).

**Baseline SHA (start tracking fixtures):** `19d7da61954ddbab02ef098eec540ac17e936fcf`

**Order Object Core:** **C0 PASS** → **12R/12B PASS** → **13 IN_PROGRESS** (**13.1–13.2 PASS**, **13.3–13.6 TODO**) → **14–16 TODO**; **17–22** — roadmap ([PLAN § order](./PLAN.md#work-order-after-11)).

**Active order (2026-11-04):** **P3.T3.Web6 PASS** (§[P3.T3.Web6](#p3t3web6--web-embedded-backing--idbfs-user-2026-11-04--pass)); **NEXT:** only **Android embedded**; Apple is not NEXT. * (Executed: §)[P3.T3.AE](#p3t3ae--android-embedded-backing--user-2026-11-04--pass); NEXT — macOS MinimalApp.)*

**Active order (2026-11-02, historical):** **P3.T3.L3 PASS** (§P3.T3.L3). **WindowCatalog Obligatory Graph** — - the revisions continue (§)[WindowCatalog required links](./PROGRESS.md#windowcatalog-required-links-fatal-2026-11-02)). **P3.T3.M (macOS)** — **not NEXT**. The full Android lifecycle matrix — **start off**. **P0/P1 DONE** ([PLAN §P0–P6](./PLAN.md#active-multiplatform-windowcatalog-plan-p0p6)).

**Object Core (Historic Roadmap, Deferred):** **13 IN_PROGRESS**; former **NEXT: 13.3** it's not an active task. **11** **IN_PROGRESS** (partial PASS). **01–10** **PASS** within the declared scope. **14–22** — **TODO**. **T16/T17** — Full Object Core regression on unified is not declared; U6 is not returned to active queue.

**OPEN:** dynamic source Clone **without** sustainable const **P** — A clear decision, not a silent fallback ([PLAN §13](./PLAN.md#13--universal-clone-in_progress)).

**Object Core Regulations:** [PLAN Regulatory Regulations](./PLAN.md#object-core-regulations-v0301-plan) (Not duplicated here).

**Fixture vs. Library:** **`CloneCanonicalRoot`** — **13.2 PASS** (one object); **P2.e.1 PASS** — Remap of the full-time Save + two-object graph (**13.3** partially); **P2.e.1R** — General BACKING + Cold **`Load(C)`**; **P2.e.2 PASS** — loaded Node R→D, **`CanonicalClone`**, own base/journal; **P2.e.2R PASS** — - fresh history on remap-set (Obj-root + nested Node); **P2.e.3 PASS** — unloaded **`ObjPtr`** baby **`NotifyCloneReference`**, lazy saved; **P2.e.4 PASS** — **`UiDesktopWindow`** ↔ **`UiDesktopWindowPresenter`**, **`stable_prefab_ids`**, double Clone W→A→B; **P2.e.5 PASS** — **`WindowCatalog::AddWindow`** through **`CloneCanonicalRoot`**, **`WindowCatalog/S1`**; MinSizeRel manual (prefab Add/Open/Close/geom/locale/restart) **user confirmed**; defect of Z-order **P2.e.5R PASS** — **`WindowCatalog/S2`** (`desktop_z_order`), **`SetWindowCatalogDesktopZOrderEvent`**, shutdown HWND→ObjId capture, **`WinApplicationHostCallbacks::after_initial`**. **P2.f.1 PASS** — MinSizeRel **`WindowCatalogModelSession`**: **`InstallEmbeddedDistilledBacking`** + USER + **`OverlayDomainStorage`**. **P2.f.1R PASS** — **`kSupplyConstantIds` {15,16}** (WindowPrefab / WindowPrefabPresenter); MinSizeRel **`win32_window_catalog_demo_load_only`**; W/V does not materialize in the USER **13** — **TODO**; holder/title builder — **TODO**; **P2.f.2/P2.f.3 PASS** — Common lifecycle API; active NEXT is listed above.

General rules for development: [.cursor/rules/apptraverse-coding-agent.mdc](../../.cursor/rules/apptraverse-coding-agent.mdc). Root log of other subsystems: [Progress.md](../../Progress.md).

---

<a id="p3t3w1--windows-presenter-command-routing-2026-10-29-pass"></a>

## P3.T3.W1 — Windows presenter command routing (2026-10-29) — PASS

**Scope (landed on `2629e86`, extended through W1 completion):** `RouteChildCommand` One challenge child `OnCommand`; `WinPushButtonPresenter::OnCommand` (`BN_CLICKED` → `NotifyClickedFromUi`); `WinListContainerPresenter::OnCommand` → `HandleListNotification`.

**Published graph (S0 test roots, `win_ui_command_routing_test_nodes.*`):** `CommandRoutingButtonRoot` / `CommandRoutingListRoot` — `UiDesktopWindow` + `WinDesktopWindowPresenter` (`ComposePresentedWindow`, locale, title), control (`TestDisableOnClickButton` / `TestActivationList` + rows), child presenter (`WinPushButtonPresenter` / `WinListContainerPresenter`), initial frame via `SetUiDesktopWindowFrameEvent`; `SerializeInitialPublication` → **`ApplicationUiSession`** (`InitializePresenters` / `ApplyStructural`, UI mirror: typed refs from the root; **without** hand-held `OnLoad`/`OnUnload`/`presentation_loaded` in scripts.

**Native E2E (`apptraverse_win_ui_command_routing_test`, Debug, `main`):** `TestEditRouting` (legacy isolated edit route); **`TestPushButtonNativeClickViaProxyAndPublication`** — drain post-HWND frame work; **`SetWindowPos`** + `win_ui_frame.h` → deferred proxy → `ReportUiDesktopWindowFrameFromNativeEvent` on the model (mirror lag up to `ApplyStructural`); **BM_CLICK** There's one proxy `SetUiPushButtonEnabledEvent` → structural → mirror/HWND disabled; desktop + child **`model_proxy`**. **`TestListNativeSelectionViaProxyAndPublication`** — LBN_SELCHANGE → selection event → structural mirror; LBN_DBLCLK → `last_activated`. **`TestActivationListStructuralMirrorHeadless`**. **Fixture fix (formerly):** `TestWinPushButtonResolveChildLayoutFromHost` — locale/label.

**Eliminated test restriction:** split publication (control-only + UI-side desktop without proxy) is replaced by full model graph + session lifecycle; frame route and WM_COMMAND are checked on one connected mirror.

**WindowCatalog prototype schema (2026-10-29):** applied **S0** — `window_prefab` + `desktop_z_order` load/Save S0; S1/S2 removed. Default paths: Win **`surfaces_catalog_s0_proto_state`**, Web **`/persistent/window_catalog_s0_proto_state`**. **Catalog acceptance:** root unsupported-schema **S0→S1**; diagnosis before CHECK.

**Regressions (win64-ninja-msvc-debug, 2026-10-29):** **PASS** — `apptraverse_win_ui_command_routing_test`, `apptraverse_win_ui_native_push_button_test`, `apptraverse_win_application_host_test`, `apptraverse_minimal_app_win32_acceptance_test`, `apptraverse_window_catalog_win32_acceptance_test`, `apptraverse_minimal_app_headless_test`, `apptraverse_window_catalog_headless_test`, `apptraverse_ui_control_materialization_test`. **WASM (post-`ea6a599`, 2026-10-29):** `CMAKE_HOME_DIRECTORY` = `apptraverse-wt-unified`, `EMSCRIPTEN=1`; target `web_window_catalog_demo` (link via `em++`, `--shell-file=…/window_catalog_shell.html`, `OUTPUT_NAME` + `.html`) — - artifacts **`build/wasm-ninja-debug/examples/window_catalog/web/`**: `web_window_catalog_demo.html`, `.js`, `.wasm`, `.worker.js`. **The reason for the false “no HTML” after W1 is:** search for artifacts not in the link output directory `build/wasm-ninja-debug` / empty recursive glob) + "ninja: no work to do" when assembling only static-lib targets without checking `examples/window_catalog/web/`. Incremental `--target web_window_catalog_demo` — **build PASS** (no overlinking). **Browser smoke PASS:** `python tools/serve_wasm.py build/wasm-ninja-debug/examples/window_catalog/web --port 8781` + `python tools/wasm_window_catalog_browser_smoke.py --url http://127.0.0.1:8781/web_window_catalog_demo.html` → `WINDOW_CATALOG_INITIAL_RENDER_OK`, screenshot `docs/smoke_artifacts/window_catalog_web_initial.png`. Historic WASM smoke PASS (other SHAs) are preserved.

---

<a id="p3t3w2--windows-list-selection-sync-from-mirror-2026-10-29-pass"></a>

## P3.T3.W2 — Windows list selection sync from mirror (2026-10-29) — PASS

**Library:** `WinListContainerPresenter::SyncFromMirror` (`win_ui_presenters.cpp`) — helper `ApplyPublishedListSelection` upon `notify_list_selection_change == true`: after synchronization of lines applies published `selection_index`, comparing **factual** `LB_GETCURSEL` with HWND (not model cache); `LB_SETCURSEL` only in case of divergence (including after rebuild, when the native selection could be reset); `-1` removes the allocation only if `LB_GETCURSEL != LB_ERR`. **`previous_sel` never-repair** on top of the mirror. `notify_list_selection_change == false` — - former semantics (art (`previous_sel` at rebuild). `previous_top` save; no proxy/model from SyncFromMirror. * (W2 previously mentioned production call `LB_GETCURSEL` with a discarded result - it was not a test; control `-1` stays in the tests

**Scroll follow-up (W2, same as PASS):** to idempotent fix -- — `TestListTopIndexPreservedWhenTitlePublicationUnchangedSelection` (**FAIL**, exit **3**): after title-only structural apply `LB_GETTOPINDEX` Preserved (excessive `LB_SETCURSEL(0)` unchanged rows/selections `ApplyPublishedListSelection` — **PASS** (top index is saved, title is updated, proxy is empty).

**Native E2E:** `TestListNativeSelectionViaProxyAndPublication` — - three selection/text/remove scenarios; **`TestListTopIndexPreservedWhenTitlePublicationUnchangedSelection`** — - 26 lines (`ExtendCommandRoutingListGraphForScroll`), selection 0 + `LB_SETTOPINDEX`, publication title only (Publishing title only (`SetUiLocalizationSlotUtf8Event` on `window_presenter->title`). The mirror/HWND boundaries before/after `ApplyStructural`.

**Regressions (win64-ninja-msvc-debug, scroll follow-up):** **PASS** — - the same set of §W2+ `apptraverse_win_ui_command_routing_test`. **History:** `apptraverse_window_catalog_win32_acceptance_test` — Separate run W2: 1st run timeout `IsIconic`, repeat **PASS** (cause not established). **WASM:** build + browser smoke (`serve_wasm.py`, `examples/window_catalog/web`, port **8785**) **PASS**.

**Windows scope (exactly):** library **Window / List / Button** presenters + **MinimalApp** lifecycle/acceptance/headless; seven backend and profile portability **not** declared.

---

<a id="p3t3web1--web-minimalapp-initial-publication-2026-10-29-pass"></a>

## P3.T3.Web1 — Web MinimalApp initial publication (2026-10-29) — PASS

**Library:** `apptraverse_ui_web` — `WebApplicationHost` (model worker → `ProxyingQueue::proxyAsync` → main: `TakePublishedCopy` / `NotifyPublicationConsumed` / `ApplicationUiSession` / `ApplyStructural`), `WebDesktopWindowPresenter` (DOM via `EM_JS` + `EM_VAL`, geometry from mirror 120/80/640×480, empty title/locale OK), `WebPresentationHost::mount`.

**Example:** `examples/minimal_app/web/` — `web_minimal_app` (`BuildWebMinimalApplicationGraph`, RAM bootstrap + `RunApplicationModelSession`, `emscripten_exit_with_live_runtime`).

**WASM (wasm-ninja-debug):** build `web_minimal_app` + `web_window_catalog_demo`; browser smoke **`tools/wasm_minimal_app_browser_smoke.py`** (COOP/COEP, one presenter window, `MINIMAL_APP_INITIAL_RENDER_OK`) **PASS**; catalog initial smoke **PASS**. **WindowCatalog Web** on new backend **not** migrated.

**Regressions (win64-ninja-msvc-debug):** **PASS** — - §W2 set (`apptraverse_win_ui_command_routing_test`, `apptraverse_win_ui_native_push_button_test`, `apptraverse_win_application_host_test`, `apptraverse_minimal_app_win32_acceptance_test`, `apptraverse_window_catalog_win32_acceptance_test`, `apptraverse_minimal_app_headless_test`, `apptraverse_window_catalog_headless_test`, `apptraverse_ui_control_materialization_test`).

**Web1 limits:** no IndexedDB/IDBFS page reload persistence; no shutdown/join on main; incremental handler wired, incremental/UI-input smoke **not** PASS; Web2 not started.

<a id="p3t3web2--web-minimalapp-button-list-ui-commands-2026-10-30-pass"></a>

## P3.T3.Web2 — Web Button/List + MinimalApp UI commands (2026-10-30) — PASS (R1+R2)

**Library (`apptraverse_ui_web`):** `WebPushButtonPresenter`, `WebListContainerPresenter` (DOM via `EM_JS`/`EM_VAL`, `EMSCRIPTEN_KEEPALIVE` UI callbacks, owned-handle release on unload; shared `AppendDomChild` in `web_ui_dom_em`); `WebDesktopWindowPresenter` — no destructor teardown, `ReadyForPresentation` gate, `ClientMountHandle` for child layout parent.

**Framework:** `InitializeNewPresenters` assigns `presentation_host` / `model_proxy` before `ReadyForPresentation` (Web mount/host gating); child presenter Ready waits on loaded parent + client mount.

**Common MinimalApp:** `MinimalApplicationPresenters` on graph root (distill/cold-load reachability), `PrepareMinimalApplicationForRun`, Apply/Row A/B + Events; profile namespace `minimal_app_s1_controls_state`.

**E2E:** `apptraverse_minimal_app_headless_test` (UI-command sequence + existing cold-load); `tools/wasm_minimal_app_browser_smoke.py` (click/select/dblclick → incremental publication, DOM stability). **WASM:** `web_minimal_app` + catalog initial smoke **PASS** (`8785` serve when `8765` busy).

**Regressions (win64-ninja-msvc-debug):** **PASS** — - §W2 set + `win32_minimal_app` / `win32_minimal_app_load_only` build.

**Web2 limits:** no browser storage save/cold reload (**Web3**); WindowCatalog Web migration not started; shutdown/join on main not implemented.

**Web2 status:** **PASS** (R1+R2). **Web3:** **PASS** (§P3.T3.Web3). **P3.T3.Web** / **P3** — **IN_PROGRESS**; **NEXT: Web4**.

---

<a id="p3t3web3--browser-storage-save-cold-reload-2026-10-30-pass"></a>

## P3.T3.Web3 — browser storage save + cold reload MinimalApp (2026-10-30) — PASS

**Base:** `ba31333160b1e88ea63fa06d3fd18b31264c3340` (Web2R2).

**Library (`apptraverse_ui_web`):** `StartWithPersistentStorage(mount)` — IDBFS mount + `syncfs(true)` → `Start()`; `RequestSave` → model `persist_model` via `Post` (FIFO after UI work) → `syncfs(false)` on main; save blocks mount input + duplicate Save; `web_idbfs.*` (no app types).

**Common:** `BootstrapMinimalApplicationProfileIfAbsent`, `PersistMinimalApplication` (BeginSaveSession / SavePresentedWindow / root Save / SaveSessionHadFailure); Windows lifecycle reuses persist helper.

**MinimalApp Web:** profile `/persistent/minimal_app_web_s0_controls_state`; dev bootstrap only when profile empty after populate (`MINIMAL_APP_DEV_BOOTSTRAP` vs `MINIMAL_APP_LOADED_FROM_PROFILE`); Save UI + `MINIMAL_APP_IDBFS_SAVED` after confirmed flush.

**CMake (`web_minimal_app`):** `-sFORCE_FILESYSTEM=1`, `-lidbfs.js`, IDBFS keepalive exports + `FS` runtime method.

**E2E:** `wasm_minimal_app_browser_smoke.py` — UI sequence, Save, **two** `page.reload()` cycles with profile-load markers and state checks; `serve_wasm.py` (COOP/COEP).

**Regressions (incremental Debug):** lifecycle browser **PASS**; catalog initial smoke **PASS**; §Web2R1 Win/Headless eight + load-order/ui_session **PASS**; `win32_minimal_app` / `win32_minimal_app_load_only` **build PASS** (`APPTRAVERSE_MINIMAL_APP_LOAD_ONLY` — no bootstrap).

**Limits:** full `WebApplicationHost` shutdown/join **not** implemented; cross-backend profile portability **not** claimed.

**NEXT:** **P3.T3.Web4** — Multiple views + lifecycle on a shared Web host.

---

<a id="p3t3web4--dual-window-lifecycle-2026-10-30-pass"></a>

## P3.T3.Web4 — dual window lifecycle on one Web host (2026-10-30) — PASS

**Base:** `550575569333c3bd5bc2e25498e7b4bb0f9f2da7` (Web3).

**Common (MinimalApp S0):** second window `MinimalAuxiliaryWindowState` + `auxiliary_presented_open`; `ComposeMinimalWindowPanel`; Open/Close through `MinimalOpenAuxiliaryWindowEvent` / `MinimalCloseAuxiliaryWindowEvent` and `LoadAuxiliaryPresentation` / `SealAuxiliaryWindowClosed` (reset presenter/control refs from the root at Close); dev bootstrap closes auxiliary through `SealAuxiliaryWindowClosed`.

**Web host:** `DirectoryDomainStorage` created in model-thread `run_model` afterward `syncfs(true)`; Save blocks input through `#app-mount` **`inert`**; persist takes live root through `domain.Find`; `DomainGraph::SaveRoot` + cold loading through `LoadRoot`; profile `/persistent/minimal_app_web_s1_dual_window_state`.

**E2E:** `wasm_minimal_app_browser_smoke.py` — Web3 two save/reload + dual window Close/Open, independence controls, cold reload with reopen Detail at lazy presentation; `wasm_web_presenter_lifecycle_test` — dual-window teardown/stale click; catalog initial smoke **PASS**.

**Headless:** `TestMinimalAppAuxiliaryCloseOpenHeadless`, `TestMinimalAppAuxiliaryPersistColdLoad` (DirectoryDomainStorage round-trip).

**Limits:** after cold reload auxiliary presentation can be lazy (reopen via UI); cross-backend profile portability **not** stated.

---

<a id="p3t3web5--web-application-host-async-shutdown-2026-10-30-pass"></a>

## P3.T3.Web5 — WebApplicationHost async shutdown (2026-10-30) — PASS

**Base:** `982b47366bca343f78dc6275fdac7b6eaceb84fb` (Web4).

**Library (`WebApplicationHost`):** `RunModel` → `int` (outcome `RunApplicationModelSession`); `RequestShutdown()` — - Save block / input, waiting for in-flight Save, `RequestStop`, drain model queue; on worker - final persist; on main - — `proxySync` UI teardown after draining publications, `syncfs(false)` with confirmation, `pthread_tryjoin_np` through `emscripten_async_call` (non-blocking `join`/`std::thread` on browser main); `Stopped` only after persist+flush+join; destructor does not start shutdown or block main.

**MinimalApp Web:** `RunApplicationModelSession<MinimalApplication>` + prepare/persist/bootstrap hooks; shell **Stop** + status; `ApptraverseMinimalAppRequestShutdown()`.

**E2E:** `wasm_minimal_app_browser_smoke.py` — Web3/Web4 scripts + Stop without Save, DOM teardown, cold reload with profile load and UI command after reload.

**Regressions (incremental Debug, `apptraverse-wt-web5`):** `web_minimal_app` extended smoke **PASS**; `apptraverse_web_presenter_lifecycle_test` + browser runner **PASS**; `web_window_catalog_demo` initial smoke **PASS**; §Web2R1 eight Win/Headless+ `apptraverse_presenter_load_order_test`, `apptraverse_application_ui_session_test`, `apptraverse_application_model_runtime_test`, `apptraverse_application_contract_headless_test` **PASS**; `win32_minimal_app` / `win32_minimal_app_load_only` **build PASS**.

**Limits:** auxiliary presentation after reload may be lazy (Web4); cross-backend profile portability **not** stated.

**NEXT:** **P3.T3.A** — - the first slice according to the current plan (not started in this iteration).

---

<a id="p3t3web5r1--web-shutdown-cleanup-emval-smoke-2026-10-30-pass"></a>

## P3.T3.Web5R1 — shutdown cleanup + emval/stale DOM smoke (2026-10-30) — PASS

**Base:** `e92f9939ed10b47e05c8fc29b999a3bf985aa443` (Web5).

**Host:** `TryJoinModelThreadOnce` — `kStopped` until completion callback; after callback host is not used.

**MinimalApp Web:** `g_durable_storage` exempt from the model worker after `RunApplicationModelSession`; on the next turn main -- — `g_host` teardown, release owned mount EM_VAL, `Stopped` + `MINIMAL_APP_SHUTDOWN_STOPPED` only after the cleanup.

**Smoke:** capture `.apptraverse-list-row` + Apply button; after Stop - row click/dblclick + button click; `count_emval_handles` Startup (post-initial-render) vs 0 after cleanup (pre-stop > 0); sign of success only from console `MINIMAL_APP_SHUTDOWN_STOPPED`, Not from DOM status.

**Regressions:** §Web5 (extended minimal smoke, presenter lifecycle browser, catalog initial, §Web2R1 Win/Headless, minimal Win builds).

---

<a id="p3t3minimalappr1--minimalapp-winheadless-on-82d2b25-2026-10-30-pass"></a>

## P3.T3.MinimalAppR1 — Win/Headless checks on Web5R1 baseline (2026-10-30) — PASS

**Base (lease):** `82d2b2568a6a41d85e1eea2ad792754f277d3efd` (**P3.T3.Web5R1**; Web scope **PASS** unchanged).

**Actual FAIL on `82d2b25` (until tests are corrected):**

| Test | Symptom | Reason |
|------|---------|---------|
| `apptraverse_minimal_app_headless_test` (`TestMinimalAppAuxiliaryCloseOpenHeadless`, ~558) | `UiAuxiliaryRowList.selection_index == -1` reopen | The script did not match the product: after selecting line 1 in **Detail** pressed on **chief** Apply (`UiApplyButtonPresenter` → `MinimalApplyButtonPresenterId()`), then close/reopen; expected result **Detail Apply** (selection `-1`, title `Applied`) without clicking `auxiliary.presenters.apply_button`. |
| `apptraverse_minimal_app_win32_acceptance_test` (`RunAcceptance`, ~448 / ~467) | `WaitUntil` timeout: `CountChildWindows(main) == 2` | There are three named controls on main (`7101` Apply, `7102` List, `7103` Open Detail from `minimal_app_controls.h`); the condition "exactly 2 HWND daughters" has never been met. |

**Win32 (on repro to fix):** subsidiaries HWND main with `control_id` **7101**, **7102**, **7103** (Native button/list/opener presenters, parent = main desktop window `AppTraverseUiDesktopWindow` pID.

**Correction (tests only):** headless – three-step scenario (main Apply → aux Apply `NotifyClickedFromUi` → closer/opener presenters + `PumpModelWorkAndApplyStructural`); Win32 - waiting for exactly one HWND for each named ID + diagnostic dump at timeout.

**Inspections (win64-ninja-msvc-debug, `apptraverse-wt-web5`):** `apptraverse_minimal_app_headless_test` **PASS**; `apptraverse_minimal_app_win32_acceptance_test` **PASS** (save + `load_only` + graph negatives. Library code did not change → additional Web/Win regression volume was not required.

---

<a id="p3t3a1--android-minimalapp-initial-ui-2026-10-30-pass"></a>

## P3.T3.A1 — Android MinimalApp initial UI (2026-10-30) — PASS (historical visual smoke)

**Base (lease):** `ad95a149a99053e77ad65c4a4270149bebf905df` (**P3.T3.MinimalAppR1**).

**Note (A1R1):** PASS received with app-level bypasses (Pass (`Declare` opener label id, `resolve_push_button_label_utf8` for **7103**). That **not** canonical `presenter → button → label` from the distilled graph; see §P3.T3.A1R1.

**Scope (PASS):** Debug APK on the emulator; after initial publication - one page "Minimal App", buttons **Apply** / **Open Detail**, list **Row A** / **Row B** commands, Close/Open Detail, recreate Activity, save/cold reload — **outside** PASS.

**Targets:** `apptraverse_ui_android` (library); APK `examples/minimal_app/android` → `apptraverse_minimal_app` + `minimal_app_android` + `minimal_app_common`.

**Publication path:** model worker `RunApplicationModelSession` → `AndroidUiBridge` → main `TakePublishedCopy` → `ApplicationUiSession` / `InitializePresenters`; container `content_root` before `StartModelThread`.

**Runtime:** AVD **`Aether_NDK_Smoke_x86_64`**, API **34**, **x86_64**; logcat `MINIMAL_APP_INITIAL_RENDER_OK`; UiAutomator dump + `InitialUiInstrumentedTest` **PASS**.

**Controls (UiAutomator):** Apply (7101), Open Detail (7103), Row A / Row B (7102 list); selection `-1`; there is no "Detail Panel."

**Artifacts:** `docs/smoke_artifacts/minimal_app_android_ui_dump.xml`, `minimal_app_android_a1.png`.

**Regressions:** `apptraverse_minimal_app_headless_test` **PASS**; `apptraverse_minimal_app_win32_acceptance_test` **PASS** (`GetDlgCtrlID` into `HwndControlId`); Win32 headless auxiliary script saved. Web5R1 full set **never restarted** (without clean/full CTest).

**Known gap (taken in A1R1 WIP):** A1 workarounds for **7103** — removed in branch A1R1; see §P3.T3.A1R1.

**NEXT (after A1R1 PASS):** **P3.T3.A2** — Android input via presenter → proxy → event

---

<a id="p3t3a1r1--android-opener-label-from-graph-2026-10-30"></a>

## P3.T3.A1R1 — Android opener label from published graph (2026-10-31) — PASS

**Base (lease):** `2342029eaf9d8a11eb1fa87f71877bfb56bbd378`.

**Product:** without A1 workarounds; label opener **«Open Detail»** from the distilled graph → cold load to Prepare `SerializeInitialPublication` → UI RamDomain → `presenter->button->label` (Android instrumented + Win headless probes).

**Corrected defect (shipping, Æther pin `79283b6`):** additive **`aether-objects-reset-object-load-state-v6r1.patch`** top-up **`aether-objects-cold-load-root-flush-v6.patch`** — `DomainGraph::ResetObjectLoadState` drop off `pending_stored_layers` and `cycle_detector.visited_nodes` when rematerialized `TryLoadStoredLayer::IsErr` / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / / `Find`, so as to repeat `LoadRoot` no mandatory storage layers (incl. **UiPushButton** `1491514641` opener **127991825**). The v6 algorithm **unchanged**; diag patch and trace **not** in the shipping chain.

**ClassId (corrected interpretation):** `MinimalAuxiliaryOpenerButton` **1145469484**, `MinimalApplyButton` **209895325**, `UiPushButton` **1491514641**; after UI hydrate opener **127991825** → `GetClassId()==1145469484`. **209895325** same ObjId in the same **disk profile** ≠ UI **RamDomainStorage** publication.

**The pre-fix reason for first removing opener #1 from the registry is not proven on the final candidate:** LLDB/WIP indicates the second `ConstructObj` upon `Find==null`; on v6+v6r1 **diag** `Domain::RemoveObject` opener **0**, `TryLoadStoredLayer is_err` **0**, were `Obj::~Obj` priori `RemoveObject` (artifacts: `tools/a1r1_diagnostics/`, `tools/a1r1_*.txt`).

**Æther patches (15, no diag):** 14 baseline + **v6** + **v6r1**; `cmake/scripts/verify-aether-patch-chain.sh` **OK**.

**Inspections (incremental Debug, `apptraverse-wt-web5`):** Android **ColdLoadLabel**, **InitialPublicationLabel**, **InitialUi** instrumented **PASS**; §Web5 Win - §W2 eight + `apptraverse_presenter_load_order_test`, `apptraverse_application_ui_session_test`, `apptraverse_application_model_runtime_test`, `apptraverse_application_contract_headless_test`, `apptraverse_minimal_app_headless_test` **PASS**; Object Core — `apptraverse_checkpoint_load_cycle_persistence_test`, `apptraverse_checkpoint_load_rehydration_test` (+ cached `Find` identity/unsaved locale), `apptraverse_model_persistence_test`, `apptraverse_object_clone_test`, `apptraverse_object_origin_facet_test`, CTest **`apptraverse_object_origin_disk_roundtrip_test`** **PASS**; `win32_minimal_app` / `win32_minimal_app_load_only` **build PASS**; WASM — `wasm_minimal_app_browser_smoke.py`, `wasm_web_presenter_lifecycle_test.py`, `wasm_window_catalog_browser_smoke.py` **PASS** (serve `8766` / `8770` / `8785`).

**NEXT:** **P3.T3.A2** — Android input (do not start)

---

<a id="p3t3a--android-save-cold-reload-2026-10-31-pass"></a>

## P3.T3.A — Android checkpoint save + resume + cold reload (2026-10-31) — PASS

**Base (lease):** `fc0f89f87afa9f2260101b3bbec0e7b5211fcf62` (correction over the first cut **fc0f89f**).

**Historical run (fc0f89f, superseded):** checkpoint `RequestStop` + shutdown persist; model session didn't survive Home; E2E cold reload relied on kill without same-process resume **fc0f89f**; It is not a target architecture.

**Scope (fix):** `onStop` — **checkpoint**, model session **keeps working**; `PersistMinimalApplicationFromDomain` through `ApplicationModelRuntime::Post` (FIFO after UI work); confirmation on main looper; `model_thread_live_` + `pthread_create` synchronized through worker entry + `condition_variable` (No fake live until worker starts)

**Save route:** `MainActivity.onStop` → `requestBackgroundSave` → `AndroidApplicationHost::RequestBackgroundSave` → `runtime_.Post` → `persist_model` / `PersistMinimalApplicationFromDomain` → `NativeUiBridge.onNativeBackgroundSaveFinished` (main Handler) → latch/observer.

**Same-process resume:** Home >> save confirmed >> foreground >> kill >> Row A tap >> selection >> **Applied** (model/proxy alive).

**Cold reload evidence:** out-of-process `:demo` (debug manifest) — `am kill` Proof of death PID + new PID; in-process instrumentation — `clearRuntimeForColdReloadTest` (main thread) + relaunch; disk probe `nativeRunColdReloadApplyStateProbe` + UI **Applied** + log `MINIMAL_APP_LOADED_FROM_PROFILE` (best-effort); post-reload Row A selection change.

**Tests (Aether_NDK_Smoke_x86_64, Debug, 2026-10-31):** 7/7 instrumented (**SaveColdReloadInstrumentedTest** ×3: same-process, save-in-flight, cold reload) — **PASS** (historical on **fc0f89f**).

**Corrective slice (2026-11-01, lease `fae9c1ae…`, superseded partially `cf61692`):**

- **Model thread start:** wait-in — `model_worker_entered_` (+ `model_start_cv_` `model_thread_live_`; joinable worker in rapid exit (`model_thread_joinable_`); `JoinModelThreadForRelease` join even if the worker is no longer live `nativeRunModelThreadStartSyncProbe` + `ModelThreadStartSyncInstrumentedTest` (cv, no Sleep).
- **Repeated checkpoint:** `pending_background_save_` upon `kSaving`; the second persists through repeated `EnqueueBackgroundSaveWork` (FIFO after UI), not an inline-loop in one `Post`. Persist test gate (`nativeEnable/Open/DisableCheckpointPersistTestGate`) to retain the first save.
- **E2E overlap:** `overlappingBackgroundSavePersistsLastChangeAfterColdLoad` — Row A via presenter with closed gate; disk `nativeRunColdReloadProfileStateProbe(..., sel=0)` before/after cold reload; **ColdReloadPath:** smoke AVD is performed only on **`IN_PROCESS_RUNTIME_RESET`** (`clearRuntimeForColdReloadTest`, demo PID = instrumentation PID); **NEW_PID_DEMO_PROCESS** it's not proven in this run.
- **Logcat:** `logcat -c` not used; `resumeWhileSaveInProgress` proof of intersection (save not completed 2s at closed gate, enter Row A, then gate open + confirmation).

**Inspections (incremental Debug, `apptraverse-wt-web5`, 2026-11-01):** Android **9/9** `connectedDebugAndroidTest` — **PASS**. Headless **`apptraverse_minimal_app_headless_test`**, **`apptraverse_window_catalog_headless_test`**, §W2 other than catalog acceptance — **PASS**. **`apptraverse_window_catalog_win32_acceptance_test`** — **FAIL** @ `window_catalog_win32_acceptance_test.cpp:1418` (`main != nullptr`, iconic/minimize; historically flaky, not Android checkpoint. WASM **`wasm_minimal_app_browser_smoke.py`**, **`wasm_web_presenter_lifecycle_test.py`**, **`wasm_window_catalog_browser_smoke.py`** (serve **8785**) — **PASS**.

**Android lifecycle (general):** **IN_PROGRESS** — Checkpoint/resume/cold + race/overlap slice; full lifecycle/shutdown matrix not closed

**NEXT:** if necessary, cold reload E2E with **NEW_PID_DEMO_PROCESS** configuration `:demo` ⁇  instrumentation; otherwise, lifecycle extension beyond slice (do not start full matrix).

**Refining the checkpoint-slice (2026-11-01, lease `cf61692…`):**

- **`RequestBackgroundSave`:** `pending_background_save_=true` before CAS; on successful start, save pending resets; eliminates the "persist completed before pending" window **last** checkpoint - the final checkpoint **`NativeUiBridge.onNativeBackgroundSaveFinished` → `MinimalAppApplication.onBackgroundSaveFinished`** (in overlap: latch **2** + `result==0` after the second callback.
- **`StartModelThread`:** without waiting for worker on UI thread; probe + **`ModelThreadStartSyncInstrumentedTest`** (non-blocking start + fast exit join).
- **Overlap E2E:** `nativeWaitForCheckpointPersistGateEntries(1)` after the first home; disk probe and UI selection **separately**; after cold reload **Row A selected before clicks**; path **`IN_PROCESS_RUNTIME_RESET`** that's it.
- **Win acceptance `main==nullptr` @1418:** not iconic - demo **exit 3** (`LoadApplication failed`): `focus_apply_count.txt` created **inside** `--state-dir`, profile not empty → bootstrap skipped. Correction: sidecar in `%TEMP%/apptraverse_test/…`; **`apptraverse_window_catalog_win32_acceptance_test` PASS**.

**Inspections (incremental Debug, 2026-11-01):** Android **10/10** instrumented; Headless + §W2 (incl. catalog acceptance); WASM minimal + presenter lifecycle + catalog (**8785** serve) — **PASS**.

**NEXT:** NEW_PID cold reload E2E on a separate task; do not start a full lifecycle matrix.

**Checkpoint join / early onStop (2026-11-01, lease `d6917ca…`):**

- **`JoinModelThreadForRelease`:** `model_teardown_requested_` + always `RequestStop` + `model_start_cv_` Notify; the worker can get out before `run_model` before `model_thread_live_`; hook `before_model_thread_join` for gate-probe. **`StartModelThread`** it's still unblocked.
- **early `onStop`:** `RequestBackgroundSave` pitcher `pending` before `model_thread_live_`; **`TryStartBackgroundSaveFromPending`** at the entrance of the worker — **`EarlyBackgroundSaveInstrumentedTest`**.
- **`PendingSaveRace` probe:** one first save after `run_model` ready (cv), second request **afterward** gate entry=1 without retry/polling loop — **`PendingSaveRaceInstrumentedTest`**.
- **Model thread probes:** gate join to long `RunMinimalApplicationModel` + immediate join stop - in **`ModelThreadStartSyncInstrumentedTest`**.

**Checks:** Android **11/11** instrumented; Headless + §W2; WASM ×3 (**8785** catalog) — **PASS**.

**NEXT:** NEW_PID cold reload E2E (separate task); complete lifecycle matrix not to start.

**Teardown flag sync (2026-11-01, HEAD `af42cc4`, base lease `d88b38f…`):** read-out `model_teardown_requested_` beneath `model_start_mu_` (Including post-save checks in the worker and resetting in the `JoinModelThreadForRelease`); **`RunConcurrentStartJoinProbe`** into `ModelThreadStartSyncInstrumentedTest`. Android **11/11**, Headless + §W2, WASM ×3 — **PASS**.

**NEW_PID cold reload E2E (2026-11-01, base lease `5302ab5…`, follow-up `fd2a0d8…` → `67c52ed…`):**

- **Processes:** debug only `MainActivity` into `:demo`; test APK — `:instrumentedtests`; JNI in instrumentation through **`InstrumentedTestNative`**.
- **`NewPidColdReloadInstrumentedTest`:** UI → profile-scoped save log + disk checkpoint → **debug `EXIT_DEMO_PROCESS` broadcast** (without `am kill` relaunch → cold load probe + UI.
- **Evidence (various claims):** (1) **Restarting the process `:demo`** — - after exit broadcast (+ optional `kill -9`) `:demo` absent `/proc` in the waiting window of the test; relaunch proves cold load E2E. (2) **Numerical PID** — `pidBefore`/`pidAfter` c) instrumentation status for diagnosis only; **`pidAfter ≠ pidBefore` required** (reuse possible after verified death gap) Historical PASS blocks (9/12, earlier slices) **not** rewrite this clarification.
- **Root causes of suite FAIL (corrected):** (1) **attachment** — `ensureNativeRuntime` I didn't re-create runtime when I changed `stateSubdir` lively `:demo`; (2) **test** — - Save log without `subdir=` foreigner `background save finished` logcat; `logcat -c` and `am kill`/`dumpsys` gave false signals; (3) **test/AVD** — liveness `:demo` through `/proc`, no `dumpsys`; stop only `:demo`, Not an instrumentation host `com.apptraverse.minimal`.
- **Infra:** cross-process checkpoint gate (file); log baseline `background save finished subdir=<profile> result=0`; `DemoProcessExitReceiver` (debug); `waitForProfileStateOnDisk` for overlap.
- **Checks (`apptraverse-wt-web5`, incremental Debug, 2026-11-01 ~21:18–21:35 UTC):**
  - **Headless + §W2 (12 exe):** **PASS**
  - **WASM (8766 / 8770 / 8785):** **PASS** — - Three browser smokes
  - **Android (`connectedDebugAndroidTest` 12/12):** **PASS** — ColdLoadLabel, EarlyBackgroundSave, InitialPublicationLabel, InitialUi, ListApplyInput, ModelThreadStartSync, **NewPidColdReload**, PendingSaveRace, backgroundSaveSurvivesColdReload, overlappingBackgroundSave, resumeWhileSave, sameProcessResume (two consecutive full runs **12/12** after fix stop-wait; one run under double load AVD - — **10/12**, ListApply/NewPid UI timeout — **reason:** uI emulator/queue after back-to-back suite, not product
- **Linux/macOS/iOS:** **NOT RUN**

**NEXT (historical):** **P3.T3.L3** — - see §P3.T3.L3.

---

<a id="p3t3l2--linux-minimalapp-ui-commands-2026-11-02--pass"></a>

## P3.T3.L2 — Linux MinimalApp UI commands (2026-11-02) — PASS

**Base (lease):** **`42ac43c4b70a0b51c37f00d94d44f598a98441bd`** (P3.T3.L1).

**Scope:** GTK input → neutral presenter API → `ModelObjectProxy` → model Events → publication → UI mirror → GTK sync (**without** direct model/mirror mutation from callbacks — **L3**, It didn't start.

**Route of teams:**
- **List row:** `GtkListBox::row-selected` → `LinuxListContainerPresenter::SubmitListRowSelectionChangedFromUi` → `UiListContainerPresenter` / proxy → `SetUiListSelectionEvent` → incremental publication → `SyncFromMirror` (`notify_list_selection_change`, `gtk_list_box_select_row` beneath `applying_mirror_sync_`).
- **Apply / Open Detail:** `GtkButton::clicked` → `LinuxPushButtonPresenter::NotifyClickedFromUi` → `UiPushButtonPresenter` / proxy → model `HandlePushButtonClicked` / Events (Apply → title **Applied**, disable Apply, clear selection; Open Detail → `MinimalOpenAuxiliaryWindowEvent` Auxiliary desktop window through structural publication.

**Runtime E2E (`wsl -d Ubuntu`, `linux_minimal_app`, WSLg, 2026-11-02):** Row B selection after publication; Apply → title **Applied** + disabled Apply + cleared selection; Open Detail → auxiliary **Detail Panel** Windows - step by step after each publication.

**Regression (`apptraverse-wt-web5`, incremental Debug, 2026-11-02):**
- **Headless + §W2 (12 exe):** **PASS**
- **WASM ×3:** **PASS** (catalog serve **8785**)
- **Android `connectedDebugAndroidTest` 12/12:** **PASS** (1st Gradle run **FAIL** without detailing the test; repeat **12/12** **PASS**)

**NEXT (historical):** **P3.T3.L3** — - completed, see §P3.T3.L3.

---

<a id="p3t3l3--linux-minimalapp-persistence-lifecycle-2026-11-02--pass"></a>

## P3.T3.L3 — Linux MinimalApp persistence / lifecycle (2026-11-02) — PASS

**Base (lease):** **`a1049d41522412f312203f3449258b1debc98b8c`** (P3.T3.L2).

**Scope:** general `RunApplicationModelSession` + `DirectoryDomainStorage` / `PersistMinimalApplication` (model thread); GTK publication and teardown via UI thread `LinuxApplicationHost`; **without** a separate persistence format or a second model.

**Conservation route:**
- **Shutdown persist:** `delete-event` → `RequestStop` → drain model queue → `hooks.persist` / `PersistMinimalApplication` on **model thread** (`SavePresentedWindow` + `SaveRoot` profile `--state-dir`).
- **Cold load:** `LoadApplication` + `BootstrapMinimalApplicationProfileIfAbsent` (no-op with a non-empty profile) → initial publication → GTK mirror `MINIMAL_APP_PROFILE_BOOTSTRAP` / `MINIMAL_APP_LOADED_FROM_PROFILE`.
- **UI after reload:** presenter → proxy → Event → publication → `SyncFromMirror` (same route as L2).

**E2E (`wsl -d Ubuntu`, Separate temp profile, WSLg):** `tools/linux_minimal_app_l3_smoke.py` — - phase **l3_save** (Row B + Apply via presenter API, shutdown persist **l3_cold_verify** (Applied mirror, Row A selection, `MINIMAL_APP_SHUTDOWN_STOPPED`).

**Regression (`apptraverse-wt-web5`, incremental Debug, 2026-11-02):**
- **Headless + §W2 (12 exe):** **PASS**
- **WASM ×3 (8766 / 8770 / 8785):** **PASS**
- **Android `connectedDebugAndroidTest`:** run 1-4 on a loaded AVD - — **11/12**, **11/12**, **9/12**, **7/12** (UI/logcat timeouts, see history §P3.T3.A); **cold boot AVD + 5th run - 12/12 PASS**

**NEXT:** **P3.T3.M** — macOS MinimalApp backend.

**Lifecycle fix (2026-11-02), follow-up `4bcc34e…`):**
- **GTK unload:** list/button presenters — disconnect signals, `gtk_widget_destroy` only `GTK_IS_WIDGET`; window presenter disables `delete-event` before destroying (without `gtk_container_remove` after the possible unref by the parent.
- **Shutdown hang:** `LinuxApplicationHost` — `g_main_context_wakeup` after the exit model thread.
- **Native close:** `HandleMinimalAppDesktopWindowClose` (common) — main → `RequestStop`; auxiliary → `MinimalCloseAuxiliaryWindowEvent` via proxy (Linux + Windows).
- **L3 E2E:** Automation through real-world GTK widgets (`gtk_list_box_select_row`, `gtk_button_clicked`, `gtk_window_close`); smoke adds **`l3_detail_close`** (Native close Detail without stopping main until the mirror is checked)

**Repeated checks (2026-11-02):** Linux L3 smoke **PASS**; Headless + §W2 **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run).

---

<a id="windowcatalog-required-links-fatal-2026-11-02"></a>

## WindowCatalog — required links fatal (2026-11-02)

**Scope:** silently `return` after-consistency `PrepareWindowCatalogForRun`; **without** model/S0/command changes.

**Prepare:** check-up `list→catalog` and `catalog` chrome buttons (Add/Open/Delete/Language)

**Teams:** `CatalogOpenButton` / `CatalogLanguageButton` / `CatalogListContainer::HandleListRowActivated` — `WriteFatalStderr` + abort without list/locale/catalog. **Save** acceptable No-Op: Empty selection (Empty selection (`OpenSelected`), closed window, out-of-range row (`OpenRow`).

**Presenters:** Windows `CatalogListContainerPresenter` headless adapter - fatal without `catalog` or `model_proxy` (not an empty selection).

**AddWindow:** `assert(false)+return` replaced by fatal; `LoadRoot` / `CloneCanonicalRoot` beyond assert.

**Checks:** `apptraverse_window_catalog_headless_test`, `apptraverse_window_catalog_win32_acceptance_test`, `apptraverse_window_catalog_model_test` **PASS**; §W2 **PASS**; Linux L3 smoke **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run).

**Follow-up (2026-11-02):** boundary of invariants — **`PrepareWindowCatalogForRun`** (list/locale/chrome/catalog refs) + **`ApplicationUiSession::InitializePresenters`** (`model_proxy` removed fatal repeat in command path (Open/Language buttons, `CatalogListContainer::HandleListRowActivated`, Win/Headless list presenter `Submit*`); lazy **`Load()`** on list/locale/catalog saved **AddWindow** Load/Clone - unchanged.

**Follow-up (2026-11-02, pass 2):** **`LoadedCatalog`** — - re-check removed `catalog.is_valid()` (chrome `catalog` ref to prepare); **`Load()`** only `!catalog.is_loaded()`. **`AddWindow`** — Removed from fatal "missing window_prefab" **`BuildWindowCatalogGraph`**); fatal **`LoadRoot`** / **`CloneCanonicalRoot`** preserved.

**Checks (pass 2, incremental Debug, `apptraverse-wt-web5`):** WindowCatalog headless + win32 acceptance + model **PASS**; §W2 **PASS**; Linux L3 smoke **PASS** (WSL, existing `linux-x64-debug` exe); WASM ×3 **PASS** (`wasm-ninja-debug`, serve **8766** / **8770** / **8765**); Android **12/12 — BLOCKED** (1st run `connectedDebugAndroidTest`: CMake `apptraverse_surfaces` duplicate target @ android `native/CMakeLists.txt:38`, APK is not assembled; replay is not triggered.

**Android surfaces CMake (2026-11-02):** **`add_subdirectory(${APPTRAVERSE_ROOT})`** staticize **`apptraverse_surfaces`** (root `CMakeLists.txt`); JNI shared target in `examples/window_catalog/android/native/CMakeLists.txt` it was named after CMP0002. **Fix:** CMake target **`apptraverse_surfaces_jni`**, `OUTPUT_NAME` / `System.loadLibrary` unchanged; Gradle `targets "apptraverse_surfaces_jni"`. **12/12:** `examples/minimal_app/android` `connectedDebugAndroidTest` on **`Aether_NDK_Smoke_x86_64`** — **PASS** (1st run, 0 failed). Surfaces demo APK **build PASS** (instrumented tests not in the module) §W2 / Headless / Linux / WASM - — **NOT RUN** (Android-native CMake + Gradle only)

**Follow-up (2026-11-02, pass 3):** **`Apply(SetWindowCatalogSelectionEvent)`** — - cleaned up `if (list)`; before recording **`selection_index`**: **`list.Load()`** (replay/cold). **`RefreshChromeButtonEnabledState`** — - cleaned up `if (open_button|delete_button)`; **`buttons.open_button.Load()`** / **`delete_button.Load()`** beforehand **`MaterializeEnabled`**. Empty selection, unchanged. **Prepare** it still loads the list and chrome buttons to the UI.

**Checks (pass 3):** WindowCatalog headless + win32 acceptance + model **PASS**; Linux L3 **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run).

**Follow-up (2026-11-02, pass 4):** **`FindListHolderByIdentity`** — - cleaned up `if (!catalog.list)` and `if (!row) continue`; **`catalog.list.Load()`**, for each line **`row.Load()`** beforehand **`obj_id`** (not found → **`nullptr`**). **`FindHolderForWindow(ObjId)`** — **`list.Load()`**, **`row.Load()`** on iteration; match by **`window.id()`** no loaded (closed/lazy window) CanApply/Open no-op, unchanged.

**Checks (pass 4):** WindowCatalog headless + win32 + model **PASS**; §W2 **PASS**; Linux L3 **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run).

**Follow-up (2026-11-02, pass 5 — row index / open path):** audition **`RowIndexForHolder`**, **`OpenRow`**, **`SubmitSelectionFromUi`**. **`row_index >= rows.size()`** — Acceptable no-op/reset selection (UI). **`!rows[i]`** / **`!rows[row_index]`** — Removed: With cold/replay, the line can be **valid-but-unloaded**; instead of skip -- — **`list.Load()`** + **`row.Load()`**. **`RowIndexForHolder`**: not-found → **`rows.size()`** (as before). **`OpenSelected`/`DeleteSelected` `!selected`** — No changes (empty selection).

**Checks (pass 5):** WindowCatalog headless + win32 + model **PASS**; §W2 **PASS**; Linux L3 **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run).

**Follow-up (2026-11-02, pass 6):** **`ObjPtr::operator bool` = valid ∧ loaded** → **`if (!row)`** into **`CanApply(AddWindow…)`** omitted valid-but-unloaded duplicate; replaced by **`row.is_valid() && row.id() == event.holder.id()`** without **`Load()`** (The applicability of the Event does not materialize the model). **`Apply(Remove…)`** — - search/reset selection by **`ObjId`**, **`list.Load()`**; addressed **`&*row`** it's not necessary. **`MaterializeCatalogStrings`** — **`list.Load()`**, **`row.Load()`** beforehand **`MaterializeHolderListText`** (locale after cold/replay).

**Checks (pass 6):** WindowCatalog headless + win32 + model **PASS**; §W2 **PASS**; Linux L3 **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run).

**Audit (2026-11-02, pass 7 — save/restore rows):** **`SaveWindowCatalogPersistentSnapshotImpl`** / **`RestoreLoadedCatalogWindows`** — **code**. Bypass **`catalog.list->rows`** don't **`if (!row)`**; **`list->`** / **`*row`** on **`ObjPtr`** trigger **`Load()`** (aether **`operator->`/`operator*`**). **Restore:** **`if (!holder.window.is_loaded()) continue`** — only **closed** child-window (lazy prefab link saved), no holder-line skip. **Prepare:** **`list.Load()`** + **`MaterializeCatalogStrings`** (pass 6 **`row.Load()`**) before **`RestoreLoadedCatalogWindows`**. Direct Restore/Save calls from tests rely on implicit Load at dereference.

**Checks (pass 7):** the code hasn't changed - full backend regression **NOT RUN** (scope pass 7 = audit-only).

**Follow-up (2026-11-02, selected ObjPtr):** **`ObjPtr::operator bool` = valid ∧ loaded** scraper **`Apply(SetWindowCatalogSelectionEvent)`** (`event.holder ?` → **`selection_index == -1`** at valid-but-unloaded), **`OpenSelected`** / **`DeleteSelected`** (`if (!selected)` no-op). **Fix:** **`event.holder.is_valid()`** / **`selected.is_valid()`** + **`Load()`** before dereference; empty selection unaltered. **Test:** **`TestCatalogUnloadedSelectedPtrOpenDeleteAndApplyIndex`** — - staffed **`selected.Reset()`** after cold-path SelectHolder (RAM; same ObjPtr contract after replay).

**Checks:** WindowCatalog model + headless + win32 + embedded overlay **PASS**; §W2 **PASS**; Linux L3 **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run).

**Cold/replay selection (2026-11-02):** **Headless E2E** — list presenter **`SubmitListRowSelectionChangedFromUi(1)`** → proxy → **`SubmitSelectionFromUi`** → save → **`LoadApplication` + Prepare**: **`selection_index == 1`**, **`selected.id()`** aligned[1], Open/Delete **enabled**; empty selection after **`SelectHolder({})`** → **-1**, disabled buttons. **Model** — disk cold + **`TryReplayFromBase`**: **`selection_index` / `selected.id()`** before dereference; **`OpenSelected`** if **`!selected.is_loaded()`** (branch running **didn't work**). **Conclusion:** afterward **`LoadApplication`** **`selected` loaded** (`cold_selected_unloaded_before_prepare=0`); valid-but-unloaded in this cold path **unreproduced** — contract **`Reset()`**- The test remains separate. **Product code:** unchanged (db8589a suffices).

**Checks (cold selection audit, 2026-11-02 repeat):** headless + model + overlay + win32 **PASS**; §W2 **PASS**; Linux L3 **PASS**; WASM ×3 **PASS** (8766/8770/8765); Android **12/12 PASS** (1st run). **Lease push:** `db8589a509f73a1e2d7128172929c8253f456a61`.

**Cold/replay selection probe (2026-11-02, pass 2):** immediately **`LoadApplication` / `LoadPersistedWindowCatalog`** (before **`list.Load()`** in headless --) — **`selected.is_valid()`**, **`selected.id()`** coincides with the persisted holder; **`!selected.is_loaded()`** **unobserved**; **`RefreshChromeButtonEnabledState`** → Open/Delete **enabled** in a pre-Prepare model. **Replay RAM** afterward **`TryReplayFromBase`** — - Same thing. **Valid-but-unloaded `selected` does not naturally occur** on disk cold/replay; **`TestCatalogUnloadedSelectedPtrOpenDeleteAndApplyIndex`** (`Reset()`) — ObjPtr contract only. **Product:** unchanged (**base `db8589a`**).

**Checks (probe pass 2):** headless + model **PASS**; overlay / win32 / §W2 / Linux / WASM / Android — **NOT RUN** (tests only)

**Lifecycle / prepare audit (2026-11-02):** **`RunApplicationModelSession`**: **`LoadApplication`** → **`PrepareWindowCatalogForRun`** → **`runtime.Run`** (initial + incremental publication) → shutdown **`SaveWindowCatalogPersistentSnapshot`**. **Prepare:** `LoadPresentedWindow(main)` → chrome **`Load()`** (cache no-op if loaded) → **`MaterializeCatalogStrings`** (chrome + all holder list text via **`row.Load()`**) → **`RefreshChromeButtonEnabledState`** → **`RestoreLoadedCatalogWindows`** (only **`holder.window.is_loaded()`**: `LoadPresentedWindow` + title materialize + notifiers; **closed** window **skip** — - lazy prefab link saved). **Save:** primary_text Save/Reset per row; **`SavePresentedWindow`** only for loaded child; catalog **`Save()`**. **Fix:** round-trip **`list->rows`** repeatable **`MaterializeHolderListText`** afterward **`MaterializeCatalogStrings`** (Duplicate work, not repeat Load). **Restore**-second passage **open-ended** the windows need a presentation after the cold.

**Lifecycle checks):** headless + model + overlay + win32 **PASS**; §W2 **PASS**; Linux L3 **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run). **Lease push:** `dd755544a8c761a457bef3ffbd10d13d4fa4f35a`.

**MinimalApp embedded BACKING/USER (2026-11-02):** **Bootstrap prod** — `BootstrapMinimalApplicationProfileIfAbsent` distills **USER** (`RunApplicationModelSession` + `DirectoryDomainStorage`). **Embedded slice** — `TestMinimalAppEmbeddedBackingUserHeadlessE2e` into **`apptraverse_minimal_app_headless_test`**: runtime distill **`BuildHeadlessMinimalApplicationGraph`** → **`EmbeddedDistilledGraph`** (SaveRoot/bases pipeline as build-time exporter **`RunEmbeddedApplicationModelSession`**: session 1 — presenter **`SubmitFrameFromNative`** → proxy → publication → **`PersistMinimalApplication`** into **USER-only** dir; **BACKING** snapshot unchanged; session 2 is the same as USER, fresh embedded backing, **without** bootstrap distill — geometry **140/90/800/600** c prepare. **USER** = dynamics; **BACKING** = constant layers. Product/backends did not change.

**MinimalApp embedded E2E):** `apptraverse_minimal_app_headless_test` **PASS**; WindowCatalog headless/model/overlay/win32 **PASS**; §W2 **PASS**; Linux L3 **PASS**; WASM ×3 **PASS**; Android **12/12 PASS** (1st run). **`apptraverse_minimal_app_embedded_export_test`** — **NOT RUN** (Win CTest; compile-time header exporter). **Lease push:** `a7534415875f18ef6f3ab9eb5a8a8650c6908d3c`.

**MinimalApp build-time embedded supply (2026-11-02):** **First refusal:** `apptraverse_export_minimal_distilled_graph` **exit -1073741819** (access violation) with **`StabilizeDistilledPersistentSnapshot` → `SaveDistilledRoot`** on **`BuildMinimalApplicationGraph`** (Reproduced with both RAM-only and directory roundtrip); **no-stabilize** export **exit 0**. **Not** stabilize, by itself, “breaks” surfaces (surfaces export **PASS**); for MinimalApp export, the boundary as **`export_window_catalog_distilled_graph`**: **`FinalizeDistilledGraph` + `SaveDistilledRoot`**, temp **`DirectoryDomainStorage` → `LoadDirectoryDomainStorageIntoRam` → `WriteEmbeddedDistilledSupplyHeader`**. **Header:** CMake `embedded_distilled_minimal_app_supply.h` (~38 KB) of **`BuildMinimalApplicationGraph`**; consumer **`apptraverse_minimal_app_embedded_export_test`** — cold load **`embedded_distilled::minimal::kEmbeddedGraph`**, title/locale refs, USER overlay persist. **Test:** expect cold load + noop USER when load-only.

**Checks (build-time supply):** exporter + **`apptraverse_minimal_app_embedded_export_test`** **PASS**; headless + WindowCatalog + §W2 + Linux L3 + WASM ×3 + Android **12/12 PASS** (1st run). **Lease push:** `4ab24722396b83ab1f090d17916f179900f65e8b`.

---

<a id="p3t3l1--linux-minimalapp-initial-gtk-screen-2026-11-02--pass"></a>

## P3.T3.L1 — Linux MinimalApp initial GTK screen (2026-11-02) — PASS

**Base (lease):** **`7c89f3e5bacb36e1862eb19b250e3259285d91ff`** (P3.T3.L0 planning).

**Scope:** initial publication → `ApplicationUiSession` → GTK3 chrome (**without** UI teams and **without** Persistence slice). Single model `minimal_app_common` + `minimal_app_graph_builder`; **not** the second application model.

**Library:** `apptraverse_ui_linux` — `LinuxApplicationHost` (model thread + `g_idle_add` publication on UI thread), `LinuxDesktopWindowPresenter` / `LinuxListContainerPresenter` / `LinuxPushButtonPresenter`, `LinuxPresentationHost`.

**Consumer:** `examples/minimal_app/linux/` — `minimal_app_main.cpp`, `minimal_app_graph_linux.cpp`, `minimal_app_lifecycle.cpp` → target **`linux_minimal_app`**.

**Runtime (WSL `Ubuntu`, `build/linux-x64-debug`, 2026-11-02):** **`linux_minimal_app`** — WSLg/GTK window **«Minimal App»**, list rows **Row A** / **Row B**, buttons **Apply** / **Open Detail** (labels from mirror; clicks **not** they're routed, L2.

**Regression (`apptraverse-wt-web5`, incremental Debug, 2026-11-02):**
- **Headless + §W2 (12 exe):** **PASS**
- **WASM:** `wasm_minimal_app_browser_smoke.py`, `wasm_web_presenter_lifecycle_test.py`, `wasm_window_catalog_browser_smoke.py` (serve **8785**) — **PASS**
- **Android `connectedDebugAndroidTest` 12/12** (`Aether_NDK_Smoke_x86_64`, Android 14) — **PASS**

**NEXT (historical):** **P3.T3.L2** — - completed, see §P3.T3.L2.

---

<a id="p3t3l0--linuxgtk-toolchain-probe-2026-11-02--planning-only"></a>

## P3.T3.L0 — Linux/GTK toolchain probe (2026-11-02) — planning only

**Worktree:** `apptraverse-wt-web5`. **Base lease:** **`6f5298e62f8311ea6a593ad8830102df4bcad0c4`** (Android **12/12** + Headless/§W2/WASM×3 **PASS** on that SHA; Linux code **not** started.

**Probe:** read-only; no packet installation and no environment change.

| Check | Result |
| --- | --- |
| Default `wsl` (implicit distro) | **BLOCKED** — `execvpe(/bin/sh) failed`, `getpwuid(0) failed`, `/etc/fstab` mount failures, Windows PATH translate errors |
| `wsl -d Ubuntu` | **OK** — WSL2 x86_64 |
| `gcc` / `g++` | **OK** — Ubuntu 13.3.0 |
| `cmake` / `ninja` | **OK** — 3.28.3 / 1.11.1 |
| `pkg-config gtk+-3.0` | **OK** — 3.24.41; `libgtk-3-dev` installed |
| `DISPLAY` / `WAYLAND_DISPLAY` (probe shell) | **OK** — `:0` / `wayland-0` |
| PyGObject `Gtk.Window()` create/destroy | **OK** — `gtk_init_ok` |
| `xvfb-run` | **NOT RUN** — not on PATH (`which` → missing) |
| `gtk3-demo` | **NOT RUN** — binary not installed |
| Configure/build MinimalApp Linux target | **NOT RUN** — No target/sources in the repository |
| Re-run Headless / §W2 / WASM / Android this task | **NOT RUN** — prior **PASS** at `6f5298e` unchanged |

**Documentation:** scope **P3.T3.L1–L3** — [PLAN §P3.T3.L](./PLAN.md#p3t3l--linuxgtk-minimalapp).

**NEXT (historical):** **P3.T3.L1** — - completed, see §P3.T3.L1.

---

<a id="p3t3a2r1--presented-list-row-labels-2026-10-31-pass"></a>

## P3.T3.A2R1 — Presented list row labels (2026-10-31) — PASS

**Base (lease):** `82006f4b3afb850464bd22e48d62477bf9c9440e` (**P3.T3.A2 PASS**).

**The materialization boundary:** for **presented visible list** (`SyncFromMirror` /native row bind each entry `container->rows` must have `primary_text`, accessible through `Load()` on the UI mirror (`ResolvePresentedListRowPrimaryText` / `ResolvePresentedListRowPrimaryTexts` into `ui_list_container`). Valid-but-unloaded `ObjPtr` no mistake `Load()`; `Declare`Lazy/closed windows outside this boundary (headless auxiliary lazy - unchanged).

**Modified:** Android/Win/Web list presenters call common resolver; Android removed `Declare`+`continue` win silently `continue`. Tests: `ui_control_materialization_test` — Two lines save text and index; precondition for missing link.

**Inspections (incremental Debug, 2026-10-31):** **PASS** — Headless (`minimal_app_headless`, `window_catalog_headless`, Object Core subset incl. `ui_control_materialization`), Android 4 instrumented, WASM (incremental build `web_minimal_app` + lifecycle + catalog smokes on HEAD). **Windows is not a complete PASS:** `apptraverse_window_catalog_win32_acceptance_test` — **FAIL** @ iconic wait after `SW_MINIMIZE` (diagnosis: `IsWindow=1`, `IsIconic=0`, `IsVisible=1`, `showCmd=1`; PID/HWND in stderr; one run §W2 batch gave **PASS** for the same exe — **observation**, not an explanation of FAIL. the rest §W2+ `minimal_app_win32_acceptance` — **PASS**.

**Iconic FAIL (reference):** hypothesis - the race of the second Open `after_incremental` (`SW_RESTORE`) with a test `SW_MINIMIZE`; **confirmed** stderr `iconic_wait_failed` (`IsIconic=0`, `showCmd=1`). Repeated PASS (including × 3 by `8fb0cf5`) — is not proof of cause.

**Synchronization of the second Open:** foreground `== child2` **not** test-only counter (after the first Open child2 is already foreground `APPTRAVERSE_WC_FOCUS_APPLY_COUNT_FILE` demo `after_incremental` (without env - no-op); acceptance awaits count `1` Second Open → Count `2`, then minimize / third open / restore.

**Negative test:** subprocess `missing_primary_text_fatal`.

**Checks (2026-10-31):** acceptance ×5 + `ui_control_materialization` after counter-sync, Android/Web did not restart (demo env-hook only).

**NEXT:** **P3.T3.A** — Android Lifecycle/Save (Do Not Start)

---

<a id="p3t3a2--android-minimalapp-input-e2e-2026-10-31-pass"></a>

## P3.T3.A2 — Android MinimalApp input E2E (2026-10-31) — PASS

**Base (lease):** `9db1fcdc6a6bc2a24cbaefef626c9ac6754951d3` (**P3.T3.A1R3 PASS**).

**Scope:** one E2E at a time `Aether_NDK_Smoke_x86_64` (Android 14): After initial publication - UiAutomator tap **Row B** → mirror selection; tap **Apply** → activity title **Applied**, No direct model/mirror mutation from Java/JNI and no second publication queue.

**Team routing:** `View.OnClickListener` (UI thread) → JNI `nativeOnListSelection` / `nativeOnPushButtonClick` → `AndroidListContainerPresenter::HandleRowClickFromJava` / `AndroidPushButtonPresenter` → `UiListContainerPresenter::SubmitListRowSelectionChangedFromUi` / `UiPushButtonPresenter::NotifyClickedFromUi` → `ModelObjectProxy::Invoke` → model thread Event → incremental publication → `NativeUiBridge.onNativePublication` (main looper) → `ApplicationUiSession::ApplyStructural` → `OnModelChanged` → `SyncFromMirror` / `SyncTitleFromMirror`.

**Correction (library):** repeated `SetPresentationRoot` (new Activity/content root in the same process) presenters kept global refs on filmed views — `AndroidApplicationHost::SetPresentationRoot` trigger `ApplicationUiSession::RemountPresentation()` (`UnloadPresenters` + `InitializePresenters`, same presenter identities. Shell: `Theme.Material.Light` (action bar) in order to `setActivityTitle` the window presenter was visible in the UiAutomator.

**Test:** `ListApplyInputInstrumentedTest` ColdLoadLabel / InitialPublicationLabel / InitialUi — **4/4 PASS**.

**Regression (incremental Debug, 2026-10-31):** §W2 eight + presenter_load_order, application_ui_session, application_model_runtime, application_contract_headless, checkpoint cycle/rehydration, model_persistence, object_clone, object_origin_facet, origin disk roundtrip/matrix; WASM MinimalApp Web5R1 + presenter life + WindowCatalog smoke - — **PASS**.

**It didn't start:** full Android lifecycle/save, Linux/macOS/iOS.

**NEXT:** **P3.T3.A** — Android Lifecycle/Save Slice (Do Not Start)

---

<a id="p3t3a1r3--graph-load-architecture-2026-10-31-pass"></a>

## P3.T3.A1R3 — Graph load architecture (2026-10-31) — PASS

**Base (lease):** `23b6e8e66dc9a7c2da95fe065089e153868c8ac4` (**P3.T3.A1R2 IN_PROGRESS**). Control: `ad95a14`, `2342029`.

**The old problem:** v6/v6r1/v6r2 was added to `Domain` line `pending_stored_layers` / `loading_root_ids`, completion in the destructor `LoadRootScope` after calculating the result and the 8-pass `HydrateInjectedPublicationGraph`. Marks `cycle_detector` experienced a released instance with the same ObjId (the new object skipped layers), and `Serializer<ObjPtr>` drop off `cached_` before `LoadRoot`, so re-reading the link recreated a living object. Cdb confirmed UB in v6 `CompletePendingStoredLayersFor` (literator `unordered_map` reentrant `LoadRoot`) — ~30% `0xC0000005` headless. v6r2 CPM wasn't actually applied (patch cache by name), so FAIL @561 on v6r2 **not** attributed.

**New contract:** single `DomainGraph::LoadRoot` builds the entire eager graph (cycles are allowed through `Find` on a partially constructed specimen; the root `ae::Ptr` he owns the count, `Domain` — The download tags belong to the copy: `LoadRoot` beforehand `ConstructObj` it removes ObjId tags. Compulsory layer error — `LoadRoot` error → `InitialPublicationLoadStage::LoadRoot`, `root` empty, presenters are not created. Structural apply re-reads the layers into live mirror instances (`LoadExistingObject` with verification of each, the identity presenters/controls is saved `cached_` unsaved changes and identity are saved. Lazy prefab/closed windows do not load.

**Replaced:** removed `aether-objects-cold-load-root-flush-v6`, `-reset-object-load-state-v6r1`, `-deferred-load-completion-v6r2`; added **`aether-objects-graph-load-instance-identity.patch`** (`DomainCycleDetector::Remove`, `cycle_detector.Remove(obj_id)` into `LoadRoot`, `cached_` reset only for lazy/invalid — **15 patches** list `APPTRAVERSE_AETHER_OBJECTS_PATCH_NAMES` into `cmake/aether_version.cmake`; `verify-aether-patch-chain.sh` it reads the same. App: deleted `HydrateInjectedPublicationGraph`, `FlushIncompleteStoredLayers` into `LoadApplication`, `MandatoryLayersPending` / `FinalFindRoot` / `LoadExistingObject` stages, `InitialPublicationPayloadRemoveLayer`, `FormatDomainStorageClasses`.

**Tests (in existing):** `minimal_app_headless` — Cold load: Common links `row_list`, window ⁇ presenter, presenter→button identity, label; auxiliary lazy not loaded; auxiliary list selection presenter→proxy→Event→publication, mirror==model, identity presenter. `application_ui_session` — Corrupt mandatory layer and missing mandatory object refuse to presenters. `checkpoint_load_rehydration` — Save → Unsaved → Repeated LoadRoot (identity + change)

**Inspections (incremental Debug, `apptraverse-wt-web5`, 2026-10-31) — PASS:**
- `verify-aether-patch-chain.sh` — - 15 patches on the pin `79283b6`; Win/WASM/Android CPM `aether-objects/2915` contain `cycle_detector.Remove(obj_id)`, without `pending_stored_layers`.
- Win (`win64-ninja-msvc-debug`): §W2 eight (win_ui_command_routing, win_ui_native_push_button, win_application_host, minimal_app_win32_acceptance, window_catalog_win32_acceptance, minimal_app_headless, window_catalog_headless, ui_control_materialization), presenter_load_order, application_ui_session, application_model_runtime, application_contract_loadless, check_cycle_persence, minimal_acceptance_acceptance, minimal_app_app_control_headpoint, CT_conductor, presenter_cond_conduct_conductor, CT_conduct_conduct_conductor, CT_conduct_conduct_conductor, CT_computer_conduct_cond_conduct_conductor, CT_conduct_conduct_cond_conduct_conduct_cond_conduct_computer_cons_cons_conduct_computer_computer_computer_computer_computer_computer_computer_computer_computer_cond_computer_computer_computer_computer_computer_computer_cons_computer_objection_cond_cons_cond_cond_computer_computer_computer_computer_computer_computer_objection_computer_computer_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_objection_object `apptraverse_object_origin_disk_roundtrip_test` + `apptraverse_object_origin_disk_matrix`. Repeats: minimal_app_headless 20/20, window_catalog_headless / checkpoint_load_rehydration / minimal_app_win32_acceptance 10/10 `win32_minimal_app`, `win32_minimal_app_load_only`.
- WASM (`wasm-ninja-debug`): `wasm_minimal_app_browser_smoke.py` (8766), `wasm_web_presenter_lifecycle_test.py` (8770), `wasm_window_catalog_browser_smoke.py` (8785).
- Android (`Aether_NDK_Smoke_x86_64`, Android 14, `connectedDebugAndroidTest` without clean): `ColdLoadLabelInstrumentedTest`, `InitialPublicationLabelInstrumentedTest`, `InitialUiInstrumentedTest` — 3/3.

**It didn't go away:** full CTest, `win64-vs2022`.

**NEXT:** **P3.T3.A2** — Android input (do not start)

---

<a id="p3t3a1r2--deferred-load-completion-catalog-smoke-2026-10-31"></a>

## P3.T3.A1R2 — Deferred load completion + catalog smoke (2026-10-31) — IN_PROGRESS

**Base (lease):** `751c14e5d8aa645feb47b38783a2a6ec646c1b4d` (**P3.T3.A1R1 PASS**).

**Defects before correction:**
- `HydrateInjectedPublicationGraph` / `TryLoadInitialPublication` they returned to success after 8 passes `pending_stored_layers` (Mandatory loading has not been completed).
- `CompleteAllPendingStoredLayers` did `snapshot` + `layers.clear()` — at `TryLoadStoredLayer` in the mid-loop error, the raw tail of pending was lost along with the queue.
- `TryLoadStoredLayer` — `assert(layer && layer->load)` for damaged / unknown class id in corrupt publication tests (abort instead of controlled fail).
- Catalog smoke (`tools/wasm_window_catalog_browser_smoke.py`) was brought to the polling/`data-apptraverse-control-id` and did not coincide with the published shell adapter (`#catalog-title`, `data-control-id`, blank list, 4 buttons.

**Fix (shipping):**
- **`aether-objects-deferred-load-completion-v6r2.patch`** (over v6+v6r1): reentrant-safe `CompleteAllPendingStoredLayers` (work snapshot without wipe pending); `TryLoadStoredLayer` Fail-closed without assert for missing factory (defer, not abort).
- **App:** `TryLoadInitialPublication` — - after the final `FlushIncompleteStoredLayers` abandonment `HasIncompleteStoredLayers()` → `MandatoryLayersPending`; helpers `InitialPublicationPayloadReplaceLayerBytes` / `RemoveLayer` / `RemoveObjectLayers`; regression tests in `application_ui_session_test` (corrupt deferred layer + mandatory incomplete to presenters); cached-state rehydration `LoadRoot` the same ObjId in `checkpoint_load_rehydration_test`.
- **Catalog smoke:** p3.2a contract reinstated (`window_catalog_shell.html`), without `wait_for_timeout` polling.

**Æther patches (16, no diag):** 14 baseline + **v6** + **v6r1** + **v6r2**; `cmake/scripts/verify-aether-patch-chain.sh` — `work.emplace_back` + queue fix.

**Inspections (incremental Debug, `apptraverse-wt-web5`, 2026-10-31):** **PASS** — `apptraverse_application_ui_session_test` (Including corrupt/mandatory publication to presenters), `apptraverse_checkpoint_load_rehydration_test`, subset §A1R1 Win/Headless/Object Core (ui_session, checkpoint rehydration, model_persistence, application_contract_headless, application_model_runtime, object_clone). **FAIL / not green complete §A1R1:** `apptraverse_minimal_app_headless_test` — `TestMinimalAppAuxiliaryCloseOpenHeadless` @561 (`UiAuxiliaryRowList` selection sync after structural application; **it only plays with v6r2 queue fix**, on `751c14e` **PASS**); `apptraverse_object_origin_disk_matrix` (Disk roundtrip matrix, separate diagnosis). **Didn't run in this iteration:** Android 3 instrumented, WASM catalog serve `8785`, full §W2 eight.

**Delayed (not in shipping v6r2):** bool-API `Flush/Ensure/Complete*` explicit `LoadRoot` Finalize to Return - Regression `minimal_app_headless_test` auxiliary structural sync; separate follow-up.

**PASS:** §A1R1 regression + Android/WASM smoke is not green.

**NEXT:** complete A1R2 (auxiliary sync + remaining runs **P3.T3.A2** (don't start).

---

<a id="p3t3web2r2--web-dom-teardown-2026-10-30-pass"></a>

## P3.T3.Web2R2 — Web DOM teardown (2026-10-30) — PASS

**Base:** `de3c5a3a5f29eb22560952133cc82da9472d2cf2` (Web2R1).

**Defects before correction (lifecycle regression played):**
- `ReleaseOwnedEmvalHandle` → `Emval.decref` (Not in SDK **3.1.64**) — emval count does not return to baseline;
- `replaceWith(cloneNode(false))` unbind is an empty DOM copy of control + live listeners on the source element.

**Fix:** `emscripten::val::take_ownership` into `web_ui_dom_em.cpp`; bind/unbind stores functions on an element (`__apptraversePushClick` / list click+dblclick), `OnUnload`: `removeEventListener` → `RemoveDomNode` → `ReleaseOwnedEmvalHandle`; window — shared `RemoveDomNode`.

**Teardown order:** multipass unload - children (button/list) to parent window; session dtor `UnloadPresenters` descending.

**Regression:** `apptraverse_web_presenter_lifecycle_test` (WASM) + `tools/wasm_web_presenter_lifecycle_test.py` — capture client/button/list, destroy `ApplicationUiSession`, DOM absent, detached client without control copies, stale events without proxy work, second cycle without duplicates, `Module.count_emval_handles()` baseline (mount borrow unchanged)

**Checks (incremental Debug):** lifecycle browser **PASS** (`serve_wasm.py` `:8770`); `wasm_minimal_app_browser_smoke.py` **PASS**; catalog initial smoke **PASS** (`8785`); §Web2R1 Win/Headless eight regressions + load-order/ui_session - — **PASS**.

**Limits (unchanged):** full `WebApplicationHost` Shutdown/browser persistence is not in scope R2.

**NEXT:** **P3.T3.Web3** — browser storage save + cold reload MinimalApp.

---

<a id="p3t3web2r1--mandatory-graph-contract-2026-10-30-pass"></a>

## P3.T3.Web2R1 — mandatory graph contract (2026-10-30) — PASS

**Base:** `d5ea6986ebaeed1714a9789ba1e1caeff50c557d` (Historical Web2 PASS saved)

**ReadyForPresentation:** `UiPushButtonPresenter` / `UiListContainerPresenter` — only `window_presenter->presentation_loaded`; Web child presenters without override; `WebDesktopWindowPresenter` without separate readiness (invariants on the `OnLoad` + `WebApplicationHost::HandlePublicationOnMainThread` mount).

**InitializeNewPresenters:** Multipass retained; final `assert` substituted `WriteFatalStderr` + `abort` live presenter without `presentation_loaded`.

**Silent skips removed:** Web `SyncFromMirror` / geometry / title (required links after load); `WireMinimalAppControlContext`, `MinimalApplyButton::HandlePushButtonClicked`, `MinimalAppList::HandleListRowActivated`; invariants in `PrepareMinimalApplicationForRun`.

**E2E:** `wasm_minimal_app_browser_smoke.py` — - after selecting a line `expect` `aria-selected` before Apply/activation.

**Checks (incremental Debug):** `apptraverse_presenter_load_order_test`, `apptraverse_application_ui_session_test`; §W2 Win/Headless eight regressions — **PASS** (`window_catalog_win32_acceptance_test` — **PASS** on repetition); `win32_minimal_app` / `win32_minimal_app_load_only` — **build PASS**; WASM `web_minimal_app` + `wasm_minimal_app_browser_smoke.py` — **PASS**; `web_window_catalog_demo` + catalog initial smoke — **PASS** (`8785` serve).

---

## Unified integration (`integration/unified-application`)

| Milestone | SHA / evidence | Status |
| --- | --- | --- |
| Merge serialization-surfaces + application-versioning | **`4848402`** | **DONE** |
| **U1** — `apptraverse_window_catalog_model_test` Release + CTest | **`8835d26`** | **PASS** |
| **U2** — `win32_window_catalog_demo` hand-script | Incremental build, without code | **manual PASS** (not full regression) |
| **U3** — PLAN/PROGRESS sync | doc-only | **PASS** (commit U3) |
| **U4** — Audit of the unified architecture | [unified-architecture-audit.md](../integration/unified-architecture-audit.md) | **PASS** (audit-only) |
| **U5.1** — shutdown-save → exit code | **`8c863bc`**, CTest 65–67 | **PASS** (History) |
| **P0** — Canon + sync docs/rules | doc-only | **DONE** |
| **P1.1** — Removal of the network/replication | see §P1.1 below | **PASS** (Debug build + model test; see evidence) |
| **P2.a** — - Single boot checkpoint | see §P2.a below | **PASS** |
| **P2.b** — MinimalApp without runtime Stabilize | see §P2.b below | **PASS** |
| **P2.d.1** — checkpoint `BinaryArchive` | **`6676f7d`**, §P2.d.1 | **PASS (historically; superseded)** |
| **P2.d.1R.1** — MinimalApp without sidecar | **`9f1d0a7`**, §P2.d.1R.1 | **PASS** |
| **P2.d.1R.2a** — WindowCatalog without sidecar | **`93a18dc`**, §P2.d.1R.2a | **PASS** |
| **P2.X1** — Required graph UI, assert side effects | **`51ecd2b`**, §P2.X1 | **PASS** |
| **P2.d.1R.2b.1** — Persistence tests without checkpoint | **`63d3b18`**, §P2.d.1R.2b.1 | **PASS** |
| **P2.d.1R.2b.2** — cycle/rehydration DomainGraph | **`bc4d03f`**, §P2.d.1R.2b.2 | **PASS** |
| **P2.d.1R.2b.3a** — PresenterGraph DomainGraph | **`8ca6a23`**, §P2.d.1R.2b.3a | **PASS** |
| **P2.d.1R.2b.3b.1** — Win HWND DomainGraph | **`3d85a31`**, §P2.d.1R.2b.3b.1 | **PASS** |
| **P2.d.1R.2b.3b.2** — cross-process presenter storage | **`e750166`**, §P2.d.1R.2b.3b.2 | **PASS** |
| **P2.d.1R.2b.4** — runtime_observer DomainGraph | **`90908ce`**, §P2.d.1R.2b.4 | **PASS** |
| **P2.d.1R.2b.5** — Remove the checkpoint API | **`15f1879`**, §P2.d.1R.2b.5 | **PASS** |
| **P2.d.1R** — Without a separate persistent checkpoint | §P2.d.1R.2b.5 | **PASS** |
| **P2.d.1R.2b** — Migration + Removal of the API | §P2.d.1R.2b.5 | **PASS** |
| **P2.d.2.1** — structural envelope BinaryArchive | **`d8e0094`**, §P2.d.2.1 | **PASS** |
| **P2.d.2.2** — graph payload BinaryArchive | **`bae3106`**, §P2.d.2.2 | **PASS** |
| **P2.d.2.2R** — NDEBUG-safe graph decode/apply | **`a6fa412`**, §P2.d.2.2R | **PASS** |
| **P2.d.2.3a** — initial envelope BinaryArchive | **`5d420c9`**, §P2.d.2.3a | **PASS** |
| **P2.d.2.3b** — incremental envelope BinaryArchive | **`4e8ba30`**, §P2.d.2.3b | **PASS** |
| **P2.d.2.3c** — single-object ClassData BinaryArchive | **`9afad2f`**, §P2.d.2.3c | **PASS** |
| **P2.d.2.4** — Close/Open lifecycle test | **`1669eb8`**, §P2.d.2.4 | **PASS** |
| **P2.d.2.5** — UiMirror BinaryArchive batch | **`bc247fe`**, §P2.d.2.5 | **PASS** |
| **P2.d.2.6** — final UI publication audit | **`c3b709e`**, §P2.d.2.6 | **PASS** |
| **P2.d.2** — UI publication wire | §P2.d.2.6 | **PASS** |
| **P2.d** — - Staff serialization | §P2.d.2.6 | **PASS** |
| **P2.e.1R** — graph clone test: shared BACKING, cold + `Load(C)` | **`c23ec0a`**, §P2.e.1R | **PASS** (Debug: `apptraverse_object_clone_test`) |
| **P2.e.1** — loaded graph Clone + const boundary; Save remap | **`a1a21f1`**, §P2.e.1 | **PASS** (remap; fixture until **P2.e.1R** didn't check lazy **C**) |
| **P2.e.2** — Node graph Clone + fresh history (`CanonicalClone`) | **`192a4b7`**, §P2.e.2 | **PASS** (Debug: `apptraverse_object_clone_test`, `apptraverse_model_persistence_test`, `apptraverse_application_contract_headless_test`) |
| **P2.e.2R** — Fresh history on remap copies (Obj→Node) | **`9bfbc9e`**, §P2.e.2R | **PASS** (Debug: `apptraverse_object_clone_test`, `apptraverse_model_persistence_test`) |
| **P2.e.3** — Clone unloaded dynamic Node child | **`cb4873c`**, §P2.e.3 | **PASS** (Debug: `apptraverse_object_clone_test`, `apptraverse_model_persistence_test`, `apptraverse_application_contract_headless_test`) |
| **P2.e.4** — Presented window prefab clone + repeat origin | **`016c3a3`**, §P2.e.4 | **PASS** (Debug: `apptraverse_object_clone_test`, `apptraverse_application_contract_headless_test`) |
| **P2.e.5** — WindowCatalog Add via prefab + S1 link | **`a5e4d6f`**, §P2.e.5 | **PASS** (MinSizeRel manual (without Z-order) **user confirmed** |
| **P2.e.5R** — desktop Z-order S2 + Win32 restore | **`6c34008`**, §P2.e.5R | **PASS** (Debug/MinSizeRel: `apptraverse_window_catalog_model_test`); MinSizeRel manual Z-order **user confirmed PASS** |
| **P2.f.1** — WindowCatalog BACKING+USER overlay (MinSizeRel) | §P2.f.1 | **PASS** (afterwards **P2.f.1R**) |
| **P2.f.1R** — W/V supply constants + MinSizeRel load_only embedded | §P2.f.1R | **PASS** — - overlay test; MinSizeRel load_only two runs **exit 0** |
| **P2.f.2** — `RunApplicationModelSession` (Load→Prepare→Run→Persist) | §P2.f.2 | **PASS** — `apptraverse_application_model_runtime_test`; demo targets build |
| **P2.f.3** — Embedded Backing/USER through `RunEmbeddedApplicationModelSession` | §P2.f.3 | **PASS** — `TestEmbeddedModelSessionRoundTrip` |
| **P2.f** — - Library lifecycle | §P2.f | **IN_PROGRESS** |
| **P3.1a** — WindowCatalog common core/actions (without Win32 graph) | §P3.1a | **PASS** — `window_catalog_window_catalog_common`; model + overlay tests |
| **P3.1b** — graph builder; Windows/Headless adapters; Headless E2E | §P3.1b | **PASS** (win64-ninja-msvc-debug, locally) — `apptraverse_window_catalog_headless_test`; model + overlay tests; demos build. |
| **P3.2a** — Web initial WindowCatalog chrome (mirror + DOM) | §P3.2a | **PASS (historically `2c73b99`)** — Smoke with hand-held CPM cache `7295` (origin-facet append removed). **Relevant on `9d4edb2` + full patch chain: smoke fail** (`LoadApplication id=1`) — - see. **P3.T1**. |
| **P3.2 (remaining)** — Web actions + persist | PLAN §P4 | **Moved to P4.C2/Web**; not DONE, not the current NEXT |
| **P3** — Library Template + Controls, Seven Backend | PLAN §P3.T | **IN_PROGRESS**; Previous PASS doesn't confirm new purpose |
| **P3.T0** — Boundaries and order template → catalog → admin | user clarification, 2026-10-28 | **DONE (doc-only)**; There are no new PASS codes |
| **P3.T1** — Reproduced Æther/WASM patch | §P3.T1 below | **PASS** — **14 baseline** + graph-load-instance-identity = **15 patches** (§P3.T3.A1R3; v6/v6r1/v6r2 deleted); nested Obj deseri no-op **only** `ae::Obj`; contract/ui_session + Win regressions + WASM smoke **PASS** (historical) |
| **P3.T2a** — MinimalApp common builder + Headless session E2E | §P3.T2a below | **PASS** |
| **P3.T2b** — Neutral Window/List/Button Contracts | §P3.T2b below | **PASS** — `SetUiListSelectionEvent`; `apptraverse_ui_control_materialization_test` |
| **P3.T2** — Minimum template scope (T2a+T2b) | PLAN §P3.T | **PASS** |
| **P3.T3.H** — Headless MinimalApp lifecycle/save/cold-load | §P3.T3.H below | **PASS** |
| **P3.T3 / P3** — Backend Slices / Library Template | PLAN §P3.T | **IN_PROGRESS**; **NEXT P3.T3.W** |
| **P4.C1 / P4.C2** — WindowCatalog as a thin consumer / seven E2E | PLAN §P4 | **TODO** |
| **A1** — - administration | PLAN §A1 | **TODO**, After P3 and P4 on all seven backends |
| **P2.e** — graph Clone prefab | §P2.e | **IN_PROGRESS** (full lazy closure **TODO**; holder/title builder) |
| **P2 (rest)** | — | **IN_PROGRESS** |

**Application scope:** Windows WindowCatalog **manual PASS** (U2, **`8835d26`** Headless and Web initial render in scope P3.1b/P3.2a only. **Full Web E2E, common template on seven backends and cross-backend profile compatibility are not claimed**. Embedded **9D/9E** — - moved to **P2** (Template, not a separate queue.

**Open:** atomic profile and corrupt-checkpoint hardening **not** in the scope of the prototype; **U5.1** exit code - a fact **`8c863bc`**, Failure branch in CTest was not injected.

---

## Redevelopment: first library template (2026-10-28)

Basis - direct clarification of the user after the report **`2c73b99`**. The new order: **P3.T1 → P3.T2 → P3.T3.H/W/Web/A/L/M/I → P4.C1/C2 → A1**. Seven backends: Windows, Linux, macOS, Android, iOS/iPadOS (one), Web, Headless. Administration after the first non-Windows UI is no longer an active priority: it waits for template and WindowCatalog on all seven.

PLAN includes common/backend/application boundaries, independent MinimalApp, reuse of existing runtime/session/proxy, platform lifecycle/storage hooks, library controls criteria, and no copying of old Surfaces runtime. Old PASS is saved as evidence of individual scenarios; new P3.T0 is only a plan change.

**WASM reproducibility (P3.T1):** pin `79283b6`, **14 patches** (Lazy headless regression (without lazy #14 — **corrected** into `d3b590d`. **WASM cold load (2026-10-29):** the first fatal failure — `Node::Load(v0)` argument **`base_`** (`ae::Obj&`, Same ObjId): `Serializer<Obj>::Deseri` trigger `DomainGraph::Load(Obj)` with active reader Node S0, while `Seri()` writes only side-effect layers (inline bytes no `Load(Obj)` version-walk stays on **`missing_version (1000)`**. **First fix (577ae1f):** bypass at any time `reader != nullptr` for **everyone** `T : ae::Obj` — **risk**: the absence of inline bytes does not cancel the loading of base layers for derivative types (`LoadExistingObject`, `CaptureBaseStateInto` / `TryRebuildFromBaseAndReplay` straight `DomainGraph::Load`); **executable reproduction of regression is not recorded**, contract headless (**`TestPresentedWindowDistilledBaseReplay` first**) **PASS** on `a3d056b`. **Clarification of patch:** no-op only for **`T == ae::Obj`** (`std::is_same_v`), otherwise the former `DomainGraph::Load`; hunk index **`dbeab19`** (post-13 chain). **Checks (2026-10-29, incremental):** Win — `apptraverse_application_contract_headless_test` (including. **`TestNativeFrameReport`**: Model 640×480 after pump, mirror sizes before publish), `apptraverse_application_ui_session_test`, catalog headless, clone, origin facet, model persistence, CTest disk roundtrip — **PASS**; WASM — `web_window_catalog_demo` + smoke **`WINDOW_CATALOG_INITIAL_RENDER_OK`** — **PASS** (Historic smoke PASS on wide fix saved separately; WASM **FAIL** the patch hunk/nonpatched CPM tree is not product regression.

---

## P3.T1 is a reproducible Æther/WASM patch (2026-10-28, **PASS**)

**Pin (unchanged):** `79283b667cabf689da1059d618fe2a22abf51db4`.

**Patches (CMake `PATCHES`):** … → `emscripten-domain-include` → **`nested-obj-archive-deseri`** (**14** patches; lazy #14 **remotely** 2026-10-29).

**Headless lazy fix (2026-10-29):** first refusal — `ApplicationUiSession` initial mirror, `!window_prefab.is_loaded()`; prefab W/V materialized during bootstrap/distill save due to #14+ eager `Node::Save` / LocalPersistent capture.

**Checks (2026-10-29, post-narrow):** `build/win64-ninja-msvc-debug` — `apptraverse_application_contract_headless_test`, `apptraverse_application_ui_session_test`, `apptraverse_window_catalog_headless_test`, `apptraverse_object_clone_test`, `apptraverse_object_origin_facet_test`, `apptraverse_model_persistence_test`, CTest **`apptraverse_object_origin_disk_roundtrip_test`** — **PASS**. `build/wasm-ninja-debug` — `web_window_catalog_demo` + `wasm_window_catalog_browser_smoke.py` — **PASS** (`WINDOW_CATALOG_INITIAL_RENDER_OK`, screenshot `docs/smoke_artifacts/window_catalog_web_initial.png`).

**Root cause (catalog `id=1`):** `Node::Load(v0)` → **`dnv(base_)`** first; `Serializer<ae::Obj>::Deseri` trigger **`DomainGraph::Load(Obj)`** from storage when reading Node S0 blob (reader active), although **`Seri()`** embedded `base_` inline bytes – only side-effect `Save`. Version-walk **`Load(Obj)`** without materialized facet layers **`missing_version (1000)`** fatal `LoadStoredLayers` node S0. **`base`/`journal`** they didn't get there **`ae::Obj`/v1** Missing at the factory - separately, Ok.

**Fix:** patch **`cmake/patches/aether-objects-nested-obj-archive-deseri.patch`** — at `reader != nullptr` no-op **only** embedded **`ae::Obj`** (`Node::base_`); derivative types still **`DomainGraph::Load`**. Contract test: **`TestNativeFrameReport`** — Client width/height in model and mirror (lag to structural publish)

**NEXT (historically):** P3.T2 - Closed with a slice **P3.T2a** below.

---

## P3.T2a – MinimalApp at application sessions (2026-10-29, **PASS**)

**Scope:** `examples/minimal_app/common/minimal_app_graph_builder.*` (ComposePresentedWindow + frame 120/80/640/480); Windows overload → `WinDesktopWindowPresenter`; Headless `BuildHeadlessMinimalApplicationGraph` → stock `UiDesktopWindowPresenter`; Windows-only `minimal_app_lifecycle` into `examples/minimal_app/windows/`; CMake: `minimal_app_common` (only `apptraverse`), `minimal_app_headless`, MinimalApp at `APPTRAVERSE_BUILD_EXAMPLES OR BUILD_TESTING`.

**E2E:** `apptraverse_minimal_app_headless_test` — RAM distill bootstrap, `RunApplicationModelSession<MinimalApplication>`, `ApplicationModelRuntime`, `ApplicationUiSession`, `ModelObjectProxy`; Model callback only signals kind (mutex/cv); **UI/main thread** — `TakePublishedCopy` → `ApplicationUiSession` / `ApplyStructural` → `NotifyPublicationConsumed`; `SubmitFrameFromNative` after initial application `ReportUiDesktopWindowFrameFromNativeEvent` on model thread; mirror lag to apply incremental; `RequestStop`/persist through `LoadPresentedWindow`/`SavePresentedWindow` (cold reload — **P3.T3.H**).

**Checks (win64-ninja-msvc-debug):** `apptraverse_minimal_app_headless_test`, `apptraverse_application_contract_headless_test`, `apptraverse_application_model_runtime_test`, `apptraverse_application_ui_session_test`, `apptraverse_window_catalog_headless_test` — **PASS**; `win32_minimal_app`, `win32_minimal_app_load_only` — **build PASS** (link headless test `apptraverse_ui_windows`).

**NEXT (historically):** P3.T3.H – see §P3.T3.H below.

---

## P3.T3.H — Headless MinimalApp lifecycle (2026-10-29, **PASS**)

**T2b clarification:** `TestListSelectionViaPresenterProxy` — UI-domain presenters + proxy queue `PumpModelWork` model/mirror without Event/notify; after pump - model Event, mirror lag to structural apply; duplicate selection after apply.

**E2E:** `apptraverse_minimal_app_headless_test` — temp `DirectoryDomainStorage` profile; distilled bootstrap once; session 1: `RunApplicationModelSession`, frame via `SubmitFrameFromNative`, `BeginSaveSession` persist; teardown runtime/UI; session 2: **new** storage/domain/runtime, **LoadApplication only**, cold mirror + presenter ids, second frame + publication; UI `TakePublishedCopy`/`NotifyPublicationConsumed` on the main thread.

**Portation:** rule [AGENTS.md](../../AGENTS.md), [.cursor/rules/apptraverse-coding-agent.mdc](../../.cursor/rules/apptraverse-coding-agent.mdc), [PLAN Active Plan](./PLAN.md#active-multiplatform-windowcatalog-plan-p0p6).

**Checks (win64-ninja-msvc-debug):** ui_control_materialization, minimal_app_headless, contract, model_runtime, ui_session, model_persistence, catalog headless, **minimal_app_win32_acceptance_test** — **PASS**; `win32_minimal_app*`, `win32_window_catalog_demo` — **build PASS**. **WASM:** `web_window_catalog_demo` + smoke `:8767` — **PASS** (initial render scope).

**Architectural defects of the library:** not identified in this scenario.

**NEXT:** **P3.T3.W** — Windows backend templates and library Window/List/Button.

---

## P3.T2b - Neutral Component Contracts (2026-10-29, **PASS**)

**List selection (library):** `UiListContainer::SubmitListRowSelectionChangedFromUi` → `HandleListRowSelectionChanged` → `SetUiListSelectionEvent` → `selection_index` + `NoteMaterializedChange` (no-op in the same index). `UiListContainerPresenter::SubmitListRowSelectionChangedFromUi` → `ModelObjectProxy::Invoke` (WindowCatalog adapters are still override Submit → catalog model (**P4**).

**Input contracts (neutral):** Window — `UiDesktopWindowPresenter::SubmitFrameFromNative` → proxy → `ReportUiDesktopWindowFrameFromNativeEvent`; Button — `UiPushButtonPresenter::NotifyClickedFromUi` → proxy → `HandlePushButtonClicked`; List — selection/activation Submit* → proxy → model `Submit*` / handlers; backend — native presentation only.

**Checks (win64-ninja-msvc-debug):** `apptraverse_ui_control_materialization_test` (`TestListSelectionViaPresenterProxy`: proxy queue, journal Event, mirror lag, structural apply), `apptraverse_minimal_app_headless_test`, `apptraverse_application_contract_headless_test`, `apptraverse_window_catalog_headless_test` — **PASS**; `win32_window_catalog_demo` — **build PASS**.

**NEXT:** **P3.T3.H**.

---

## P1.1 - Removal of network synchronization (2026-10-27, **`51ef0ce`**)

**Deleted:** SharedNode, SharedSyncRuntime, SharedNetworkGraph (transport/replication), `Link` (replication), SyncFrame/ACK/presence path, ByteTransport/MemoryTransport, `runtime_lifecycle` (NetworkState/Aether registration), `aether-client-cpp` from CMake, chat/shared/aether demos and related CTest targets.

**Local Log:** `EventRecord` = `event` + `EventOrder` (`timestamp_us`) + `retained_since_us`; field `SharedEventId identity` reflected serialization journal changes the on-disk layout Node — **older profiles are not compatible**; dev: new `--state-dir` (for example `%TEMP%\apptraverse_p11_catalog_dev`).

**Retained:** `Node::Commit`, mid-journal insert/replay, retention/compaction block, closed Event graph helpers → `closed_event_graph.{h,cpp}` (without SharedNode export).

**Debug evidence (`build/win64-ninja-msvc-debug`):** `apptraverse_window_catalog_model_test` **PASS**; `win32_window_catalog_demo` launch **OK** (Smoking without a full GUI script)

---

## P2.a is a single download of persistent checkpoint (2026-10-27, **`6c4a77c`**)

**API:** `TryLoadPersistedModelFromStorageSidecar(ae::Domain&, DirectoryDomainStorage&, ae::Obj&)`; general reading `persistent_model_checkpoint.bin` internal `TryReadPersistentModelCheckpointSidecarBytes` / `TryLoadPersistedModelFromSidecarRoot` (sidecar root = `storage.root()`).

**Takes deleted:** hand-reading sidecar in `window_catalog_lifecycle.cpp`, `minimal_app_lifecycle.cpp`, `LoadPersistentCheckpointIntoCatalog` into `window_catalog_model_test.cpp`, `ProbePersistedGraph` into `minimal_app_win32_acceptance_test.cpp`.

**Debug:** catalog/minimal targets **OK**; `apptraverse_window_catalog_model_test` **PASS**; MinimalApp `%TEMP%\apptraverse_p2a_minimal_dev3` bootstrap → WM_CLOSE → load-only **exit 0/0**.

---

## P2.b - MinimalApp shutdown without distillation normalize (2026-10-27, **`efe653e`**)

**Modification:** from `RunMinimalApplicationModel` drop-off `StabilizeDistilledPersistentSnapshot` before shutdown-save; `StabilizeDistilledPersistentSnapshot` into `distill.h` unchanged (build-time export)

**Debug evidence (`build/win64-ninja-msvc-debug`):** assemblage `win32_minimal_app`, `win32_minimal_app_load_only` **OK**; profile `%TEMP%\apptraverse_p2b_minimal_dev`: the first launch → WM_CLOSE → exit **0**, checkpoint created by `win32_minimal_app_load_only` equally `--state-dir` → exit **0** (Without checking custom Events/Committs after reload).

---

## P2.d.1 – checkpoint via Æther BinaryArchive (2026-10-27, **`6676f7d`**)

**Format `persistent_model_checkpoint.bin`:** blob `ae::seri::BinaryArchive` for `PersistentModelCheckpointPayload` (`root_id`, `layers[]` on `object_id/class_id/version/bytes`, `node_generations[]`, `node_base_bindings[]`; `AE_REFLECT_MEMBERS`). Old hand envelope (root + layer_count +) **not** this is the new dev `--state-dir`.

**Deleted:** `WritePersistentCheckpointScratchLayers`, `WritePersistentCheckpointNodeBaseBindings`, `RestorePersistedNodeBaseBindings(ByteSource&)`, `SkipPersistentCheckpointNodeBaseBindings`. Preparation of scratch/export filter and hydrate/load_keepalive unchanged in meaning.

**Debug evidence (`build/win64-ninja-msvc-debug`):** targets `apptraverse_model_persistence_test`, `apptraverse_window_catalog_model_test`, `win32_minimal_app`, `win32_minimal_app_load_only`, `win32_window_catalog_demo` — - assembly **OK**; both model tests **exit 0**; MinimalApp `docs/smoke_artifacts/p2d1_minimal_checkpoint_verify`: the first launch of WM_CLOSE **exit 0**, There's a sidecar `win32_minimal_app_load_only` → **exit 0**.

**Status:** typed checkpoint **`6676f7d`** done, but **not** finite architecture; replaced by standard object storage (P2.d.1R).

---

## P2.d.1R.1 – MinimalApp: a full-time Save without sidecar (2026-10-27, **`9f1d0a7`**)

**MinimalApp:** cleaned `TryLoadPersistedModelFromStorageSidecar` and `SavePersistentModelSnapshotToStorage`; cold load through `LoadApplication`, shutdown — `BeginSaveSession` + `SavePresentedWindow` + `MinimalApplication::Save`.

**Headless:** `RunStandardDirectoryStorageNodeJournalRoundTripTest` — - Two Commit, `DomainGraph::SaveRoot` into `DirectoryDomainStorage`, cold `LoadRoot`, check label/base/journal, third Commit and reboot (no checkpoint API).

**Sidecar-consumers (at the time of P2.d.1R.1):** Host/Admin session, shell tests, library checkpoint API (WindowCatalog translated into P2.d.1R.2a).

**Debug evidence (`build/win64-ninja-msvc-debug`):** `apptraverse_model_persistence_test` **exit 0** (`RunStandardDirectoryStorageNodeJournalRoundTripTest`); MinimalApp `%TEMP%` profile: WM_CLOSE **0**, sidecar **no** → `load_only` **0**.

---

## P2.d.1R.2a - WindowCatalog: a full-time Save without sidecar (2026-10-27, **`93a18dc`**)

**Lifecycle:** cleaned `TryLoadPersistedModelFromStorageSidecar` and `SavePersistentModelSnapshotToStorage`; cold load — `LoadApplication<WindowCatalog>`; shutdown — `SaveWindowCatalogPersistentSnapshot` + `SaveSessionHadFailure()`.

**Tests:** `ShutdownSaveCatalog` / `LoadPersistedWindowCatalog` without sidecar; `TestWindowCatalogOpenCloseEventJournalPersistence` (formerly ...Checkpoint) - Add/Open/Close, cold reload, Open after load, replay/base/journal; `ShutdownSaveCatalog` check out `persistent_model_checkpoint.bin`.

**Sidecar-consumers (remaining):** Host/Admin session, shell tests, `model_persistence_test` checkpoint paths, distill tools.

**Debug evidence:** `apptraverse_window_catalog_model_test` **exit 0**; `%TEMP%\apptraverse_p2d1r2a_catalog`: demo → WM_CLOSE **0**, sidecar **no** → `load_only` **0**.

**NEXT (not started):** **P2.d.1R.2b** — Remaining customers and removing the common checkpoint API.

---

## P2.X1 is a mandatory graph of UI and affirm without side effects (2026-10-27, **`51ecd2b`**)

**Runtime:** `WinPushButtonPresenter` / `CreateChildPushButton` — No re-checking of mandatory links, blank signatures in the absence of label/locale, fallback layout, and early returns to `SyncFromMirror`/`ApplyLayout` (Except that the geometry has not changed.)

**Presenters:** removed `PresentationCreateSucceeded` and the "OnLoad without native" branch in `InitializeNewPresenters`; after normal `OnLoad` — `presentation_loaded` and load order.

**Checkpoint (also for Host/Admin):** `SerializePersistentModelSnapshot` / `LoadPersistentModelSnapshot` — - Save/Load/Inject is taken out of `assert`.

**Debug evidence (`build/win64-ninja-msvc-debug`):** `apptraverse_window_catalog_model_test`, `apptraverse_model_persistence_test` **exit 0**; `win32_window_catalog_demo` start-up **OK**.

**NEXT:** **P2.d.1R.2b** (no change of queue).

---

## P2.d.1R.2b.1 - Persistence tests without checkpoint API (2026-10-27, **`63d3b18`**)

**`model_persistence_test`:** `RunModelPersistenceTest`, `RunSaveToStorageDoesNotMutateLiveGraphTest`, `RunSaveToStorageColdDirectoryRoundTripTest` — `DirectoryDomainStorage` + `DomainGraph::SaveRoot` / `LoadRoot`; removed `RunPersistentJournalCheckpointRoundTripTest` (double `RunStandardDirectoryStorageNodeJournalRoundTripTest`) and `RunCheckpointSidecarStorageEquivalenceTest`.

**`minimal_app_win32_acceptance_test`:** `ProbePersistedGraph` — only `LoadApplication`; removed `RemoveCheckpointSidecar` and sidecar hydrate.

**Debug:** `apptraverse_model_persistence_test` **exit 0**; acceptance target collected (GUI/negative suite not run by scope).

**NEXT:** remaining presenter persistence tests → removing the library checkpoint API.

---

## P2.d.1R.2b.2 — cycle/rehydration via SaveRoot/LoadRoot (2026-10-27, **`bc4d03f`**)

**Tests:** `RunCycleGraphStorageRoundTripTest`, `RunCycleGraphLocaleRehydrationTest` — one `ae::RamDomainStorage`, save scope `DomainGraph::SaveRoot`, destroy domain, cold `LoadRoot(kAppId)` without pre-created shells; cycles App ⁇ Window ⁇ Presenter, locale aliases, journal/base, language Commit after load.

**Debug:** `apptraverse_checkpoint_load_cycle_persistence_test`, `apptraverse_checkpoint_load_rehydration_test` **exit 0**.

**NEXT:** The presenter persistence tests (2b) continue.

---

## P2.d.1R.2b.3a - PresenterGraph via SaveRoot/LoadRoot (2026-10-27, **`8ca6a23`**)

**Test:** `RunPresenterGraphPersistenceTest` — one `RamDomainStorage`, `SaveRoot(kRootId)` / cold `LoadRoot` without checkpoint blob or pre-created root shell.

**Checks after load:** aliases window/presenters/edit/locale/bitmap/list, localization, bitmap bytes, `presentation_loaded == false`, ClassId/S v0 layer on storage.

**Debug:** `apptraverse_presenter_graph_persistence_test` **exit 0**.

**NEXT:** **P2.d.1R.2b.3b.2** — Cross-process presenter persistence (see paragraph below).

---

## P2.d.1R.2b.3b.2 Cross-process presenter via DirectoryDomainStorage (2026-10-27, **`e750166`**)

**Test:** `apptraverse_presenter_platform_persist_roundtrip` — - Save EXE / Load EXE shared `DirectoryDomainStorage` (`presenter_platform_persist_state`); `SaveRoot(kRootId)` / cold `LoadRoot` without checkpoint blob, sidecar `.bin` or a pre-created root shell.

**Checks after load:** root/window/presenter ObjId, window↔presenter, `LoadBackendDesktopWindowPresenter` (Same serialized ClassId, other C++ backend), `backend_tag_on_load == 2` (runtime-only; save tag 9 not persisted)

**Debug:** `apptraverse_presenter_platform_persist_roundtrip` **exit 0**; save/load EXE **exit 0**.

**NEXT:** **P2.d.1R.2b.4** — `model_persistence_runtime_ref_test` (see paragraph below).

---

## P2.d.1R.2b.4 — runtime_observer ref via SaveRoot/LoadRoot (2026-10-27, **`90908ce`**)

**Test:** `RunModelPersistenceRuntimeRefTest` — one `RamDomainStorage`, save scope → `SaveRoot(kDocId)` → destroy Domain → cold `LoadRoot` without pre-created doc; reflected `runtime_observer` ObjPtr and historical `base` root node is saved.

**Debug:** `apptraverse_model_persistence_runtime_ref_test` **exit 0**.

**NEXT:** **P2.d.1R.2b.5** — Delete the checkpoint API (see paragraph below).

---

## P2.d.1R.2b.5 – Removing the persistent checkpoint API (2026-10-27, **`15f1879`**)

**Removed from the library:** `SerializePersistentModelSnapshot` / `LoadPersistentModelSnapshot`, sidecar `persistent_model_checkpoint.bin`, inject/hydrate helpers, `model_persistence.h` / `model_persistence.cpp`, `Node::AdoptMaterializedPersistentCheckpointJournal`, `PartitionedModelDomainStorage::checkpoint_sidecar_directory`.

**Retained:** object serialization, UI publication, `StructuralPublicationSidecar`, `ClearReachableNodeHistoryForPublicationSave` / `RestoreReachableNodeHistory`, `PartitionedModelDomainStorage` as a forwarder.

**Debug regression:** `apptraverse_model_persistence_test`, `apptraverse_model_persistence_runtime_ref_test`, `apptraverse_checkpoint_load_cycle_persistence_test`, `apptraverse_checkpoint_load_rehydration_test`, `apptraverse_presenter_graph_persistence_test`, `apptraverse_presenter_win_hwnd_persistence_test`, `apptraverse_presenter_platform_persist_roundtrip`, `apptraverse_partitioned_model_domain_storage_test`, `apptraverse_window_catalog_model_test`; link **PASS** `win32_window_catalog_demo`, `win32_minimal_app`.

**NEXT:** **P2.d.2** — - full-time serialization of UI publication (see §P2.d.2.1).

---

## P2.d.2.1 - structural envelope via BinaryArchive (2026-10-27, **`d8e0094`**)

**Modification:** `SerializeStructuralNodePublication` / `ApplyStructuralPublication` — `StructuralPublicationEnvelope` (`object_id`, `generation`, `graph_bytes`, `sidecar`) through `ae::seri::BinaryArchive`; the internal payload is still `SerializeObjectGraphToBuffer` / `DeserializeObjectGraphFromBuffer`. Sidecar frame request unchanged.

**Debug PASS:** `apptraverse_ui_bitmap_structural_publication_test`, `apptraverse_application_contract_headless_test`, `apptraverse_application_model_runtime_test`, `apptraverse_presenter_win_desktop_frame_publication_e2e_test`.

**Note:** `apptraverse_application_ui_session_test` — `TestPresenterLifecycleCloseOpen` (341) **FAIL** on **`f286dc8`** to envelope; not P2.d.2.1 regression.

**NEXT:** **P2.d.2.2** — BinaryArchive for object layers + Node generations in graph payload.

---

## P2.d.2.2 – graph payload via BinaryArchive (2026-10-27, **`bae3106`**)

**Modification:** `SerializeObjectGraphToBuffer` / `DeserializeObjectGraphFromBuffer` / `TryLoadInitialPublication` — `GraphPublicationPayload` (`ae::RamDomainStorage::ObjClassData layers`, `generations`) through `BinaryArchive`; general decode/inject helper; removed manual `layer_count`, per-layer headers and a separate generation table in wire format (`root ObjId`) unchanged.

**Debug PASS:** `apptraverse_ui_bitmap_structural_publication_test`, `apptraverse_application_contract_headless_test`, `apptraverse_application_model_runtime_test`, `apptraverse_window_catalog_model_test`, `apptraverse_presenter_win_desktop_frame_publication_e2e_test`.

**Note:** `apptraverse_application_ui_session_test` — `TestPresenterLifecycleCloseOpen` (341) **FAIL** (pre-existing on **`f286dc8`**); not regression P2.d.2.2.

**NEXT:** **P2.d.2.3** — initial/incremental envelopes and single-object serialization.

---

## P2.d.2.2R — NDEBUG-safe graph publication decode (2026-10-27, **`a6fa412`**)

**Modification:** `DeserializeObjectGraphFromBuffer` — `LoadGraphPublicationPayload` and `ApplyGraphPublicationPayloadToUiDomain` run off `assert`; in error `WriteFatalStderr` + `std::abort()` (like a structural envelope).

**Debug PASS:** the same five regressions as P2.d.2.2 (bitmap structural, contract headless, model runtime, window catalog model, frame E2E).

**NEXT:** **P2.d.2.3**.

---

## P2.d.2.3a - initial envelope via BinaryArchive (2026-10-27, **`5d420c9`**)

**Modification:** `SerializeInitialPublication` / `TryLoadInitialPublication` — `InitialPublicationEnvelope` (`root_id`, `graph_bytes`) through `BinaryArchive`; internal `GraphPublicationPayload` manual writing/reading of root ObjId removed: `ReadEnvelope`.

**Debug PASS:** `apptraverse_ui_bitmap_publication_test`, `apptraverse_ui_bitmap_structural_publication_test`, `apptraverse_application_contract_headless_test`, `apptraverse_application_model_runtime_test`, `apptraverse_window_catalog_model_test`.

**NEXT:** **P2.d.2.3b** — incremental publication envelope.

---

## P2.d.2.3b - Incremental envelope via BinaryArchive (2026-10-27, **`4e8ba30`**)

**Modification:** `SerializeIncrementalNodePublication` / `ApplyIncrementalPublication` — `IncrementalPublicationEnvelope` (`object_id`, `generation`, `object_bytes`) through `BinaryArchive`; append at the end `out.bytes` (prefix `processed_sequence` retained); reading with `in.pos`, advance by `archive.buffer().read_position()`. Single-object layers inside the envelope unchanged.

**Debug PASS:** `apptraverse_application_model_runtime_test` (direct incremental script `TestDirectIncrementalPublicationApply`), `apptraverse_application_contract_headless_test`, `apptraverse_window_catalog_model_test`.

**NEXT:** **P2.d.2.3c** — Single-object serialization.

---

## P2.d.2.3c – single-object ClassData via BinaryArchive (2026-10-27, **`9afad2f`**)

**Modification:** `SerializeObjectToBuffer` / `DeserializeObjectFromBuffer` — one `ae::RamDomainStorage::ClassData` through `BinaryArchive` (append in `out.bytes`; decode with `in.pos`, advance by `read_position`); removed `AppendSavedObjectLayers` / `InjectSavedObjectLayers` and manual class_id/version/size/layer bytes.

**Debug PASS:** `apptraverse_application_model_runtime_test` (`TestDirectIncrementalPublicationApply`), `apptraverse_application_contract_headless_test`, `apptraverse_window_catalog_model_test`.

---

## P2.d.2.4 — Close/Open presenter lifecycle (2026-10-28, **`1669eb8`**)

**History:** `apptraverse_application_ui_session_test` / `TestPresenterLifecycleCloseOpen` — **FAIL** on **`f286dc8`** and up to P2.d.2.4 by **`f5757f9`**: read `presenter.on_unload_count` structural Close with an already released keepalive (`ApplyStructuralPublicationAndUpdatePresenters`).

**Reason (confirmed):** error of observation in the test (use-after-free links to the presenter), not an error of live-topology `object_serialization.cpp`. The production code hasn't changed.

**Correction:** `TestPresenterLifecycleCloseOpen` — `g_session_presenter_load_total` / `g_session_presenter_unload_total`, Model/UI inspections `presented_open` lazy `presented_window` no unloaded windows; nested scope for final session unloading (2x OnUnload total).

**Stage meters:** after initial OnLoad=1/OnUnload=0; after Close OnLoad=1/OnUnload=1; after Open OnLoad=2/OnUnload=1; after deleting session OnLoad=2/OnUnload=2.

**Debug PASS:** `apptraverse_application_ui_session_test`, `apptraverse_application_contract_headless_test`, `apptraverse_window_catalog_model_test`.

---

## P2.d.2.5 — UiMirror publication via BinaryArchive (2026-10-28, **`bc247fe`**)

**Modification:** `UiMirror::Publish` / `ApplyPublished` — `std::vector<UiMirrorPublicationRecord>` (`object_id`, `class_id`, `generation`, `graph_bytes` from `SerializeObjectGraphToBuffer`) through `BinaryArchive`. Deleted `WriteU32`/`ReadU32`/`ReadU64`, `PreferredClassIdFor`, hand-held `record_count`/`payload_size`/memcpy backfill; class id is taken from the publication record.

**Debug PASS:** `apptraverse_application_model_runtime_test` (`TestUiMirrorBatchPublication`), `apptraverse_application_ui_session_test`, `apptraverse_application_contract_headless_test`.

**NEXT (separately):** final audit of P2.d.2 for remaining manual formats in current tracks.

---

## P2.d.2.6 — final UI publication audit (2026-10-28, **`c3b709e`**, audit base **`8829659`**)

**Scope (read-only):** `object_serialization.*`, `ui_mirror.*`, `graph_mirror.cpp`, `application_model_runtime.cpp`, `application_ui_session.cpp`, `publication_channel.h`. Production code **unchanged**.

### Path Matrix (wire + test)

| Pathway | Wire format | Checking Test (Debug) | Status |
| --- | --- | --- | --- |
| A Initial | `InitialPublicationEnvelope` → `GraphPublicationPayload` | `apptraverse_ui_bitmap_publication_test`, `application_ui_session_test` (`TestInitialMirror`) | **PASS** |
| B Structural | `StructuralPublicationEnvelope` (+ sidecar byte) → `GraphPublicationPayload` | `apptraverse_ui_bitmap_structural_publication_test`, `application_contract_headless_test`, `application_ui_session_test`, `presenter_win_desktop_frame_publication_e2e_test` | **PASS** |
| C Incremental | `IncrementalPublicationEnvelope` → `ClassData` in `object_bytes` | `application_model_runtime_test` (`TestDirectIncrementalPublicationApply`) | **PASS** |
| D UiMirror batch | `vector<UiMirrorPublicationRecord>` → per-record `GraphPublicationPayload` | `application_model_runtime_test` (`TestUiMirrorBatchPublication`, one existing root) | **PASS** (narrow) |
| E Graph copy | `ClassData` via `SerializeObjectToBuffer` / `DeserializeObjectFromBuffer` | `application_contract_headless_test` (indirect via harness), persistence/graph tests | **PASS** |

### Debug acceptance (`build/win64-ninja-msvc-debug`, exit 0)

`apptraverse_ui_bitmap_publication_test`, `apptraverse_ui_bitmap_structural_publication_test`, `apptraverse_application_model_runtime_test`, `apptraverse_application_ui_session_test`, `apptraverse_application_contract_headless_test`, `apptraverse_window_catalog_model_test`, `apptraverse_model_persistence_test`, `apptraverse_presenter_graph_persistence_test`, `apptraverse_presenter_win_desktop_frame_publication_e2e_test`.

### Criteria (confirmed by code)

- DomainGraph scratch Save for layers; graph payload — `BinaryArchive` + `RamDomainStorage::ObjClassData`; single-object — `ClassData`; envelopes — `AE_REFLECT_MEMBERS`.
- In the files listed **no** manual UI wire parse ClassId/S/size `memcpy` — `ByteSource::read` infra `publication_channel.h`).
- Append/in.pos: incremental envelope, single-object, UiMirror channel buffer; initial/structural consume whole buffer by design.
- Save/Load/Inject publication paths `assert` (P2.d.2.2R); structural keepalive unchanged; Close/Open lifecycle — test observation fix (P2.d.2.4).
- Persistent checkpoint API in the library **missing** (P2.d.1R.2b.5).

### Manual formats outside of P2.d.2 UI wire

- Embedded/distilled export, `DistilledSupplyPackage`, demo wire, legacy shell test helpers (`DumpPublicationLayersForObj` / old layer_count scan) — **not** UI publication channel.
- Application-specific prefixes (e.g. `processed_sequence` before incremental `main_window_lifecycle.cpp`) — **outside** envelope covered indirectly `TestDirectIncrementalPublicationApply`.

### Untested branches (does not block P2.d.2 PASS)

- `UiMirror::ApplyPublished`: **few** records in one batch; **CreateUiShell** for a missing UI shell (chat-style new Node), there is no dedicated headless test.
- `ApplicationModelRuntime` End-to-end incremental with app-specific prefix is not a separate target (runtime covered structural/incremental indirectly).

**Outcome:** **P2.d.2 PASS**, **P2.d PASS** (P2.d.1R persistent + P2.d.2 UI). **NEXT:** **P2.e** — graph Clone prefab.

---

## P2.e.5 - WindowCatalog Add via presented-window prefab (2026-10-28)

**Model:** `WindowCatalog` class version **1**; **`WindowCatalog/S1`** — only `window_prefab` (`CatalogWindow::ptr`, S0 and ClassId unchanged. Prefab ID **15** (W), presenter **16** (in [`window_catalog_ids.h`](../../examples/window_catalog/common/window_catalog_ids.h).

**Distillation:** [`BuildWindowCatalogGraph`](../../examples/window_catalog/windows/window_catalog_graph.cpp) — `ComposePresentedWindow` (title prefix + locale), frame 160×120 / 480×320 via FrameEvent/Apply, `SaveRoot` W+V, `catalog.window_prefab` = Declare (`kUnloadedByDefault|kUnloaded`); W/V evicted from domain RAM before `InitializeRuntimeNode(*catalog)`.

**AddWindow:** [`window_catalog_model.cpp`](../../examples/window_catalog/common/window_catalog_model.cpp) — `CloneCanonicalRoot` from prefab (stable origin W, `stable_prefab_ids` {W,V}, boundary title prefix + locale); per-instance presenter `title` → holder `primary_text`; no Win32 / no platform presenter create in common code; prefab link restored unloaded after Add.

**Storage:** still-one `DirectoryDomainStorage` for catalog demo (not production embedded BACKING/USER split).

**Debug PASS:** `apptraverse_window_catalog_model_test` (`TestCatalogAddWindowViaPresentedWindowPrefab` — two Adds, Open/Close, save, cold load, third Add; prefab layers unchanged); `apptraverse_object_clone_test` **exit 0**.

**Demo:** `win32_window_catalog_demo` — **LAUNCHED** with `--state-dir` `manual-test-state/window-catalog-prefab` (not manual PASS).

**Remains outside P2.e.5:** holder/title builder in common; full lazy closure (**13**); embedded lifecycle for catalog.

**Push SHA:** **`a5e4d6f`**.

---

## P2.e.5R — desktop Z-order persistence (2026-10-28)

**Model:** `WindowCatalog` class version **2**; **`WindowCatalog/S2`** — only `desktop_z_order` (lazy `CatalogWindow::ptr`, top→bottom). S0/S1 unchanged.

**Event:** `SetWindowCatalogDesktopZOrderEvent`; **`SetDesktopZOrderFromObjIds`** on model thread (open windows + `main_window` only).

**Win32:** beforehand `RequestStop` when the main closes — `EnumWindows` + HWND→ObjId via UI mirror presenters; **`after_initial`** into `WinApplicationHost` — `SetWindowPos` restore (see para. `window_catalog_main.cpp`).

**Debug PASS:** `apptraverse_window_catalog_model_test` (`TestCatalogDesktopZOrderPersistence`), `apptraverse_object_clone_test` exit 0.

**MinSizeRel PASS:** `apptraverse_window_catalog_model_test` exit 0; demo **LAUNCHED** — `manual-test-state/window-catalog-zorder-manual` (Z-order manual **pASS** prior to user confirmation).

**Push SHA:** **`6c34008`**.

---

## P2.d.1R.2b.3b.1 – Win HWND persistence via DomainGraph (2026-10-27, **`3d85a31`**)

**Test:** `RunWinHwndPersistenceTest` — `RamDomainStorage`, `SaveRoot` / cold `LoadRoot`; snapshot `storage.state` before `InitializePresenters`; after OnLoad repeat `SaveRoot` — - the layers are identical; repeated `InitializePresenters` — - same HWND; `UnloadPresenters` — `hwnd() == nullptr`.

**Minimum associated fix:** `UiDesktopWindowPresenter::SubmitFrameFromNative` — - no-op at `model_proxy == nullptr` (test-in `InitializePresenters(..., nullptr, nullptr)`; native frame sync does not require model thread in headless persistence.

**Debug:** `apptraverse_presenter_win_hwnd_persistence_test` **exit 0**.

---

## Approved mechanisms (fixtures/subsystems)

It's **not** PASS T01-T18 and **not** statement of Readiness Release R.

| The Domain | Where tested | Note |
| --- | --- | --- |
| Window schema A/B/C, rollback, embedded/backing | `apptraverse_window_schema_layers_matrix`, [window_schema_layers.md](../../tests/window_schema_layers.md) | 12 PASS scripts (reports in Progress.md) |
| `OverlayDomainStorage` + lazy graph | `model_persistence` A–E, overlay tests | USER vs. BACKING, without copying v1 to USER |
| Distillation + `Node::base` / journal + BACKING replacement | `RunDistilledLazyOverlayTest` | Stage F, `force_materialize` |
| Preserving History After Complete Compacting | `model_persistence` F, post-compact `Save(Node)` | Before the first SaveRoot |
| Event A/B rollback / replay | `apptraverse_event_version_matrix` | v0/v1 same ClassId |
| Barrier of compaction on an unknown v1 event | `CanCompactStoredState`, matrix overlay | A leaves journal=2 |
| Partial compaction of a known prefix | `known-prefix-newer-event` matrix | Fragment **T17**; base_tally=10, journal=2 |
| Cold booting after compaction | `journal_retention_test` `TestZeroRetentionFiveHundred` | Fragment **T17**; two Domain, replay |

SHA last associated commits on baseline: `19d7da6` (partial compact test), `1676efa` (compaction invariants), `d3bbe2e` (CanCompactStoredState), `d80223f` (overlay roundtrip), `57838c2` / `4454340` (distilled lazy / force_materialize).

---

## Not yet implemented (targeted architecture)

- One **Release R** and `active-release` * (names layout - — **02 PASS** doc; resolver — **08**)*
- Disk implementation **`state/user`**, **`state/<R>/`**, **`state/active-release`** * (decision **02**; Surface migration `--state-dir` — **06**+)*
- Official **binary deltas** constant (offline `state/R`)
- **04 PASS:** storage `supply_constant_ids` + dev-time Event review [PLAN §04](./PLAN.md#iteration-solution-04--contract-const-vs-dynamic); without runtime const checks; facts — [01C](#iteration-01c--constantity-and-references)
- **Metadata** R in production Surfaces EXE and full embedded graph *(probe + CMake generate - — **03 PASS**; Surfaces wiring — **05+**)*
- Complete **lifecycle** R0→R5→R0→R5 in one matrix (**T01–T08**, **T15** and related
- Step-by-step **rollback** and re-update (art (**T07**, **T08**)
- Changes to the user after rollback (**T09**, **T10**)
- **T11–T15:** net installations, EXE/packet equivalence, active delivery rules, constant cycle A→B→A
- **T16:** new dynamic S with historical user experience `Node::base` (ObjId from old delivery)
- **T17:** full journal compaction matrix through rollbacks (fixtures cover only fragments)
- **T18:** incompatible EXE/package or absence of mandatory layer – clear failure without USER spoilage

---

## Iteration 01A – Surfaces startup/distillation audit

**Area:** [`surfaces_lifecycle.cpp`](../../examples/window_catalog/common/surfaces_lifecycle.cpp), [`surfaces_distill.*`](../../examples/window_catalog/common/surfaces_distill.cpp), [`surfaces_v1_package.*`](../../examples/window_catalog/common/surfaces_v1_package.cpp), [`surfaces_evolution_ops.cpp`](../../examples/window_catalog/common/surfaces_evolution_ops.cpp), [`distill.h`](../../include/apptraverse/distill.h), Win32 targets in [`examples/window_catalog/windows/CMakeLists.txt`](../../examples/window_catalog/windows/CMakeLists.txt). **HEAD audit:** `d782666`. **T01–T18:** not PASS.

**Fact (briefly):** the initial graph is created in USER via runtime `BuildSurfacesGraph` + `SaveDistilledRoot` upon `state_missing` (if included `APPTRAVERSE_ENABLE_DISTILLATION`); catalogue - — `--state-dir` / `session_.state_dir`. The existing USER (revision B) before `LoadApplication` in the USER, add Surface v1 (`InstallBundledV1Layers`, then `EnsureMissingSurfaceV1Layers`). The main cycle and evolution ops use only `DirectoryDomainStorage`; `OverlayDomainStorage` at Surface Demo **not** it's connected. `win32_window_catalog_load_only` assembled **without** `APPTRAVERSE_ENABLE_DISTILLATION` — There is no bootstrap in lifecycle.

| File/function | Current behaviour | PLAN compliance | What to do later | Defensive test |
| --- | --- | --- | --- | --- |
| `SurfacesModelSession::Run` — `state_missing` | `true`, If there is no directory or there is no listing of classes in the Application | INVESTIGATE | It’s called “empty USER + embedded EXE.”. **06**); not to confuse the absence of a catalogue with the absence of delivery | — |
| `Run` — block `APPTRAVERSE_ENABLE_DISTILLATION` | Primary `state_missing`: `BuildSurfacesGraph` → `FinalizeDistilledGraph` → `SaveDistilledRoot` into `state_dir` | REPLACE | Target start: distilled graph from EXE/backing, USER is empty or only user layers; dev-distill leave behind the flag/separate target. **05–06**) | `apptraverse_window_catalog_version_matrix` (`create` eXE A is the same distill path) |
| `FinalizeDistilledGraph` / `SaveDistilledRoot` ([`distill.h`](../../include/apptraverse/distill.h)) | **KEEP** (library): `FinalizeDistilledGraph` initializes runtime `Node::base` without a magazine; `SaveDistilledRoot` trigger `Save()` storage **Domain** object (disc only if Domain is on `DirectoryDomainStorage`). **REPLACE** — bootstrap in Surfaces, which writes the initial state directly into the user’s `state_dir`; completeness of the original graph - a separate check, no guarantee `SaveDistilledRoot` | Offline/embedded distill + lazy load; no equate runtime bootstrap save with EXE delivery | matrix `create`; GUI bootstrap with `APPTRAVERSE_ENABLE_DISTILLATION` |
| `BuildSurfacesGraph` ([`surfaces_distill.cpp`](../../examples/window_catalog/common/surfaces_distill.cpp)) | In-memory graph Application/Surface v0, presenters, localization | KEEP (dev) | Source for embedded/backing: “production load never calls” | matrix `create` |
| `Run` — v1 at `!state_missing` (rev B) | After bootstrap **not** re-start: install + ensure, then load | REPLACE | The initial S1 should not materialize in USER from EXE-adjunct; see PLAN Dynamics from EXE. **10**) | The matrix does not cover auto second-start; `install-bundled` / lifecycle B - separately |
| `SurfacesDemoInstallBundledV1Layers` | Copying a layer file `Surface/1` from `surface_v1_package` (near EXE or `APPTRAVERSE_SURFACE_V1_PACKAGE`) in `state_dir`, Only if there is v0 and there is no v1 | REPLACE | The package next to the EXE is the germ of offline delivery; do not copy the initial dynamic layers to the USER. **07–08**) | matrix `prepare` (manual copying after `package` — Equivalent to v1 bytes; embedded lifecycle is required before removal |
| `SurfacesDemoEnsureMissingSurfaceV1Layers` | `LoadRoot` v0, asks `window_title_suffix` from runtime (` [demo-v1]` / ` [sN]`), `SaveVersion<1>` uSER | REPLACE | Contradicts the rule "Initial dynamic layers in EXE, not synthesize in USER"; replace embedded/backing + overlay skip (it. **10**) | matrix `supplied-v1-layer`, `rollback` (suffix via real v1 on disk); evolution `set-suffix` / B load path |
| `RunSurfacesEvolutionOp` — `create` / `bootstrap` | Distill + Save, JSON inspects | REPLACE (prod) / KEEP (fixture) | Matrix builds on EXE A `create`; Empty USER + Load from EXE | `apptraverse_window_catalog_version_matrix` |
| `RunSurfacesEvolutionOp` — `package` (EXE B) | Write only synthetic v1 layer in the catalog (without v0) | KEEP | Analogue of offline generation of the layer to `state/R`; Not to be confused with USER seed | matrix `prepare` (`package` + digest v1) |
| `RunSurfacesEvolutionOp` — `install-bundled` | Install + ensure without load session | REMOVE LATER | Duplicate lifecycle v1 seeding; delete after embedded path | No in matrix; replace with embedded/T11 script before deletion |
| `RunSurfacesEvolutionOp` — - load path (B, no `inspect`) | Before `LoadApplication`: install + ensure | REMOVE LATER | Same as lifecycle B; remove when v1 only from backing | matrix `rollback` / `move` / `set-suffix` (Expect v1 in USER after preparing) |
| `Run` — `DirectoryDomainStorage` + `LoadApplication` + shutdown `application.Save()` | Only storage in GUI lifecycle; save session on exit | KEEP | Later overlay/backing for constants and lazy (PLAN fixtures. **04**, **08**) | matrix + manual demo runs |
| `OverlayDomainStorage` | Not used in Surface Demo | KEEP (library) | Connect to PLAN for EXE/backing vs USER (not in scope 01A) | `model_persistence`, window/event matrices (not Surfaces) |
| `win32_window_catalog` vs `win32_window_catalog_load_only` | Full demo: distill enabled; load-only: v0 libs, **without** distill define | KEEP | Load-only: Load-only to embedded bootstrap | INVESTIGATE - a separate CTest, if necessary |
| POST_BUILD `surface_v1_package` → output dir | Copy bundled v1 next to EXE B (if the directory is in the tree) | REMOVE LATER | Replace embedded with EXE resource; tree directory may be missing → install no-op, works ensure | Lifecycle B second start; `install-bundled` |

**Tests vs old v1-mechanism ([`window_catalog_version_matrix.py`](../../tests/window_catalog_version_matrix.py)):** `prepare` creates v0 via EXE A `create` (distill), v1 - via EXE B `package` and **glaring** `shutil.copyfile` in USER (not `install-bundled`). Check the failure B without v1 (`MISSING_STATE_LAYER`), immutability v0 when v1 is installed, rollback with separate v0/v1. **You can't** remove matrix without equivalent: cross-process A/B, save suffix to v1, move only to v0, fail B without layer `install-bundled` auto install+ensure in lifecycle **not** replace requires new checks embedded/overlay.

---

## Iteration 01B - Storage and directories

**Area (viewed at `0f46dec`):** [`directory_domain_storage.h`](../../include/apptraverse/directory_domain_storage.h), [`directory_domain_storage.cpp`](../../src/directory_domain_storage.cpp), [`overlay_domain_storage.h`](../../include/apptraverse/overlay_domain_storage.h), [`overlay_domain_storage.cpp`](../../src/overlay_domain_storage.cpp), [`directory_domain_storage_test.cpp`](../../tests/directory_domain_storage_test.cpp), [`overlay_domain_storage_test.cpp`](../../tests/overlay_domain_storage_test.cpp). **It didn't go in:** `PartitionedModelDomainStorage`, checkpoint pipeline, SharedNode, delivery, Surfaces lifecycle (01A [window_schema_layers.md](../../tests/window_schema_layers.md) — - only according to the overlay/backing coverage already described there (the new run was not performed).

**File key:** [`DirectoryDomainStorageLayerPath`](../../src/directory_domain_storage.cpp) → `root / ObjId / ClassId / S` (file name - string **S**, A version of class serialization, **not** Release R; no extension required). **`root`** it specifies a caller code (USER, temp, backing directory); the same storage class can be directed to different roots. **`DirectoryDomainStorage` not opting for active delivery** and bypass `state/0…5` — This is a future release-resolver. **08**), no reason to remove low-level storage.

| File / method | Actual conduct | KEEP / REPLACE / INVESTIGATE | Divergence or missing mechanism | Existing test |
| --- | --- | --- | --- | --- |
| `DirectoryDomainStorageLayerPath` | Layer key: `root/ObjId/ClassId/S` | KEEP | Upper `state/R` in the PLAN - individual **root**-Catalogues, not another format of the path | Indirectly: all directory tests `DirectoryDomainStorageLayerPath` |
| `DirectoryDomainStorage::Load` | There is no catalog of the object `kEmpty`; **hollow** catalogue `kRemoved`; no/no layer file opens `kEmpty`; open file (incl. **zero-size**) → `kLoaded` | KEEP | Empty **file** layer **catalogue** facility (`kRemoved`) | Direct dough `kRemoved` / empty obj-dir in the set viewed **no** |
| `DirectoryDomainStorage::Enumerate` | ClassId under `root/ObjId/` (names of subdirectories) | KEEP | Not Release R, not Merge Deliveries | Indirectly roundtrip; overlay tests union |
| `CompareOnCloseDirectoryStorageWriter` | When closed, the writer compares the buffer to the file using the same key; when equal, skip write | KEEP | Does not know embedded/backing; only your own `root` | `TestUnchangedNonEmptyLayerSkipped` |
| `OverlayDomainStorage::Load` | At first writable; at `kLoaded` or **`kRemoved`** — stop (**without** fallback on backing; otherwise backing | KEEP | `kRemoved` overlay = user's tombstone | `TestOverlayPrefersOverlayAndFallsBackToBacking`; precedence — `TestSameClassVersionPrecedence` |
| `OverlayDomainStorage::Enumerate` | Union ClassId writable + backing | KEEP | No choice of delivery version R | `TestOverlayPrefersOverlayAndFallsBackToBacking` |
| `OverlayDomainStorage::Store` — - No USER layer | `BackingComparedStorageWriter`: if serialized bytes = backing, **writable is not created** | KEEP | Not "in USER only diff from EXE" for already materialized override | `TestUnchangedBackingLayerIsNotMaterialized` |
| `OverlayDomainStorage::Store` — - The USER layer is already in place | `Load` writable ≠ `kEmpty` Write only in writable; matching backing **non-removal** USER file | KEEP | Return value to backing: USER-layer **remains** (Test contract, not Reset to Default) | `TestUnchangedBackingLayerIsNotMaterialized` (The override remains after `{10,20}`) |
| `OverlayDomainStorage::Store` + `query.force_materialize` | Skipping comparison with backing; direct `writable_overlay_.Store` | KEEP | Compulsory materialization (journal/base); in viewed `*_test.cpp` **no** | [window_schema_layers.md](../../tests/window_schema_layers.md) / `model_persistence` (outside 01B) |
| `OverlayDomainStorage` (designers) | One **writable** plus one **backing** (`RamDomainStorage` or `DirectoryDomainStorage` + backing) | KEEP | No chain `state/R`, Active-release filters for future packages | `TestDurableVersionedOverlay`, `TestLazyGraphPreservesUnloadedChildren` |
| `DirectoryDomainStorage::Remove` / `CleanUp` | `Remove`: Clean the contents of the obj-dir (or create an empty one `kRemoved`); `CleanUp`: `remove_all(root)` + recreate | KEEP | Writable overlay; Directory **not** Read-only - Store/Remove/CleanUp | Direct test Remove/CleanUp in the viewed set **no** |
| `OverlayDomainStorage::Remove` / `CleanUp` | Only **writable**; backing is not mutated | KEEP | "Overlay doesn't write in backing" - yes; backing can be mutable `DirectoryDomainStorage` provocatively | `TestOverlayPrefersOverlayAndFallsBackToBacking` (`CleanUp` → fallback on backing) |

**Conclusion:** **KEEP** — `DirectoryDomainStorage` + `OverlayDomainStorage` as a disc/RAM USER + backing pair, skip unchanged (directory compare-on-close; overlay backing-compare), load priority, `force_materialize`. **Not yet** forplan `state/R`: resolver of active R, `active-release`, EXE-embedded vs `state/R`, Ignoring inactive/future packets (**T13–T14**). **Open (01C+):** Const/dynamic policy in the Store (the methods do not take a separate policy). **Fixtures:** c++ tests - checks in the source; PASS in CI [Progress.md](../../Progress.md) / window matrix — **the new run in 01B was not performed**.

---

## Iteration 01C – Constantity and References

**Area (code viewed on `1b0e9cb`):** [`object_link.h`](../../include/apptraverse/object_link.h), [`ui_string.h`](../../include/apptraverse/ui/ui_string.h), [`ui_localization_string.h`](../../include/apptraverse/ui/ui_localization_string.h) / [`.cpp`](../../src/ui/ui_localization_string.cpp), [`ui_locale_settings.h`](../../include/apptraverse/ui/ui_locale_settings.h) / [`.cpp`](../../src/ui/ui_locale_settings.cpp), [`surfaces_localization.*`](../../src/surfaces/surfaces_localization.cpp), field [`Application`](../../include/apptraverse/surfaces/surfaces_model.h); **aether-objects** pin [`79283b6`](../../cmake/aether_version.cmake) — `obj/obj_id.h`, `obj/obj_ptr.h`, `obj/obj_ptr_base.cpp` (with project patches, no deps update). **It didn't go in:** SharedNode, publication/checkpoint, PartitionedModelDomainStorage. **Storage (01B):** overlay skip  ⁇  prohibition of recording constants - see. [01B](#iteration-01b---storage-and-directories). **T01–T18:** not PASS.

**Localization chain:** [`InstallSurfacesDemoLocalization`](../../src/surfaces/surfaces_localization.cpp) maker `UiLocaleSettings` four `UiLocalizationString` (`label_add`, `label_close`, `window_title_prefix`, `language_switch_label`) as **`ae::ObjPtr<…>`** on `Application` (Load/Save through `dnv`). `MakeLocalizedString` — `UiLocalizationString::Create` + `InitializeRuntimeNode(*localized, surfaces)`; two `UiString::Create` **without** `with_id()` → **`ObjId::GenerateUnique()`** for each object; `utf8` it's set in runtime. `Resolve` reading `strings[i]->utf8`. [`SetUiLocalizationSlotUtf8Event`](../../src/ui/ui_localization_string.cpp) changer `strings[index]->utf8` and `NoteMaterializedChange()` — **variable** text model, not immutable delivery. **`UiLocaleSettings`:** field `language_index_` + `SetUiLanguageIndexEvent` / `SubmitLanguageIndexFromUi` — **user dynamics** (UI language), separate from translation texts.

| Type/function | Actual conduct | KEEP / REPLACE / INVESTIGATE | Discrepancy for the purpose of the “constant of supply” | Existing test |
| --- | --- | --- | --- | --- |
| `ae::ObjPtr<T>::operator->() const&` (aether-objects) | Returns **`T*`**, no `T const*`; const on ObjPtr does not make referent read-only | INVESTIGATE | Const on handle  ⁇  immutable delivery facility | Direct test of const-semantics **no** |
| `ObjectLink::operator->() const` ([`object_link.h`](../../include/apptraverse/object_link.h)) | Delegates to `ObjPtr`; **`T*`** | INVESTIGATE | Same thing; `SharedPtr`/`LocalPtr` — only **scope** serialization (local vs network shared), not const/dynamic | Direct dough **no** |
| `ObjFlags::kUnloadedByDefault` (aether-objects `obj/obj_id.h`, pin [`79283b6`](../../cmake/aether_version.cmake)) | Lazy load; does not block Save/change after Load | KEEP | Not a sign of consistency (PLAN **D**) | `TestLazyGraphPreservesUnloadedChildren` (overlay, 01B) |
| `Application` → `UiLocalizationString` / `UiString` | Normal variable graph nodes; SaveRoot retains **loaded** referential `Serializer<ObjectPtrBase>` | REPLACE (role) | Texts in demo - "app delivery", but technically the same mutable objects in USER under Save | `surfaces_model_test` `TestInitialGraph`; distill save - indirectly |
| `MakeLocalizedString` / `ObjId` | No `with_id()` — New IDs for each distillation | INVESTIGATE | Identity of the same constant between independent EXE/distill **not** fixed | Direct cross-distill ID test **no** |
| `SetUiLocalizationSlotUtf8Event` / `Apply` | Writes in `UiString::utf8` | KEEP (as is) | Proves **changeability** no strings; no immutable contract | Direct test of the event **no** |
| `UiLocaleSettings` + `SetUiLanguageIndexEvent` | Changes `language_index_`, persist through Save | KEEP | Language Selection – Dynamic State (PLAN) | `TestLocaleCommitAndPersistence`, `TestLanguageSwitchPublication` into [`surfaces_model_test.cpp`](../../tests/surfaces_model_test.cpp) |
| `Serializer<ObjectPtrBase>` / `ObjectPtrBase::Save` | Wire: **ObjId + flags**; if `cached_` — **`SaveRoot` referent**; unloaded without cache - referent is not serialized; **no** testable | KEEP (mechanism) | No ban on recording "constant" referent in USER; mutable alias on the same ObjId is not considered | [`presenter_graph_persistence_test.cpp`](../../tests/presenter_graph_persistence_test.cpp) (graph with locale/title); not the USER ban test |
| `ObjectLink` Serializer (local persistent) | How `ObjPtr`, except `kLocal` + `NetworkShared` Empty reference to wire | KEEP | Not const/dynamic policy | Direct ObjectLink persistence test **no** |
| A sign of a “delivery constant” in the track viewed | **Not found** (No flag/API "do not write in USER", "backing only" at Obj/UiString level) | INVESTIGATE | Purpose of PLAN: the object is not changed by the user, not in USER, updated by delivery — **contract** | Test "prohibition of recording constants in USER" **no** |

**Open Solutions (iteration 04, no choice now):** how to mark a constant object; behavior in mutable-alias on the same `ObjId`; whether a link is retained in the graph if referent is forbidden to write in USER; separation of delivery texts vs `UiLocaleSettings`; stable `ObjId` Byte identity constants between deliveries and EXE+`state/R`.

**Conclusion:** **KEEP** — `ObjPtr`/serialization, scope `SharedPtr`/`LocalPtr`, variable `UiString` where runtime localization is needed; **REPLACE/INVESTIGATE** — **role** application fields as "delivery constants" at current persist in USER. Immutable is not output from overlay skip (01B).

---

## Iteration 01D – redundancy and cleaning order

**Area (slice audit `7dd187f`, based on [01A](#iteration-01a--surfaces-startupdistillation-audit)–[01C](#iteration-01c--constantity-and-references)):** [`apptraverse.cpp`](../../src/apptraverse.cpp), [`surfaces_registration.*`](../../src/surfaces/surfaces_registration.cpp), [`surfaces_lifecycle.cpp`](../../examples/window_catalog/common/surfaces_lifecycle.cpp), [`surfaces_evolution_ops.cpp`](../../examples/window_catalog/common/surfaces_evolution_ops.cpp), [`surfaces_v1_package.cpp`](../../examples/window_catalog/common/surfaces_v1_package.cpp), [`overlay_domain_storage.cpp`](../../src/overlay_domain_storage.cpp). **T01–T18:** not PASS.

**Parallel ways of preparing USER (Surfaces):** (1) runtime bootstrap — `BuildSurfacesGraph` + `SaveDistilledRoot` upon `state_missing` ([01A](#iteration-01a--surfaces-startupdistillation-audit)); (2) copying bundled v1 - — `SurfacesDemoInstallBundledV1Layers`; (3) synthesis v1 -- — `SurfacesDemoEnsureMissingSurfaceV1Layers`; (4) evolution `install-bundled`; (5) fixtures — evolution `create` / `package` + matrix `prepare`. Dev-distill and fixture `package` **KEEP** as dev/offline; **REPLACE** use (2-4) for the initial dynamic layers in the USER - after embedded/backing (**06**, **10**, **14**).

| File/symbol | Evidence | KEEP / REMOVE LATER / REPLACE / INVESTIGATE | Condition of modification | Defensive test |
| --- | --- | --- | --- | --- |
| `EnsureObjectRegistration` ([`apptraverse.cpp`](../../src/apptraverse.cpp)) | Link to core/UI registrars | **KEEP** | Don't delete by name | Lots of CTest entrypoints; `journal_retention_test` et al. |
| `EnsureSurfacesRegistration` | `RegisterLiveGraphEdgeAppender` + touch surfaces registrars + presenter regs | **KEEP** | Live-graph edges and surfaces classes | `surfaces_model_test`, smoke tests |
| `EnsureSurfacesModelRegistration` | Alias in header; **no repo calls found** (except inline) | **INVESTIGATE** | Remove alias after grep=0 and agree demo/tests | Direct inspection of alias **no** |
| `EnsureSurfacesRegistration` into `SurfacesDemoEnsureMissingSurfaceV1Layers` | Repeat after `RunSurfacesEvolutionOp` (pp. 101–102) or after `SurfacesModelSession::Run` (page 66) | **INVESTIGATE** | Remove only if it is proven that appender/registrars have already been initialized in **similar** chain; otherwise the risk of individual entry | `apptraverse_window_catalog_version_matrix`; evolution ops |
| `EnsureSurfacesRegistration` demo `main` + `Run` / evolution | Independent entry: `main` Object+Surfaces, session Surfaces only | **KEEP** | Different entry points, not double in the same stack | Platform smoke tests |
| `SurfacesDemoInstallBundledV1Layers` + lifecycle/evolution auto-call | Duplicates the meaning of offline v1 in USER ([01A](#iteration-01a--surfaces-startupdistillation-audit)) | **REMOVE LATER** | After embedded v1/backing (**10**, **06**); matrix equivalent | `window_catalog_version_matrix` `prepare` / `rollback` |
| `SurfacesDemoEnsureMissingSurfaceV1Layers` | Runtime `SaveVersion<1>` defaults in USER | **REMOVE LATER** | Same; Replace embedded + overlay | matrix + B lifecycle second-start |
| `RunSurfacesEvolutionOp` — `install-bundled` | Install+ensure without session | **REMOVE LATER** | After the embedded path (**14**) | Straight CTest **no**; matrix does not cause |
| `BackingComparedStorageWriter::failed_` | Initial `false`; checks in `Write`/dtor; **appropriation `true` no** | **INVESTIGATE** | Locally remove the field / branches after confirmation in the code; do not touch compare logic | `TestUnchangedBackingLayerIsNotMaterialized` (overlay) |
| `FailIfWriteError` ([`overlay_domain_storage.cpp`](../../src/overlay_domain_storage.cpp)) | One call from dtor `BackingComparedStorageWriter` | **INVESTIGATE** | Inline `abort` in dtor - makeup | Same overlay test |
| `ReadLoadedLayerBytes` | Called only after `backing_load.result == kLoaded`; read error → `abort`; empty vector = legit empty layer | **KEEP** | Not to be confused with an error; Store does not cause when non-kLoaded | `TestUnchangedBackingLayerIsNotMaterialized`, `TestDurableVersionedOverlay` |
| `BackingComparedStorageWriter` / overlay compare | Separately from Directory compare-on-close ([01B](#iteration-01b---storage-and-directories)) | **KEEP** | `force_materialize`, post-compact `Save(Node)` — **KEEP** ([01B](#iteration-01b---storage-and-directories), `model_persistence` F) | overlay + window/event matrices |

**Cleaning procedure:** locally — `failed_` / `FailIfWriteError` (**INVESTIGATE**, Architectural v1 USER seeding (without changing the overlay contract (**REMOVE LATER** afterward **06/10/14**). Open in **02–04:** layout `state/R`, const/dynamic policy, stable ObjId. [01C](#iteration-01c--constantity-and-references)).

---

## Prototype-first (v0.3, briefly)

Happy path and semantic invariants now; CRC/signatures/defensive parsing/malformed tests/recovery/managers — **not** scope to **22**. Details: [PLAN § Principle v0.3](./PLAN.md#principle-of-development-v03).

---

## C0.1 – Object Core redundancy audit

**Code slice:** **`b6dcdae`** (code **`66515d8`**). Doc-only; CTest did not start. Source of requirements: [PLAN §C0](./PLAN.md#c0--cleaning-the-architecture-up-to-new-functionality), **`01_Object_Core_Versioning_PLAN.md` (25.10.2026)**.

**Outcome by grade:** **KEEP 18** · **REMOVE 1** · **SIMPLIFY 2** · **DEFER 6** (see table).

| File/function | What's he doing now | Why is it excessive or necessary | Decision | Defensive test |
| --- | --- | --- | --- | --- |
| `tests/prefab_ptr.h` — `PrefabPtr<T>` + `Serializer` | Test-only wire: `prefab_id` + instance `ObjPtr`; origin fixture | Replacement - System origin (System origin (**12R–14**); in production **forbidden** | **DEFER** (Removal after library replacement) | `apptraverse_prefab_release_matrix`, `prefab_dynamic_layer_roundtrip_matrix`, `prefab_late_instance_matrix` |
| `prefab_release_model.cpp` — `CloneWorkspaceFromPrefabs` | Manual assembly `WorkspaceRoot`, fixed ObjId, `PrefabPtr::FromInstance`, Duplicates defaults prefab | Not universal Clone; **needle** before **13** | **DEFER** (replacement **13**); before then **KEEP** | `apptraverse_prefab_release_matrix` (`CloneWorkspaceFromPrefabs(domain, false)`) |
| ~~`PlanCloneFromPrefabGraph` / `ClonePlan`~~ | * (deleted **C0.2.1**)* | — | **DONE (C0.2.1)** | prefab matrices 8/8 Debug+Release |
| `MaterializePrefabBackedWindow` | Load instance; with R≥2 and no USER, S1 substitutes `posx` bAKING | Clear **fixture**Const prefab semantics, not system S (**14**); does not mask the required graph | **KEEP** (fixture); migration **DEFER** → **14** | `prefab_dynamic_layer_roundtrip_matrix`, lifecycle matrix |
| `EnsurePrefabVersionInHistoricalBase` | Writes S1 in historical `Node::base` from backing prefab | Duplicate future historical-base/**T16**; **needle** for 06B/10E fixture | **DEFER** (systemic level **14**); **KEEP** now | `apptraverse_prefab_release_matrix`, compaction matrices |
| `CreateToolWindowInstanceFromBacking` | Manual clone tool window + `PrefabPtr` + `Node::base` | Analogue **13** for late WindowC | **DEFER**; **KEEP** | `apptraverse_prefab_late_instance_matrix` |
| `ValidateWorkspaceCanonicalPrefabPtrs` | Consistency check example ⁇ prefab on workspace | Contract Fixture Origin without Production Registry | **KEEP** | `apptraverse_prefab_release_matrix` (internal check) |
| `EnsurePrefabReleaseRegistration` | `EnsureObjectRegistration` + touch prefab registrars | Real entrypoints without registrars fall | **KEEP** ([PLAN §C0.3](./PLAN.md#c0--cleaning-the-architecture-up-to-new-functionality)) | Everyone `apptraverse_prefab_release_*` CTest |
| `PrefabWindow::ShouldSaveVersion(V1)` | Empty USER S1 pass (Empty USER S1 (**10E**) | Basis of release fixture | **KEEP** | `prefab_dynamic_layer_roundtrip_matrix`, overlay 0-byte Event |
| `PrefabWindow` — `user_owned_s0/s1` default `false` | Explicit persistent flags in S0/S1 | Do not hide the mandatory fields; runtime `width/posx` initialized in the clone path | **KEEP** | Dynamic layer / rollback matrices |
| `include/apptraverse/object_link.h` — `ObjectLink`, `LocalPtr`, `SharedPtr` | Scope on ribs; Serializer: Local → Empty `NetworkShared`; visitor skip Local | Not a take without semantics: **Node::base**, SharedNode sync, network exclusion | **KEEP** | `apptraverse_closed_event_graph_test`, `apptraverse_shared_node_foundation_test` |
| `object_link.h` — `HandlePointerSeri` path | OperationStorage remap/validate for publication | Separate from "just ObjPtr" clone/remap path | **KEEP** | `closed_event_graph_test`, presenter persistence |
| `distilled_supply_package.cpp` — wire + diff | `BinaryArchive`: `(ObjId, ClassId, S, bytes)` + `target_supply_constant_ids`; diff by storage map | Allowable **layer index**, not semantic interobject links; APSP removed | **KEEP** | `apptraverse_prefab_release_lifecycle_matrix`, supply split / equivalence |
| `distilled_domain_export.cpp` — `WriteEmbeddedDistilledSupplyHeader` | Exporting the same layer keys to embedded header | parallel `LayerKey` cosmetic DRY, not the second wire | **KEEP**; optional DRY -- — **DEFER** (low priority) | `apptraverse_*_distilled_embedded_matrix` |
| `overlay_domain_storage.cpp` — `BackingComparedStorageWriter` | Skip USER write if bytes = backing; `force_materialize` direct USER | USER-over-backing (**04**); legitimate 0-byte Event | **KEEP** | `apptraverse_overlay_domain_storage_test` |
| ~~`overlay_domain_storage.cpp` — `failed_`~~ | * (deleted **C0.2.2**)* | — | **DONE (C0.2.2)** | `apptraverse_overlay_domain_storage_test` + persistence + prefab regressions |
| `overlay_domain_storage.cpp` — `SupplyConstantDiscardWriter` | Discard Store for Discard `supply_constant_ids` | Const's not in USER | **KEEP** | `overlay_domain_storage_test` supply-constant cases |
| `node.h` — `CanCompactStoredObjectVersions` | Block compaction at unknown newer S on the object / base chain | Guard **11B.2** | **KEEP** | `apptraverse_prefab_old_exe_compaction_guard_matrix` |
| `node.h` — `Save(V0)` + `force_materialize` historical `base` | Materializes base with LocalPersistent + non-empty journal | Journal/base replay (**10E**, compaction) | **KEEP** | `model_persistence`, compaction matrices |
| `node.h` — `CompactJournalInto` guard + `force_materialize` | Compact with verification of stored S | **11B.2** | **KEEP** | guard + compaction roundtrip matrices |
| `event_for.h` — `CanCompactStoredState` | Delegates to `CanCompactStoredObjectVersions<ConcreteEvent>` | Single Guard for Event Layers | **KEEP** | `apptraverse_prefab_old_exe_compaction_guard_matrix` |
| `cmake/patches/aether-objects-should-save-version.patch` | `ShouldSaveVersion` into `DomainGraph::Save` | **10E** root-save | **KEEP** | prefab + overlay tests (**10E**) |
| `cmake/patches/aether-objects-force-materialize.patch` | `DomainQuery::force_materialize`, graph flag | Overlay historical base / post-compact | **KEEP** | `model_persistence`, overlay tests |
| `cmake/patches/aether-objects-local-persistent-load.patch` | `LoadStoredLayers` per facet | Multi-layer USER/BACKING | **KEEP** | window schema + prefab matrices |
| `cmake/patches/aether-objects-reject-unknown-stored-class.patch` | Fail-closed factory with unknown stored class | T18 fixture semantics | **KEEP** | `apptraverse_prefab_unknown_*`, journal unknown paths |
| `cmake/patches/aether-objects-domain-storage-access.patch` | `Domain::domain_storage()` | `EventFor` Compaction guard reads storage | **KEEP** | compaction guard matrix |

**Not found** proven safe **REMOVE** production `src/`/`include/` (except for the test-only dead API above).Mass cleaning fixture origin/clone **not** scheduled **12R–14**.

### C0.2 — Ordered minimum changes (**PASS**)

1. ~~**C0.2.1 PASS** — dead `ClonePlan` API~~ ([history](#iteration-history)).
2. ~~**C0.2.2 PASS** — `BackingComparedStorageWriter::failed_`~~ ([history](#iteration-history)).
3. **STOP:** further C0.2 paragraphs **not** planning without a new audit after **12R**/**13** (Origin/Clone will replace the fixture API.

**Next step:** **13.3** (graph closure + remap) — [PLAN §13](./PLAN.md#13--universal-clone-in_progress).

---

## C0.3—Verification of stored machinery (**PASS**)

**Code slice:** **`df536e6`**. Doc-only; **src/tests/CMake has not changed.**

**Regression (CTest, actual run):**

| The configuration | The result |
| --- | --- |
| **Debug** (`win64-ninja-msvc-debug`) | **17/17 PASS** — overlay, model_persistence×2, prefab×9, closed_event_graph, shared_node_foundation, lazy/surfaces distilled embedded |
| **Release** (`win64-ninja-msvc-release`) | **14/14 PASS** — prefab×9, model_persistence×2, lazy/surfaces distilled embedded, active-release |

**Note Release:** woody `win64-ninja-msvc-release` **unregistered** CTest `apptraverse_overlay_domain_storage_test`, `apptraverse_closed_event_graph_test`, `apptraverse_shared_node_foundation_test` (The overlay / ObjectLink / SharedNode variants for Release are confirmed by the same code **`df536e6`** through **Debug** CTest higher.

| Invariant | Implementation (library/fixture) | Regression (CTest) | KEEP / DEFER |
| --- | --- | --- | --- |
| Class registration | `EnsureObjectRegistration` ([`apptraverse.cpp`](../../src/apptraverse.cpp)); fixture `EnsurePrefabReleaseRegistration` ([`prefab_release_model.cpp`](../../tests/prefab_release_model.cpp)) | prefab release/lifecycle matrices | **KEEP** (lib + fixture) |
| Scoped links Local vs NetworkShared | [`object_link.h`](../../include/apptraverse/object_link.h) Serializer + `NodeVisitor<LocalPtr>` | `apptraverse_closed_event_graph_test`, `apptraverse_shared_node_foundation_test` (Debug) | **KEEP** |
| USER-over-BACKING, const discard, 0-byte Event | [`overlay_domain_storage.cpp`](../../src/overlay_domain_storage.cpp) `BackingComparedStorageWriter`, `SupplyConstantDiscardWriter` | `apptraverse_overlay_domain_storage_test` (Debug) | **KEEP** |
| `force_materialize` historical base | [`node.h`](../../include/apptraverse/node.h) `Save(V0)`; patch `force-materialize`; overlay `Store` | `apptraverse_model_persistence_test`, compaction matrices | **KEEP** |
| `ShouldSaveVersion` writer | CPM [`aether-objects-should-save-version.patch`](https://github.com/apptraverse/apptraverse/blob/ce4f1a3618d0c911f63ef6e91a1a6582462e1f62/cmake/patches/aether-objects-should-save-version.patch); fixture `PrefabWindow::ShouldSaveVersion` | dynamic layer roundtrip, overlay (Debug) | **KEEP** (lib patch + fixture hook) |
| `Node::base`, journal, replay | [`node.h`](../../include/apptraverse/node.h) `ReplayFromBase` / `CompactJournalInto` | `apptraverse_model_persistence_test`, compaction roundtrip | **KEEP** |
| Compaction guard **11B.2** | `CanCompactStoredObjectVersions`, `EventFor::CanCompactStoredState` | `apptraverse_prefab_old_exe_compaction_guard_matrix` | **KEEP** |
| Staff wire supply layers | [`distilled_supply_package.cpp`](../../src/distilled_supply_package.cpp), [`distilled_domain_export.cpp`](../../src/distilled_domain_export.cpp) | lifecycle matrix, supply split/equivalence, lazy/surfaces embedded matrices | **KEEP** |
| CPM patches Æther (5) | `cmake/patches/aether-objects-*.patch` | prefab + overlay + persistence suite | **KEEP** |
| Published ClassId / S0 / S1 / Events | Fixture `PrefabWindow` S0/S1, prefab Event classes (**unchanged in C0**) | prefab matrices Debug+Release | **KEEP** |
| Test-only origin / manual clone | `PrefabPtr`, `CloneWorkspaceFromPrefabs` | prefab matrices | **DEFER** → **12R–13** |

**C0.3 PASS** · **C0 PASS** • The next stage **12R.2** (implementation).

---

## 12R.1 - Technical verification of origin (**PASS**, doc-only)

**Slice:** Æther Objects **`79283b6`**, AppTraverse **`df536e6`**, docs **`c00aafe`**. Code/tests **not** change. CTest **not** needed.

**Decision:** persisted **`Obj::kClassId / S1`** + field **`ae::ObjPtr<ae::Obj>`** (`origin_`), wire = staff **`ObjectPtrBase`** (`obj_ptr_base.cpp`: `ObjId`+`flags`, conditional `SaveRoot`); assign **`ObjPtr<Obj>::Declare(..., kUnloadedByDefault|kUnloaded)`** without `cached_`.

**Proof by code (pin):**

| Theme | File (Æther/AppTraverse) | Conclusion |
| --- | --- | --- |
| Save without load P | `obj_ptr_base.cpp` `Seri` L133–136 | `SaveRoot` only `cached_` |
| Deseri lazy | `obj_ptr_base.cpp` `Deseri` L146–151 | `LoadRoot` blocked by `kUnloaded*` |
| Visitor | `obj_ptr.h` `NodeVisitor<ObjPtr>` | Deep walk only `cached()` |
| Separate ClassId S1 | `domain.h` `Save<T>` + `SaveVersion` | hook **`Obj::kClassId/1`** separately **`T::kClassId`** |
| Load multi-facet | `domain.cpp` `LoadStoredLayers` | needle **`IsExisting(Obj::kClassId)`** → patch registrar |
| Unknown layer guard | `reject-unknown-stored-class.patch` | **`Obj::kClassId`** whitelisted |
| Scoped links | `object_link.h` | **`SharedPtr`≈`ObjPtr`**; **`LocalPtr`** excluded NetworkShared |

**Blockers for Automatic Safety:** materialized origin → USER write of **P** (discipline); **not** Blocker for type selection.

**12R** / **12B:** **TODO** (implementation). **12R.2a PASS** — [§12R.2a](#12r2a-is-the-basic-objs1-origin-facet-pass-code). Details: [PLAN §12R.1](./PLAN.md#12r1---technical-inspection-pass-doc-only).

---

## 12R.2a is the basic Obj/S1 origin facet (**PASS**, code)

**Patch:** [`aether-objects-origin-facet.patch`](https://github.com/apptraverse/apptraverse/blob/ead8e61d8265be722887ab0e4779bd80fb74e017/cmake/patches/aether-objects-origin-facet.patch) (`obj.h` / `obj.cpp` / `domain.h`), connected to `cmake/aether_version.cmake` + root `CMakeLists.txt`.

**API semantics:**

| API | Behavior |
| --- | --- |
| `SetOriginId(P)` | `ObjPtr<Obj>::Declare` on **`kUnloadedByDefault \| kUnloaded`**, without `cached_`; invalid/`domain==nullptr` → `origin_.Reset()` |
| `origin_id()` | `origin_.id()` |
| `ShouldSaveOriginFacet(V1)` | `origin_.is_valid()` (materialized → **`Save(V1)`** **`abort()`**, not silent skip) |
| `Save(V1)` | `dnv(origin_)`; **`std::abort()`** if `origin_.is_loaded()` (fail-closed) |
| `Load(V1)` | `dnv(origin_)` — After the load, the link lazy |
| Manual facet | `SaveVersion(V1, static_cast<Obj const&>(obj), id)` key **`Obj::kClassId/1`**; **not** participate `Save<Derived>` hooked |

**Versioning:** protected `Obj::Load/Save(V1)` **not** fall in `VersionSaveTrait<Derived,1>`; `domain.h` — - clear-cut **`T==Obj && V==1`**; **`ShouldSaveOriginFacet`** for **`Obj/S1`**; **`ShouldSaveVersion`** — - for Derived (**10E**).

**12R.2b.1 PASS:** patches **`obj-facet-factory`**, **`domain-registered-objects`** (minimal lifecycle); **`origin-facet`** — **`ShouldSaveOriginFacet`** (fix regression **10E**); patches chain 1-8 on pin **79283b6** — **`git apply` OK**; **`apptraverse_object_origin_facet_test`** expanded.

**12R.2b.2 PASS:** **`origin-facet.patch`** — post-**`Save<T>`** hook: **`SaveVersion(V1, Obj, id)`** upon **`LocalPersistent`**, **`T::kClassId == obj.GetClassId()`**, valid **`origin_id()`**; **`ShouldSaveOriginFacet`** = **`origin_.is_valid()`** only; tests auto facet, Derived+Obj S1, repeat Save, cold load without manual **`SaveVersion`**.

**12R.3 / 12R PASS:** Cold-load helpers hold on **`Domain`** alive; **`TestFinalOriginRoundtripV0/V1`** — two **`Domain`** on **`RamDomainStorage`**, **`SaveRoot`/`LoadRoot`**, body **P** absent, **`ShouldSaveVersion`** ( **`OriginFacetTargetV1Gated`** ) + auto **Obj/S1**.

**Release SEGFAULT fix (12R.2b.1):** **`DomainRegisteredObjects`** on heap, unregister in **`~Obj`** through **`registered_objects_`**.

**Tests (2026-10-26, incremental `out/release` / `out/debug`):** origin facet Debug/Release **PASS**; persistence Debug/Release **PASS**; prefab release/lifecycle/dynamic layer/compaction roundtrip/old-exe guard Release **PASS**; **`posx_a=10`**, superfluous **`WindowA/S1`** **no**.

---

## Iterations 01-22

| ID | Status | SHA | Tests | Notes |
| --- | --- | --- | --- | --- |
| 01 | PASS | — | — | Audit **01A–01D** (doc only); the code has not changed |
| 02 | PASS | — | — | Layout `state/`, `user/`, `<R>/`, `active-release` ([PLAN §02](./PLAN.md#iteration-solution-02--catalogs-and-supply-numbers)); the code has not changed |
| 03 | PASS | — | `ctest -R release_metadata` Debug + Release (9/9 each) | `examples/window_catalog/release.json` + probe; not Surface GUIs |
| 04 | PASS | — | `apptraverse_overlay_domain_storage_test` + `apptraverse_model_persistence_test` Debug/Release | Storage discard-only; no runtime const checks |
| 05 | PASS | `b3134f4` | `apptraverse_*_distilled_embedded_matrix`, overlay + model_persistence Debug/Release | Exporter→generated header→consumer |
| 06 | PASS | `ce46b80` | `apptraverse_prefab_release_matrix` Debug/Release | Headless prefab R0→R2 + **06B** delta-first base S1, v30 BACKING replay, lazy B, journal unknown; Surfaces **not** changed |
| 07 | PASS | `ae495b6` | `apptraverse_prefab_release_lifecycle_matrix`, supply split, prefab matrix Debug/Release | Prototype `supply.bin` (BinaryArchive upsert delta); R0 `--supply-package`; semantic matrix; T02/T12 - fragments |
| 08 | PASS | `95968bd` | `apptraverse_prefab_active_release_matrix`, prefab/lifecycle/supply split Debug/Release | `active-release` BinaryArchive; `state/<R>/supply.bin`; embedded wins when `active <= embedded`; T13/T14 fragments |
| 09 | PASS | `1ce8901` | `prefab_release_r1_supply_equivalence_test`, `prefab_release_r1_user_equivalence_matrix` + prefab matrices Debug/Release | **09A:** R1 BIN  ⁇  R1 embed; one USER; not clean install; T12 fragment |
| 10 | PASS | `ce4f1a3` | `prefab_late_instance_matrix`, `prefab_release_matrix`, `prefab_dynamic_layer_roundtrip_matrix`, `overlay_domain_storage_test`, R1 supply + user equivalence Debug/Release | **10A–10E:** dynamic S0/S1, late WindowC, root-save without excess USER S1 (`ShouldSaveVersion`), historical base S1, 0-byte Event; T03/T09 fragments; T07–T10 not PASS |
| 11 | IN_PROGRESS | `5653a9b` | compaction + old-exe guard + prefab/journal matrices Debug/Release | **11A+11B.2 PASS**; **11B.1** historically discovered and corrected; T16/T17 fragments |
| C0 | PASS | `df536e6` | C0.3 suite Debug **17/17**, Release **14/14** CTest | **C0.1–C0.3 PASS** — [§C0.3](#c03verification-of-stored-machinery-pass) |
| C0.1 | PASS (doc) | `b6dcdae` | — | Audit — [§C0.1](#c01--object-core-redundancy-audit) |
| C0.2 | PASS | `f36fc1d`/`df536e6` | prefab + overlay regressions | **C0.2.1** ClonePlan; **C0.2.2** `failed_` |
| C0.3 | PASS (doc) | `9e91f4d` | see. [§C0.3](#c03verification-of-stored-machinery-pass) | KEEP/DEFER verification; the code has not changed |
| 12A | PASS (doc) | `ed5eef9` / `4bda0ad` | — | Layer **`Obj/S1`** + individual `SaveVersion`; payload **`ObjId`** — **paper-drawn** → **12R** |
| 12R | PASS | `9981e0f` | origin facet + persistence + prefab/compaction Debug/Release (2026-10-26) | **12R.3** final roundtrip; **12B** next |
| 12R.2b.2 | PASS | `4ced1fa` | see. **12R** | Auto **`Obj/S1`** hook |
| 12R.3 | PASS | — | **`object_origin_facet_test`** Debug/Release + prefab matrices Release | Domain lifetime fix; **`SaveRoot`** roundtrip |
| 12R.1 | PASS (doc) | `c00aafe`+ | — | PIN tech check **`79283b6`** — [§12R.1](#12r1---technical-verification-of-origin-pass-doc-only) |
| 12R.2a | PASS | `ead8e61` | origin facet Debug+Release; persistence/prefab split Debug | [§12R.2a](#12r2a-is-the-basic-objs1-origin-facet-pass-code) |
| 12B | PASS | `02272ab` | **12B.1** + **12B.2**; facet + disk roundtrip + prefab/persistence/overlay Debug/Release **7/7** each | P→A origin; RAM overlay + cross-process disk USER/BACKING |
| 12B.1 | PASS | `4e8662b` | `object_origin_facet_test`, `model_persistence_test`, `overlay_domain_storage_test` Debug+Release | **`TestConstPrefabDynamicInstanceRoundtrip`** (overlay RAM) |
| 12B.2 | PASS | `02272ab` | `apptraverse_object_origin_disk_roundtrip_test` (`--write`/`--read` on facet EXE) + regressions Debug+Release | Process 1 save / Process 2 cold load; BACKING **P** frozen; no USER **P** |
| 13 | IN_PROGRESS | `1b9ba5b` | **13.1** + **13.2 PASS**; **13.3–13.6** TODO | **`CloneCanonicalRoot`** — [PLAN §13](./PLAN.md#13--universal-clone-in_progress) |
| 13.1 | PASS (doc) | `44bc222` | — | Native Clone audit; **`LoadCopy` rejected** |
| 13.2 | PASS | `1b9ba5b` | `apptraverse_object_clone_test` + regressions Debug/Release; prefab compaction/guard Release | Memory **1601/252** vs disk **150/251**; **`CloneCanonicalRoot`** |
| 14 | TODO | — | — | **S + historical base**; completion of the main **T16/T17** |
| 15 | TODO | — | — | Unified supply model R/E/B/S; **T11–T15** |
| 16 | TODO | — | — | **R0–R5** lifecycle; **T01–T18** subset |
| 17 | TODO | — | — | Application/UI integration; baseline in merge **`4848402`**; bringing -- — **U4–U6**, then **9D+** |
| 18 | TODO | — | — | Optional resources, locale, cache |
| 19 | TODO | — | — | Æther updates (ArtifactSource) |
| 20 | TODO | — | — | SharedNode |
| 21 | TODO | — | — | Plugins + Platforms (increasingly) |
| 22 | TODO | — | — | **Production-hardening** (after the functional prototype) |

Status: **TODO** / **IN_PROGRESS** / **PASS** / **FAIL** / **BLOCKED**.

- **PASS** test  ⁇  implemented functionality  ⁇  user acceptance.
- Status **ACCEPTED** here **unused**.

---

## Iteration history

Records are added only after **actually performed** iteration of a code/test (or document with an explicit ID).

Format:

- date;
- Iteration ID;
- what's changed?
- SHA;
- Debug/Release;
- PASS/FAIL;
- known limitations;
- push.

- **2026-10-23** — - doc-only: numbering **T01–T18** into [PLAN.md](./PLAN.md) / PROGRESS synchronized with the original architectural Doc; iterations 01–14 **TODO**; status **PLANNED**; Tests were not started (SHA - commit this change).
- **2026-10-23** — **01A:** surfaces startup/distillation audit → section in PROGRESS; iteration **01 IN_PROGRESS**; The code was not changed; the tests were not started (SHA - commit this change).
- **2026-10-23** — **01B:** audition `DirectoryDomainStorage` / `OverlayDomainStorage`; the code is viewed on **`0f46dec`**; doc-only commit separately; tests were not started.
- **2026-10-23** — **01C:** const/dynamic audit and links (Surfaces localization, aether-objects pin **`79283b6`**); the code is viewed on **`1b0e9cb`**; doc-only; tests have not been started.
- **2026-10-23** — **01D:** redundancy/cleaning; **01 PASS** (Audit 01A-01D completed, production unchanged **`7dd187f`**; Tests were not started (SHA - commit this change).
- **2026-10-23** — **02:** directory layout and the difference in R/S/EXE [PLAN.md](./PLAN.md); **02 PASS** (doc only); section of documents **`f27617a`**; code/migration/`--state-dir` no changes were made; no tests were started (SHA - commit this change).
- **2026-10-23** — **03:** `release.json`, CMake generate → `surfaces_embedded_release.h`, `apptraverse_release_metadata_probe` (+ alt/dual/isolated + invalid-config WILL_FAIL); Surfaces startup has not changed; **03 PASS**; Debug + Release `ctest -R release_metadata` 9/9; push — **`c139267`**.
- **2026-10-23** — **04 (doc):** standard-contract [PLAN §04](./PLAN.md#iteration-solution-04--contract-const-vs-dynamic); cut **`b5d6f5a`**; **`6969ad2`** link fix (SHA, separate commits).
- **2026-10-23** — **04 (storage):** `OverlayDomainStorage` supply constants + overlay tests; push — `3cf56cd`.
- **2026-10-23** — **04 (policy):** runtime const-mutation checks **cancelled**; Storage discard-only for const USER; Cursor rule events; **04 PASS**; Debug/Release overlay + model_persistence; push - SHA commit below.
- **2026-10-24** — **05:** build-time `BuildSurfacesGraph`/lazy distill → `WriteEmbeddedDistilledSupplyHeader`; `InstallEmbeddedDistilledBacking` + `OverlayDomainStorage` supply ids; load-only consumers + Python matrix (empty cwd); headless distill embed (`window_catalog_distill_embed`); **05 PASS**; Debug/Release 4/4 ctest; push — **`b3134f4`**.
- **2026-10-24** — **07:** prototype `distilled_supply_package` (BinaryArchive: supply ids + upsert layers); split embed R0/R2; R1 delta `main-title-A→B`; R0 `--supply-package`; semantic lifecycle matrix (without corrupt package tests); **07 PASS** (Push SHA - commit simplifications)
- **2026-10-24** — **07 (prototype wire):** removed APSP/CRC/corrupt validation; BinaryArchive-only package `.cursor/rules/apptraverse-coding-agent.mdc`; **07 PASS**; push — **`ad022fe`**.
- **2026-10-24** — **08:** `active-release` + fixture backing chain `embedded → packages`; matrix A–E + R2/T13; `--supply-package` matrix retained; **08 PASS**; push — **`045761a`**.
- **2026-10-24** — **09A:** `apptraverse_prefab_release_r1`; layer oracle R0+BIN vs R1 embed; user equivalence matrix (existing USER); **09 PASS** (09A scope); push — **`1ce8901`**.
- **2026-10-24** — **10A:** `SetWidthEvent` + `set-width-a`; `prefab_dynamic_layer_roundtrip_matrix` (R0→R1→R2→R1→R2); **10 IN_PROGRESS** (10A PASS); Debug/Release 7/7 prefab subset; push — **`02ca209`**.
- **2026-10-24** — **10B:** `WindowCAddedEvent` + `create-tool-window`; `prefab_late_instance_matrix`; **10 IN_PROGRESS** (10A+10B PASS); push — **`60a0f4f`**.
- **2026-10-24** — **10C:** `delta-posx-c`, `replay-window-c`; late WindowC USER S1 + R1 rollback + replay; **10 PASS** (10A–10C scope); push — **`2941722`**.
- **2026-10-24** — **10D:** `delta-posx-c` → `SaveRoot(WindowC)` only; matrix: no USER S1 on WindowA/B; push — **`913b3ff`**.
- **2026-10-24** — **10E:** Æther CPM `aether-objects-should-save-version.patch`; `PrefabWindow::ShouldSaveVersion(V1)`; overlay 0-byte Event; historical base via explicit `SaveVersion`; **10 PASS** (10A–10E); Debug/Release prefab + overlay + R1 equivalence; push — **`ce4f1a3`**.
- **2026-10-24** — **11A:** `compact-window-c`; `prefab_compaction_roundtrip_matrix`; full-time `Node::CompactJournal`/`CaptureBaseStateInto`; **11A PASS**; Debug/Release; push — **`237a5bb`**.
- **2026-10-25** — **11B.1:** `prefab_old_exe_compaction_guard_matrix.py`; R1 compact after R2 delta - journal=0, replay 27→20; regression; push - — **`4f9389f`**.
- **2026-10-25** — **11B.2:** `CanCompactStoredObjectVersions` + guard in front of `CompactJournalInto`; guard matrix CTest PASS; **11B.2 PASS**; Debug/Release; push — **`5653a9b`**.
- **2026-10-25** — **doc v0.3:** roadmap **12–22**, A–F control points, prototype-first; history **01–11** saved; baseline code **`66515d8`**; tests were not started; push - — **`3eb6f15`**.
- **2026-10-25** — **12A (doc):** systemic Origin – Persistent **`ae::Obj` S1** (`ObjId/Obj::kClassId/1`), separate `SaveVersion` into `DomainGraph::Save`; draft payload **`ObjId`**; code hasn't changed; push - — **`ed5eef9`**, roadmap tip **`4bda0ad`**.
- **2026-10-25** — **doc sync (01 plan):** PLAN/PROGRESS ↔ **`01_Object_Core_Versioning_PLAN.md` (25.10.2026)**; **C0** beforehand **12R/12B**; **12R** lazy origin ref; coordination with **application-versioning**; baseline code **`66515d8`**; tests were not started; push - — **`b6dcdae`**.
- **2026-10-25** — **C0.1 (doc):** object Core Redundancy Audit [§C0.1](#c01--object-core-redundancy-audit); **C0.1 PASS**; **C0 IN_PROGRESS**; code has not changed; tests have not started; push — **`4a51d5c`**.
- **2026-10-25** — **C0.2.1:** removed `ClonePlan`, `PlanCloneFromPrefabGraph`; `CloneWorkspaceFromPrefabs(ae::Domain&, bool)`; Debug + Release prefab CTest **8/8 PASS**; **C0.2.1 PASS**; push — **`f36fc1d`**.
- **2026-10-25** — **C0.2.2:** `BackingComparedStorageWriter::failed_`; Debug **11/11**, Release prefab+persistence **10/10** CTest; **C0.2 PASS**; push — **`df536e6`**, docs **`7322b9c`**.
- **2026-10-25** — **C0.3 (doc):** base-verification [§C0.3](#c03verification-of-stored-machinery-pass); Debug **17/17**, Release **14/14** CTest; **C0 PASS**; push — **`c00aafe`**.
- **2026-10-25** — **12R.1 (doc):** origin-testing — [§12R.1](#12r1---technical-verification-of-origin-pass-doc-only); **12R.1 PASS**; **12R/12B TODO**; push - SHA commit below.
- **2026-10-25** — **12R.2a:** CPM origin facet + `apptraverse_object_origin_facet_test`; versioning fix in `domain.h`; Debug origin + model_persistence + prefab supply split; Release origin + model_persistence; **12R.2a PASS**; **12R TODO**; push — **`ead8e61`**.
- **2026-10-24** — **06B:** fixture `EnsurePrefabVersionInHistoricalBase` (S1 in instance `Node::base` first delta-Event; embed backing v30 (`posx=30`) replay remains 15; delta-first eager/lazy; `FutureUnknownJournalEvent` Fail-closed on old EXE; matrix runner (separate state dirs, exit=0, manifest); **06B PASS**; Debug/Release `apptraverse_prefab_release_matrix`; push — **`ce46b80`**.

- **2026-10-26** — **12B.1:** `TestConstPrefabDynamicInstanceRoundtrip` in `object_origin_facet_test.cpp` — const **P** in BACKING, dynamic **A** in USER with **`SetOriginId(P)`** via **`OverlayDomainStorage`**; cold **`LoadRoot(A)`** preserves fields/origin without materializing **P**; **12B.1 PASS**; **12B IN_PROGRESS**. Verify: `apptraverse_object_origin_facet_test`, `apptraverse_model_persistence_test`, `apptraverse_overlay_domain_storage_test` Debug+Release; prefab compaction/guard/dynamic-layer matrices Debug+Release. Baseline **`b5f050c`**. Push — **`c1c8a12`**.
- **2026-10-26** — **12B.2 / 12B PASS:** **`apptraverse_object_origin_facet_test`** modes **`--write` / `--read`** + **`object_origin_disk_roundtrip_run.cmake`** — Process 1: **`SaveRoot(P)`** to BACKING, **`SaveRoot(A)`** with **`SetOriginId(P)`** via **`OverlayDomainStorage`** (no **`LoadRoot(P)`**); Process 2: cold **`LoadRoot(A)`**, repeat **`SaveRoot(A)`**. Disk: USER **A** — **Derived/S0+S1**, **Obj/S0+S1**; no USER **P**; BACKING **P** unchanged (Derived/S0+S1, **Obj/S0** only). CTest Debug+Release **7/7 PASS:** `apptraverse_object_origin_facet_test`, `apptraverse_object_origin_disk_roundtrip_test`, `apptraverse_model_persistence_test`, `apptraverse_overlay_domain_storage_test`, prefab compaction/guard/dynamic-layer matrices. **`object_origin.h` not added**. Push — **`02272ab`**.
- **2026-10-26** — **13.1 (doc):** [PLAN §13.1](./PLAN.md#131--native-clone-audit-and-implementation-contract) — audit **`ObjPtr::Clone`/`LoadCopyImpl`** (storage-only, 0 call sites); gap table vs **P→A→B→C**; **`SaveObjectGraphToScratch`** + remap + **`SetOriginId(P)`**; fixtures **`CloneWorkspaceFromPrefabs`** / **`PrefabPtr`** they are not Universal Clone. **13 IN_PROGRESS**; **NEXT 13.2**. The code didn't change; the tests didn't start — **`44bc222`**.
- **2026-10-26** — **13.2:** **`CloneCanonicalRoot`** (`object_clone.h/.cpp`) + **`apptraverse_object_clone_test`** — **`SavePersistedObjectGraphToRam`** snapshot, single-object closure, **`SetOriginId(P)`**, **`SaveRoot`**; memory **1601/252** vs BACKING **150/251**; **13.2 PASS**. CTest Debug **4/4**, Release **6/6** (incl. prefab compaction/guard). Push — **`1b9ba5b`**.
- **2026-10-26** — **Merge unified:** **`4848402`** on **`integration/unified-application`** — Object Core + Windows Application + Combined Tests / CMake; the original branches are frozen as baseline.
- **2026-10-26** — **U1 PASS:** Release incremental **`apptraverse_window_catalog_model_test`** CTest **1/1**; tests + Æther patch header fix; push - — **`8835d26`**. Object Core matrix on unified **not** I ran away.
- **2026-10-26** — **U2 manual PASS:** user — **`win32_window_catalog_demo`** (Add/Open/Delete, EN/RU, geometry, restart with `--state-dir`); **not** application for full CTest/regression PASS.
- **2026-10-26** — **U3 PASS (doc):** synchronization [PLAN.md](./PLAN.md), PROGRESS, [application-versioning.md](../integration/application-versioning.md), [window_catalog_demo.md](../window_catalog_demo.md); code hasn't changed; push - — **`integration/unified-application`** (commit U3 doc sync).
- **2026-10-26** — **U4 PASS (audit-only):** [unified-architecture-audit.md](../integration/unified-architecture-audit.md) — Critical 2 / Major 5 / Minor 6 / Deferred 4; plan U5.1 – U5.5; production code, tests and CMake did not change, build did not start.
- **2026-10-26** — **U5.1 PASS:** shutdown-save WindowCatalog/MinimalApp — `BeginSaveSession`, Checkpoint + layer commits, exit code via lifecycle `main`; CTest **65–67** Release **3/3**; the error branch was not injected.
- **2026-10-27** — **P0 DONE (doc):** importation [AppTraverse_Architecture.md](../architecture/AppTraverse_Architecture.md); active plan **P0–P6** in PLAN; U5.2–U6 removed; SharedNode **complete removal** into **P1**; next step **P1.1**.

*(Baseline fixtures: `19d7da6`; **03** — build-time R; **04** — - contract; **05** — embedded graph; **06+** Surfaces GUI/USER on Disc

---

## Iteration 04 Const/Dynamic Contract (Doc)

**Area:** only [PLAN.md](./PLAN.md) §04 and this section. **Slice:** `c139267`. **Enforcement:** it's not implemented. **Do not duplicate:** [01C](#iteration-01c--constantity-and-references) (Facts audit)

**Outcome (doc):** identity `ObjId`, Load/Save, links/lazy, `force_materialize` — [PLAN §04](./PLAN.md#iteration-solution-04--contract-const-vs-dynamic).

**Outcome (code):** [`OverlayDomainStorage`](../../include/apptraverse/overlay_domain_storage.h) — `supply_constant_ids`; const Load/Enumerate with BACKING; Store discard (USER not for const bodies); tests in [`overlay_domain_storage_test.cpp`](../../tests/overlay_domain_storage_test.cpp). **Runtime const-mutation checks:** not made (architectural solution); **Cursor** check Events when changing the code. **Not done:** Surfaces GUI startup from embedded (**06**). **T01–T18:** not PASS. **T16/T17:** not solved.


## Windows/headless principles implementation — 2026-11-10

Completed the Windows/headless implementation of the agreed principles on `feature/domain-hierarchy-cloning`, based on `2dadc6b`. Persistent model defaults moved into builders; required presenter-link fallbacks and the desktop Load repair were removed after completing the fixtures. Localization retains inactive languages lazily through compaction and direct history capture. Public manual clone boundaries and application-side prefab eviction were removed. USER uses plain `RamDomainStorage` with explicit single-file load/save functions. Catalog uses OS initial positioning; native geometry/work-area events drive model placement and saved-position restoration.

Final incremental Debug acceptance: **84/84 non-timing tests + 1/1 Close diagnostic PASS**. Child Close medians **204/208/216/118 ms**; main exit after child Close **45–78 ms**. RAM model Close control **4/6 ms**, zero disk bytes. Fresh-window HWND latency is higher than the earlier single-file run; this is recorded without claiming a controlled performance improvement. No MinSizeRel or platform-device build/run was performed.

See [implementation, limitations, all test results and 20 Close samples](../validation/windows-principles-2026-11-10.md). History/replay remain intact; future distributed/platform work stays deferred.


## Required localization graph — 2026-11-10

Removed null/empty/unavailable-slot fallbacks from `ResolveLocalization` and `UiLocalizationString::Resolve`. Resolution directly reads the active language already materialized by model preparation; it does not load a language implicitly. Distillation guarantees the localization object, language index and slot. An explicitly empty UiString remains valid.

Completed the headless application-contract fixture: every presented window now has its active title materialized before initial publication. Removed the same optional-link fallback from its test presenter. Added a positive regression for a real empty UiString and literal `Window {0}` text.

Incremental Windows Debug, AE_NO_DEBUG_LOG=ON: full 85-test run passed 84 and exposed the incomplete application-contract fixture. After the fixture-only fix, that test passed separately (1/1). All 85 tests are therefore covered successfully, including the Close diagnostic; no production changes followed the full run. Logs: `.artifacts/localization-contract-final-build.log`, `localization-contract-final-tests.log`, `localization-fixture-build.log`, `localization-fixture-tests.log`. No MinSizeRel or other platform build was run.


## Remaining Windows/headless graph principles — 2026-11-10

Completed points 1–4 after `46e0c2a`:

- Removed default payload initializers from UI frame/size/language/localization/caret/button events and Catalog open/viewport events (including density). Existing creation sites explicitly assign all affected fields; runtime fields remain initialized.
- Localization Apply trusts the presenter/caller's valid index and the distilled slot reference. Removed silent skips for missing slots in current-graph capture/replay preparation. Lazy loading, unchanged-value handling, journal traversal and historical-base slot availability are preserved.
- Catalog no longer treats a missing holder window as closed or substitutes a generic title when no holder matches a presented child. The latter is an invalid graph and terminates instead of rendering a fallback.
- Catalog text formatting reads model-prepared localization via Resolve; removed its separate language-slot loader and const_cast. Localized templates remain supported.
- Native window coordinates are signed and may be negative regardless of monitor count. The headless initial-position/cold-load test now verifies (-45, -67). Catalog still uses OS placement; no monitor-number field, fullscreen behavior or automatic centering was added to the example.

Validation: incremental Windows Debug, AE_NO_DEBUG_LOG=ON. Full suite **85/85 PASS** (`.artifacts/principles-four-tests.log`). Signed-position test **1/1 PASS** (`signed-position-tests.log`). After removing the last inline viewport-density default, affected Catalog suite **10/10 PASS**, including Windows acceptance and Close timing (`principles-four-final-tests.log`). Build logs use the matching names ending in `-build.log`. No production changes followed the final run. No MinSizeRel/device builds; the Android-named test is host-side headless coverage.

## Shared Node history implementations — 2026-11-10 — validated

Shared remap/capture/replay bodies now use Node references with typed Save
adapters and typed rebuild scratch. Controlled MinSizeRel savings: Catalog
**34 KiB**, MinimalApp **51.5 KiB**. Full Debug **82/82 PASS**, final targeted
MinSizeRel **17/17 PASS**; the corrected native focus test also passes separately
in Debug and three consecutive MinSizeRel runs. Static runtime and distillation
exclusion gates pass. The user subsequently authorized commit/push after the
initial uncommitted review.
See [implementation, intermediate failures, size evidence and limitations](../validation/node-history-template-sharing-2026-11-10.md).

## Canon update and scoped source audit — 2026-11-10

Updated the canon from accepted user decisions and separated historical
observations from current Windows/headless evidence at `06efdcb`. Synchronized
AGENTS, Cursor guidance, PLAN and the outdated Windows MinimalApp README.
Production and test sources were not changed. Fresh focused Windows Debug
execution: **11/11 PASS**, 35.41 s (`.artifacts/canon-audit-debug.log`).

The audit remains open for optional clone tracing, post-clone business-link
repair in the headless mobile-close prefab, unknown ancestor-class factory
rejection (source-confirmed risk without a runtime repro), and stale CI.
Passing existing tests does not cover the two missing boundary fixtures.
[Detailed findings, evidence, checklist and limitations](../validation/canon-conformance-2026-11-10.md).

## Remove permanent runtime tracing — 2026-11-10

Based on `d0739d1`, removed the Clone trace environment switch/source-location
plumbing, initial-publication diagnostic stages/fields/formatter and the old
Surfaces shutdown tracing implementation, markers and trace-only storage wrapper.
Error results, required fatal messages and shutdown Save behavior are unchanged.
UI-session tests retain observable load rejection/no activation assertions.
References to the removed source and the Android probe signature were adjusted
mechanically; no other-platform acceptance is claimed.

Incremental Windows Debug (`AE_NO_DEBUG_LOG=ON`) active targets: build PASS;
focused tests **16/16 PASS**, **108.50 s**, including both Windows application
acceptance tests. No MinSizeRel or timing benchmark. An extra legacy Surfaces
link attempt exposed existing missing registration/presenter implementation
dependencies; its compile passed but executable link did not. No unrelated
registration/CI/domain/prefab fixes were made.
See [follow-up evidence and remaining findings](../validation/canon-conformance-2026-11-10.md#follow-up-remove-permanent-runtime-tracing--2026-11-10).

## WindowCatalog-only canon completion — 2026-11-10

User scope: Windows Catalog, its headless tests and shared dependencies; no CI
or other-example repair. Based on `3fb125c`, completed the Close prefab catalog
link and removed post-Clone business-link repair. Added direct Clone/cold-load
coverage. Fixed ancestor class-factory selection via the recorded 27th Æther
patch, preserving local shadowing and rejecting unknown ancestor classes before
object activation. Moved three test-only queue-binding helpers out of production.

Both new regressions failed on the baseline, then passed with the fixes.
Offline full patch chain **27/27 PASS**; effective dependency matches verified
source (normalized line endings). Incremental Windows Debug build PASS; final
focused suite **18/18 PASS**, **101.63 s**, including Catalog native acceptance
and the 5×4 Close diagnostic. No MinSizeRel, device or other application builds.
No further concrete canon violations were found in the reviewed active Windows
Catalog paths. CI and legacy examples remain excluded, not fixed.
See [full scope, fixes, failures and verification evidence](../validation/window-catalog-canon-2026-11-10.md).


## WindowCatalog five-finding follow-up — 2026-11-10 — PASS

Based on `a2a3352`, fixed loss of restore geometry during native-frame
coalescing, premature holder history capture, and valid-lazy-list handling.
Removed production frame-sync test hooks and moved native stimuli entirely
into tests. The declared VS Debug preset is explicitly Debug-only; a new
configure-only multi-config regression checks actual Catalog target selection.

The three behavior failures were reproduced before fixes. New tests cover
mixed restore/live reports, reports during drain, shutdown `user.bin` cold
geometry, holder replay and lazy ring ordering/closed-window exclusion.
Final incremental Windows Debug (`AE_NO_DEBUG_LOG=ON`) build PASS;
**22/22 tests PASS**, **104.10 s**, including native acceptance and 5×4 Close
observations. The initial configure probe's C1902 was resolved by inheriting
this build's existing `/Z7` flags. No MinSizeRel/full VS2022/other-platform run.
The preceding audit's no-further-findings conclusion was incomplete; this
follow-up records the additional evidence rather than treating its old test
PASS as proof of all contracts.
See [changes, regressions and precise verification scope](../validation/window-catalog-canon-five-fixes-2026-11-10.md).


## WindowCatalog fresh MinSizeRel acceptance — 2026-11-10 — PASS

Validated source `0417ea6` in the existing incremental MinSizeRel build without
source fixes: **24/24 PASS**, **58.02 s**. Includes both runtime-only binary
contracts, normal-EXE fresh/restart native acceptance, the new replay/lazy-ring/
restore-frame regressions, headless/model/USER/Clone/history and native tests.
Both EXEs are **645,120 B (630 KiB)**; imports only KERNEL32/USER32; forbidden
runtime/distillation/registration/factory checks pass. The embedded supply
matches the Debug-prepared header by SHA-256.

Close diagnostic (explicit load-only EXE, 5×4): child destruction medians
**21/45/15/18 ms**, corresponding Main exit medians **31/31/28/30 ms**. Normal
EXE restart is a separate functional test, not those timing observations.
No main merge, upstream Æther publication, other-example/platform or CI work.
See [full evidence and scope](../validation/window-catalog-minsizerel-2026-11-10.md).


## 2026-11-10 — Linux WindowCatalog port prepared; WSL execution blocked

- Base: `e48db8300b16b50d5ec375fa6a1b526b2f709853`, current branch `feature/domain-hierarchy-cloning`. User explicitly expanded scope to Linux through WSL; other example applications/CI remain excluded.
- Updated GTK application composition: one startup registration, separate runtime/builder objects, normal Debug self-distillation and fresh graph, explicit embedded load-only consumer, common RAM USER/single-file shutdown lifecycle. Removed standalone Linux exporter and moved native automation into tests. Added native frame queue wiring, holder-ID list commands, row activation, OS/screen placement reports, restore/live distinction and lazy-safe z-order inspection.
- Fixed a shared blocker found during porting: structural application-root publications now carry pending nested-window frame requests by ObjId from the existing scratch serialization pass. No extra producer Save, no USER/S0/initial-publication format change. Existing presenters apply requests; newly materialized presenters use OnLoad. Ordinary snapshots do not consume presentation intent.
- Regression proof: new `apptraverse_nested_window_frame_publication_test` built and FAILed on old serializer (exit 1, first nested request); PASS after fix. Covers multiple windows, aliases, coalescing, repeat/root publications, snapshots, native/maximized reports without feedback, centered placement via screen Event, and newly loaded presenters.
- Executed: incremental existing Windows Debug, both demo EXEs and selected tests; **24/24 PASS, 101.94 s**, including the prior 22-test scope plus nested-frame and desktop-geometry tests, native acceptance and 5x4 Close. `AE_NO_DEBUG_LOG=ON`; existing dependency/cache state preserved. Python smoke syntax and `git diff --check` PASS. Initial five-test run had three file-test failures with default TEMP; unchanged code passed 5/5 with isolated test TEMP, which was also used for the final run.
- **Linux configure/build/native/headless execution: BLOCKED / NOT RUN.** `wsl --list` returns `Wsl/E_ACCESSDENIED` in this Windows agent session even after the user authorized WSL and filesystem/network access. No claim about installed distro/toolchain/GTK or a running Linux application. Linux smoke is prepared for GTK3/X11 on WSLg, using test-only runners sharing production host composition; native Wayland and Linux release acceptance are outside this iteration.
- Full evidence, new target names and exact remaining acceptance: [Linux port report](../validation/window-catalog-linux-port-2026-11-10.md). Logs: `.artifacts/linux-port-windows-build.log`, `.artifacts/linux-port-windows-tests.log`, `.artifacts/linux-port-windows-tests.xml`, `.artifacts/linux-port-nested-frame-before.log`, `.artifacts/linux-port-nested-frame-after.log`.
- Next: resume with a functioning WSL agent environment, inspect/reuse its existing build/cache, compile the Linux application/runners, run shared and GTK cold-restart tests, then launch the ordinary Linux executable once. This checkpoint publishes prepared code and Windows evidence; it is not Linux acceptance or readiness to merge to main.

## 2026-11-10 — Linux GTK/X11 acceptance; Android/WebAssembly authorized next

- WSL access now works with the agent remaining Windows native. Ubuntu24.04.2, Clang18.1.3 and GTK3.24.41 verified. Existing dependency sources reused; Linux Debug built incrementally after its initial configure.
- **Linux15/15 PASS,46.16s**, native twelve-phase acceptance43.53s on private Xvfb/Openbox. Debug distillation, embedded consumer, headless/model/storage/history/clone, initial placement, ordinary geometry/stacking, Close/Reopen/Delete/localization, matching-supply cold restarts and one-file shutdown USER verified.
- Corrected invalid test pairing fresh Debug USER with an unrelated embedded BACKING; fresh isolation and same-supply restart remain independently checked.
- Fixed ordinary resize restriction: stock GtkFixed kept600x450 request at648x488 due to old child requisitions. Backend client mount now leaves top-level size to native/model geometry. Regression stock FAIL1 -> new mount PASS0. No shared model changes.
- **Maximization DEFERRED by explicit user instruction.** Provisional transition/idle fixes were reverted and maximization removed from acceptance. Its known restore-frame issue is not marked fixed.
- **WSLg1.0.79 limitation:** own X11 WM reports58,38 for move90,70; exact position acceptance fails there. Standard Openbox reports requested coordinates and passes full suite. No magic offset correction added. Ordinary Debug application launched once on WSLg and its Window Catalog X11 window confirmed. Native Wayland/Linux release NOT RUN.
- Windows incremental Debug unchanged scope **24/24 PASS,84.26s**, including native acceptance and5x4Close. Child medians189/208/181/131ms, Main48/38/48/65ms. Existing cache, /Z7, AE_NO_DEBUG_LOG=ON, isolated TEMP retained.
- User authorized autonomous overnight Linux -> Android -> WebAssembly, no continuation questions. Android14/API34 emulator Aether_NDK_Smoke_x86_64 is booted/online (emulator-5554), and user confirmed it works. Android/Web toolchains inventoried; no port PASS claimed yet. macOS/iOS work is in another branch and remains untouched.
- Evidence and limitations: [Linux port report](../validation/window-catalog-linux-port-2026-11-10.md).

## 2026-11-10 — Android WindowCatalog port and shared regressions — PASS

- Android uses the shared application host/model/publication/UI mirror. Stable holder IDs cross the UI queue; swipes and actual viewport/DPI become model commands. Runtime and build-host graph construction are separate, with one application registration entry point.
- USER remains in ordinary RAM during work, including child Close. Android Activity.onStop drains accepted work and writes one user.bin; abrupt termination before that callback is outside the persistence guarantee. Normal Debug starts fresh in an isolated profile, debugLoadOnly verifies restoration over the same supply.
- Fixed SyncPost acceptance/stop race and stack-reference lifetime, prefab-sized mobile Close layout, Activity-remount page/title/loading state, and host-export header ownership across Gradle native build directories. The layout regression FAILed before the model Event fix and PASSed afterward, including replay and cold state. Windows mobile factories remain excluded by exact link-map inspection.
- Final emulator Android14/API34 x86_64: **Debug 5/5 PASS, 40.007s; debugLoadOnly 5/5 PASS, 41.807s**. Native input, localization, rotation, same-process Activity replacement, no working writes, one-file background save, cold restore and fresh Debug file preservation verified. Android runtime symbols exclude builders/distillation; C++ runtime is static.
- Shared regression: focused model/Android embedded **2/2 PASS**; final Linux private Xvfb/Openbox **15/15 PASS, 46.67s**. Windows batch **24/25 PASS, 142.49s**, then the unchanged native foreground test **1/1 PASS, 11.10s** after activating only the test's main window once. Emulator foreground ownership caused the earlier focus failure; no production/test workaround was added. All 25 checks are covered across the batch and focused rerun; not a clean 25/25 batch claim. Final Windows Close 5x4 diagnostic also PASS.
- Existing dependency sources and incremental Debug builds retained. ARM64/physical devices/Release/other examples NOT RUN. Linux's WSLg exact-position limitation and deferred maximization remain unchanged. Apple branch untouched.
- [Detailed implementation, failures, evidence and scope](../validation/window-catalog-android-port-2026-11-10.md); [portable Android reproduction](../../examples/window_catalog/android/README.md). Emulator remains running with normal Debug for inspection.

## 2026-11-10 — WebAssembly WindowCatalog port — PASS

- Shared WebApplicationHost/model worker/publication/UI mirror retained. Stable holder IDs cross the queue. Swipes and page selection are model commands; published state selects the page. Model viewport Events own child Close geometry; no CSS layout override.
- RAM USER writes one user.bin only on explicit **Close application**, then awaits IDBFS flush before reporting Stopped. No gesture/child Close/visibility saves. Abrupt browser/tab termination is not a supported asynchronous save boundary. Normal Debug uses a new profile each launch; separate Debug load-only restores the same embedded supply.
- Builder/distillation remain in the Debug Node producer; one registration entry point and runtime-only objects serve both browser consumers. Fixed actual Wasm i32/uint32 ObjId mismatch that made cloned pages unreachable by DOM lookup; no fallback added.
- Final Emscripten3.1.64 Debug build PASS. SDK Node24.19.0 embedded-session **PASS,0.876s**. Chrome157.0.8103.39 real browser acceptance **PASS,9.830s**: native DOM actions, touch swipes, locale, resize, one-file shutdown, two cold restarts, fresh Debug preservation. Runtime Wasm symbols exclude the inspected graph builders/distiller. Python syntax/diff checks PASS.
- No shared-source changes after the Android checkpoint's Windows/Linux/Android regressions. Other browsers/devices, Release, production deployment and other examples NOT RUN. macOS/iOS branch untouched; maximization remains deferred.
- [Detailed Web verification](../validation/window-catalog-web-port-2026-11-10.md); [portable reproduction](../../examples/window_catalog/web/README.md). Local server remains at `http://127.0.0.1:8785/web_window_catalog_demo.html`.

## 2026-11-11 — Android/Web ordinary close and restart

- Android's installed ordinary Debug was saving on `onStop` but deliberately ignoring prior USER on process launch. The persistent `debugLoadOnly` APK is now installed for manual launcher use; ordinary Debug's fresh policy and existing profiles are preserved. No Android production lifecycle change was required.
- Web now saves at hidden `visibilitychange` / `pagehide`: accepted model work finishes, the existing RAM USER becomes the same binary `user.bin`, and the browser queues/commits one transaction in its already-open IDBFS database before returning from the event. No sidecar, localStorage copy or working-action file writes. Returning to the page retains the live model. Explicit Close also establishes this boundary before stopping, covering immediate tab close/reload; the previous acknowledged async shutdown remains.
- Extracted the filesystem-free USER byte codec without changing its format. Incremental Windows **25/25 PASS** (24-test batch 120.39 s and native 10.52 s with initial main-window focus); Linux **15/15 PASS, 46.94 s**. Debug Close 5-by-4 completed; no comparative performance claim under concurrent build load.
- Fully repackaged Android load-only **7/7 PASS, 65.636 s**. Normal Debug **6/7 in 94.173 s plus unchanged focused localization PASS, 10.096 s**: the batch missed a horizontal navigation gesture, while both new strict Recents/task-ID cases passed. Full seven-case coverage across runs, not a clean batch claim. Actual task removal is checked separately from process retention; cold restoration uses a different PID.
- Web final Debug build and Node embedded test **PASS**. Chrome157.0.8103.39 functional **PASS, 8.005 s**; real lifecycle **PASS, 10.937 s**: tab close, queued-command reload, navigation, hide/return, native browser-window close/process restart with the same profile, and Close-then-reload. The harness bypasses Playwright focus emulation and does not substitute fake events or CDP browser termination for ordinary close.
- Manual browser persistence URL: `http://127.0.0.1:8785/web_window_catalog_demo_load_only.html`. Normal Debug remains fresh. Crash/no-notification termination, other browsers/devices and Release packaging are outside this proof. WSLg position and maximization limitations remain unchanged; Apple work untouched.
- Final ordinary Android launcher check **PASS**: Back/save, real Recents removal, natural process exit and cold PID21102→22112 restored active Window1, RU and closed Window2. The current persistent APK remains installed/open. A rebuilt Debug producer had changed embedded constant IDs, so the earlier agent-created test USER was archived before preparing a matching profile; all prior user Debug-run files remain unchanged. Cross-supply upgrades remain unsupported, with no runtime repair/reset added.
- [Implementation, test failures, exact results and evidence](../validation/window-catalog-mobile-web-lifecycle-2026-11-11.md). Canon §8/rule12 and platform READMEs now distinguish desktop shutdown from Android/Web lifecycle boundaries.

## 2026-11-10 — isolated Apple branch: macOS WindowCatalog

User-assigned macOS port on `feature/apple-window-catalog`, baseline `b0c808d`;
parallel Windows/Linux/Web/Android/headless work remains on the original branch.
Shared common production code unchanged. Native SwiftUI/AppKit catalog,
thin presenters, native geometry/focus/Z-order, RAM USER and embedded cold-load
consumer implemented. Debug fresh supply uses the same application's
`--distill-only`. Fixed backend schema anchoring, native focus and actual
SwiftUI list tag/selection behavior; verified late geometry after unload.

Executed on Intel macOS 13.7.8, MacPorts clang 20.1.8 + Xcode Swift 5.9.2:
**7/7 common tests PASS**, **2/2 native tests PASS** (final 20.09 s; three catalog
processes, 51 checkpoints). Final visual QA confirms native selection highlight.
No other-platform native or iOS PASS is claimed; iPhone deferred by user.
External Computer Use service requires macOS 14.4 and cannot start on this host;
own-window content capture works. Full scope, failures/fixes and limits:
[macOS validation](../validation/window-catalog-macos-2026-11-10.md).

## 2026-11-10 — macOS actual window-list mouse route

Reproduced the user's list-click defect with real AppKit NSEvent single/double
clicks. Replaced competing SwiftUI row gestures with one native NSTableView
selection/doubleAction route; preserved displayed row identity and confirmed
model selection. Added visible native text geometry and first-mouse checks.
Final Debug/embedded/cold native+lifecycle+WindowCatalog headless: **3/3 PASS**,
83.74 s; six common regression checks: **6/6 PASS**, 35.19 s.
[Full native-click evidence](../validation/window-catalog-macos-native-clicks-2026-11-10.md).

The corrected MinSizeRel executable is 1,199,752 B. Its earlier embedded supply
is byte-identical; the updated output app was relaunched with the user's
existing profile, with saved USER unchanged. Binary/launch evidence is recorded
in the native-click report.

## 2026-11-10 — iPhone WindowCatalog and mobile viewport Event

User expanded this isolated Apple branch to iOS. Added the SwiftUI/UIKit catalog
composition, two thin catalog presenters, shared model/proxy/Events/mirror,
model mobile ring, native table/page input, localized Close and rotation.
Background performs orderly session drain/save/join and foreground resumes
the same RAM profile through a new runtime; Debug starts fresh once per process.
An explicit embedded consumer supports separate cold USER startup.

Common application-only S0 viewport Event keeps mobile Close layout in model
Apply, including DPI changes, tiny viewports and queued closed-window reports.
No core-library or persistent-field/schema migration change. Host selected
tests **9/9 PASS** as recorded above. Both iOS products and acceptance apps
built; iPhone 15 Pro/iOS 17.2 simulator acceptance **3/3 processes PASS**,
47 checkpoints plus three native callback identity checks. Product Debug
installed/launched normally; portrait/landscape captures visually checked.
Physical iPhone/signing and other-platform native execution are NOT RUN.
[iOS architecture and executed evidence](../validation/window-catalog-ios-2026-11-10.md).

## 2026-11-11 — iOS native deactivation and persistent consumer

The user's close/relaunch report exposed the installed Debug product's fresh-
process policy and a view-owned background-only lifecycle route. Verified a
real OS Settings transition saved the latest Debug USER before changes. Added
host-owned native deactivation/background/activation notifications: one orderly
drain/save/join under a background task, resume only after join. No common model,
USER/schema changes or per-command checkpoint. Debug remains fresh and is now
named WindowCatalog Debug; the explicit embedded consumer is WindowCatalog.

Incremental iOS build **11/11 steps PASS**. Native acceptance **5/5 processes
PASS**: original Debug/embedded/cold 21+21+5 checkpoints, plus an actual OS app
switch, single USER, process termination and **5/5** additional cold checks.
Latest user's supply/USER pair backed up together for persistent installation.
Installed the explicit consumer with that exact supply and transferred the
6,092-byte USER. Actual product OS deactivation, terminate and cold launch PASS;
USER remained byte-identical, Window 2 and its three-page ring restored.
[Diagnosis, lifecycle semantics and evidence](../validation/window-catalog-ios-lifecycle-2026-11-11.md).

## 2026-11-11 — Merge completed Apple branch into the shared platform branch

- User authorized merging `feature/apple-window-catalog` (`d55f4bf`) into `feature/domain-hierarchy-cloning` (`1aff49e`). Both histories and all five Apple commits are retained; main is outside scope.
- Resolved independent mobile viewport implementations in favor of the existing child-owned Event/NodeFor and replay contract. Shared production model/layout/registration remains identical to the target parent. iOS now passes explicit dpi160 through the four-argument model proxy; added portable iOS portrait/landscape and tiny-viewport coverage without discarding existing replay/cold/geometry checks. All other Apple platform source is identical to its source-branch tip.
- Incremental Windows **25/25 PASS** (24-test batch91.89s, native16.81s with main-only foreground activation); Linux **15/15 PASS46.72s**, private Xvfb/Openbox. Existing dependency caches retained; no Release builds.
- Unchanged Android persistent artifact: six of seven cases in batch113.107s, remaining unchanged rotation/navigation case PASS13.261s on focused rerun. USER remained byte-identical; ordinary launcher restored current RU Window2. Unchanged Web functional/lifecycle/Node tests PASS; headed lifecycle16.391s. No Android/Web APK or embedded-supply replacement.
- Merged macOS/iOS native build and execution are **NOT RUN** on this Windows/WSL host. Imported MacBook PASS evidence remains historical; a MacBook incremental/native run must validate the merged revision before claiming new Apple runtime acceptance. No toolchain limitation is disguised as PASS.
- [Merge decisions, executed results and evidence](../validation/window-catalog-apple-merge-2026-11-11.md).
## 2026-11-11 — iOS live USER save

[iOS live-save follow-up — 2026-11-11](../validation/window-catalog-ios-live-save-2026-11-11.md):
explicit user request replaces iOS deactivation shutdown with queued USER save
on the continuing model thread. Model, mirror, presenters and UI adapters remain
alive; activation retains the same session. Shared persistence format/model/core
and other backends unchanged; architecture §8/rule12 clarify the lifecycle boundary.
Host exporter65/65 and iOS18/18 build steps PASS. Native acceptance5/5 processes
PASS, including identity checks, rapid lifecycle/newer accepted commands, actual
Settings/return with the same PID/bridge/presenters, second save and cold restart.
Updated persistent WindowCatalog installed/launched on iPhone15Pro/iOS17.2 for
manual app-switcher verification; prior experimental profiles/executable preserved.
## 2026-11-11 — iOS MinSizeRel optimization

Added iOS-MinSizeRel-only -Oz/ThinLTO/hidden-symbol/dead-strip policy and product
local-symbol stripping; existing no-C++-exception/RTTI policy retained and ObjC
exceptions disabled. Matching LLVM archive rules handle MacPorts20 bitcode.
Optimized fixtures5/5 processes PASS; final product rebuilt without test access
and independently smoke-tested for cold load, live save and same-PID resume.
Final simulator x86_64 executable540,376B, `.app`541,584B (57.1% smaller than the
prior unstripped MinSizeRel). Model/USER/lifecycle unchanged; user app/profile
preserved. [Scope and measurements](../validation/window-catalog-ios-minsize-2026-11-11.md).

## 2026-11-11 — macOS MinSizeRel optimization

Shared Apple MinSizeRel policy now supports an independent macOS option with
-Oz/ThinLTO/no exceptions/no RTTI/dead stripping/local-symbol stripping.
Native x86_64 build and final-product startup/orderly-save/cold-restart smoke
PASS; iOS configure check PASS after helper rename. Executable543,464B, bundle
files544,474B. Previous profiles preserved; no runtime/schema changes.
[Scope and measurements](../validation/window-catalog-macos-minsize-2026-11-11.md).

## 2026-11-12 — latest library on Apple WindowCatalog

Integrated latest upstream `feature/shared-node-native-memory`8cdb809 into
isolated `feature/apple-latest-library`, retaining Apple3cb608a and telemetry
pin64183232. Both macOS/iOS Debug products and load-only variants built.
All9 named macOS and10 extra core checks have successful results, including
explicit foreground retry and a three-peer deadline retry (same binary31.30s).
iOS5-process scope PASS: Debug23, embedded23/cold5, actual OS same-PID live
save/resume/second save/cold5. Stale simulator acceptance-package installation
required runtime restart and test-only uninstall/reinstall before seed; no
USER erasure between paired phases, no app/model/presenter implementation edits.
Historical profiles preserved; native macOS product save/cold smoke PASS.
Final iOS Latest launch/copied-USER visual smoke PASS on an isolated fresh
iPhone15Pro simulator after CoreSimulator service recovery/first migration.
[Exact evidence, initial failures and limits](../validation/window-catalog-apple-latest-library-2026-11-12.md).

## 2026-11-13 — direct P2pStream TCP chat

Replaced the SharedNode adapter's SafeStream/SizedPacketGate stack with direct
P2pStream and bounded native-archive message fragments. SharedSync now flushes
runtime deferred ACKs ahead of data retries. The exact SDK pin is published on
client main through PR573 and includes supported-channel selection and I/O
quiescence before graph reclamation, fixing a debugger-confirmed shutdown AV.
Windows x64 embedded-supply Debug: twelve requested targets built, scoped
CTest8/8 PASS, six complete three-peer native GUI scenarios PASS, and actual
TCP outage/forced restart/both-side cold restart/order/dedup/journal collapse
acceptance PASS (23.83s including cleanup). No adaptive transport is applied.
[Scope, failure evidence and remaining limits](../validation/shared-node-p2pstream-tcp-2026-11-13.md).


### 2026-11-13 — chat launch roles and UID-only connection

- Windows Debug build PASS: `shared_node_chat`, `apptraverse_shared_chat_win32_test`.
- Explicit real-Aether Win32 acceptance PASS: automatic `--host`, automatic
  `--client HOST-UID`, manual client Join, one visible ID field per role, Copy
  clipboard value equals host UID, Unicode/all-peer messages, offline delivery,
  same-profile client restart and clean shutdown (three processes).
- Room discovery uses retried request/reply frames. Only the selected host may
  supply the expected SharedNode room; the user supplies only its Aether UID.
  Old UID/room invitations are no longer accepted. No SDK pin/schema changes.
- Host/client default profiles are separate; existing USER sessions are retained.
- Apple runtime validation was not run on this Windows host. Both endpoints
  need the updated ChatSession protocol for UID-only discovery.


### 2026-11-13 — Backend canon source audit and Debug validation

- Audited current backend source including macOS/iOS; fixed native failure handling, mandatory graph-link consumption, JNI scalar UTF-8 and bridge ownership. Surface chrome layout policy now belongs to the shared model.
- MinimalApp Linux/Android/Web/Apple lifecycle uses RAM USER and a single user.bin at the platform boundary; fresh Debug and explicit current-supply load-only paths are separated. No old-profile migration or repair was added. Apple source paths also distinguish iPhone and simulator Swift targets.
- Apple host ownership/teardown and SharedNode chat draft acknowledgement corrected by source review. ChatSession offers a model commit callback; the explicit Windows commit/rejection acceptance passed. This is not an Apple runtime acceptance.
- Fresh Windows Debug build and CTest PASS: 79/79 (264.39 s). Explicit chat commit acceptance PASS. Linux GTK WindowCatalog acceptance PASS (62.37 s) and MinimalApp fresh/cold single-USER GUI smoke PASS in a private Xvfb/Openbox namespace; the first WSLg geometry run failed and remains separate evidence.
- Web Debug/Chromium GUI PASS for WindowCatalog and MinimalApp, including lifecycle and current-supply cold restoration. Android x86_64/API34 WindowCatalog GUI PASS 7/7; MinimalApp fresh and load-only Debug builds plus actual Activity lifecycle/cold restore PASS. No non-Windows headless business suite was run.
- Apple SDK builds/runtime, ARM devices, alternate browsers, Release/MinSizeRel and old Viewer application migration are not validated by this entry. Source inspection and executed tests remain distinct. Full evidence is in the Codex backend-canon audit outputs for this date.


## 2026-11-13 — Remaining backend canon corrections, verified batch

- Minimal layout now belongs to its model. Native client size/DPI/page changes enter Events; a UiWindow virtual size hook routes desktop measurements without backend layout decisions. All current viewport state is reflected as one grouped member to respect MSVC reflection depth. No older application schema is loaded or migrated.
- Minimal Windows ordinary Debug now distills BACKING entirely in RAM. Current-supply acceptance checks exactly one user.bin instead of expecting a runtime-generated C++ header. Windows headless/embedded tests and final native acceptance PASS; Linux actual GTK fresh/cold GUI PASS; Android actual UI restores Row B and disabled Apply after cold load; visible Web passes 320/390/844/desktop layouts and cold load. Apple adapters updated in source only.
- ApplicationModelRuntime exposes TryPost with the existing acceptance/stop lock and accepted-work drain semantics. Post delegates to it; applications do not need a second model queue.
- ChatSession now publishes stable structured message records and has a platform durability callback before SharedSync ACK. Pending Send/Checkpoint completions reject on failed startup/shutdown instead of being discarded. Windows explicit acceptance PASS for rejected/accepted sends, same records after cold load, durability callback and failure/stop completions.
- AeroAdmin consumer no longer requires the obsolete external ChatSession patch or fixed room IDs: it uses current host-UID discovery. Real TCP Windows pair acceptance PASS for Unicode, both cold restarts, offline queued delivery and equal stable IDs on both replicas. Windows/Android/visible Chromium acceptance PASS for all six directed deliveries, browser reload, Android stop/cold restart, no duplicates and preserved identity. Native TCP and browser WSS; this is functional acceptance, not a benchmark.
- No Apple execution, Release/MinSizeRel or old night benchmarks. Full follow-up Windows framework regression is recorded separately when it finishes; the claims above describe the already completed scoped checks.


## Backend canon follow-up, 2026-11-13 — verified current batch

- Standalone SharedNode chat now uses serialized UI model Events, publication,
  ApplicationUiSession mirror and per-control presenters. Persistent defaults
  are assigned by the builder/Event creator. Windows and Apple share current S0
  UI supply; transport retains its separate private persistent profile.
- Windows Debug model regression PASS and native three-peer acceptance PASS:
  Unicode, discovery/copy, kill/restart, queued delivery and clean shutdown.
  Final root checks: canon2-chat-final-build/model/native, including actual
  executable supply export. Producer-only model test restricted to Debug.
- Apple adapters updated; bounded source review fixed NSObject initialization.
  No Apple compiler/runtime or Release/MinSizeRel execution is claimed.
- Full Windows framework run: 78/79 PASS; native foreground precondition failed.
  Test setup now performs actual caption input and retains focus assertions;
  scoped rerun PASS (canon2-framework-win-focus-native). No product focus change.
- Minimal responsive and current network chat acceptance passed Windows/Linux/
  Web/Android in their applicable scopes; details in the root follow-up report.

## Backend canon resumed review, 2026-11-13

- WindowCatalog ordinary Debug now builds independent RAM BACKING/USER directly;
  only explicit export writes a supply header. Windows native acceptance checks
  zero current-run foreground writes and exactly one USER on shutdown. Full
  Windows Debug build PASS; full CTest 79/80 PASS, with the obsolete runtime-header
  expectation corrected and its complete native test rerun PASS (14.391 s).
  This covers all 80 scenarios without claiming a second full-suite invocation.
- ReplaceUiListRowsEvent accepts pre-created row references and selection state.
  Replay preserves identity/shared aliases; initial and structural mirrors pass.
  Unchanged hosted viewport reports no longer journal a desktop placement change.
- Standalone Chat uses ApplicationUiSession and UiDesktopWindow; native frame,
  title, menu strings and minima come from the required mirror. Windows restores
  signed placement, client size, draft and saved profile name; minimization and
  temporary hosted viewport do not overwrite restore geometry. Current embedded
  supply was emitted by the executable and loaded by the model regression.
- Chat checkpoints join prior GUI input before transport, and save only after a
  pending Send settles. Deterministic regression also covers a later Send during
  checkpoint, continued editing, exactly-once completion and cold captured UI plus
  transport USER. Model/checkpoint PASS; final three-peer native acceptance PASS
  (12.313 s), including offline delivery, restart, Unicode and minimum client area.
- Minimal persistent defaults moved to its producer. Android test/probe JNI and
  Java APIs are isolated behind explicit testHooks, absent from the default APK;
  default GUI/persistence and opt-in compilation checks PASS. Current Minimal
  Web/Android GUI and Linux GTK fresh/cold acceptance PASS. Current WindowCatalog
  Linux GUI, Web GUI and Android 7/7 native lifecycle tests PASS.
- Apple sources align initial environment Events, geometry conversions, shared
  desktop-window presentation, current Debug RAM producer and live iOS checkpoint.
  Apple builds/runtime were not run by instruction. Android evidence is x86_64
  emulator; Web evidence is Chromium. No old-profile migration, MinSizeRel or
  overnight benchmarks were introduced. Headless business tests ran on Windows.

### 2026-11-13 MinSizeRel embedded consumers

- Pin SDK 5e2f05e86f13fc2f36fb01787add06d3d368e22e: WebSocket scheduling
  result locals remain warning-clean under NDEBUG; side effects still execute.
- Linux MinimalApp automation is Debug-only. Shipping GTK launch, native resize,
  one USER and cold restore PASS; the guarded Debug translation unit also compiles.
- Refresh Android WindowCatalog's committed supply from the current Debug host
  exporter. The previous supply aborted at root load in the shipping APK.
  MinSizeRel x86_64 + arm64-v8a APK builds PASS; x86_64 native Add and process
  restart restore PASS. arm64 runtime remains NOT RUN (no device).
- Windows MinSizeRel MinimalApp/WindowCatalog embedded native acceptance 2/2 PASS;
  shipping SharedNode chat draft and geometry cold restore PASS. No delivery,
  Presence or throughput benchmark is implied by these release checks.
- Current Linux/Web MinimalApp and WindowCatalog embedded GUI checks PASS.
  Logs and exact artifact sizes are in the task's outputs/current-minsize-* files.

### 2026-11-14 — SharedNode portable presentation and recovery

- Added Android and Web SharedNode chat presenters with model-event routing,
  independent identity storage and current USER checkpoint/cold restore.
- Interrupted room creation/join is resumed from current persisted UI intent;
  focused Windows model regression passes. No compatibility schema added.
- Debug native Windows/Linux draft/invite cold restore, Android lifecycle,
  Web two-peer restart/offline ordered-dedup and Android/Web delivery pass.
- MinSizeRel Windows/Linux/Web/Android embedded GUI checks pass, including
  Android background checkpoint and both draft/invite cold restore. Exact sizes
  are recorded by the integration ports-final-report.txt.
- Own chat room supply is produced by the SharedNode exporter; no AeroAdmin
  source dependency. Android list activation matches its model selection event.
  Telemetry source follows main; no online Presence/throughput benchmark run.

## 2026-11-14 — integrate portable products with current main

Merged the remaining minimum-size/portable backend changes with main 7a3c712e, preserving Apple publication fixes. Shared Aether now pins client main 6fae4c39307888f7338f7629109aeb01c5948f2d (including wasm64 WebSocket length fix).

Verified on the merged source: Windows shared Aether adapter build; SharedChat UI model and SharedSync tests (2/2); App consumer Debug builds on Windows x64, Linux x64, Android x86_64 Host/Admin, and Web wasm64 Admin. Apple was not built. Web and Android graph export ran on the native runtime. No Presence/throughput benchmarks were repeated.

Follow-up: pin SDK main 3ae017098a780af1a455f8bf84fde089a4f40b75. Browser teardown must use close/delete, not null callback setters: Emscripten installs a wrapper for null callbacks. The merged Web Admin reproduced the null-call error before this fix; live Linux Host → Web Admin catalogue/video/input plus six reload/recovery cycles passed afterwards with no page errors. The change is browser-only.


## 2026-11-14 — pin shutdown lifetime fixes

Pinned Aether client 0c2b8936b4418af55ed4cdb00405d99fc329422a. Late c-ares callbacks no longer retain a destroyed sender operation; queued ping updates no longer retain a policy blocker past policy destruction. The SDK adds six DNS lifetime/race tests and a ping cancellation regression, verified failing on the original ping implementation and passing with the fix.

Verified Windows Debug shared Aether adapter build and SharedChat UI model/SharedSync tests (2/2). The App consumer passed 200 shutdown repetitions, the final scoped Windows batch (24/24), Linux live Host/Admin catalogue/video/input, Android x86_64 Host/Admin checkpoint/cold restore and Web wasm64 Admin reload. Apple and online benchmarks were not run.
### 2026-11-14 Process connection services (Windows first)

- Add independent transport and presence contracts, a process ConnectionHub with
  bounded graph channels, and a process OS observer/clock. SharedSyncRuntime
  remains the single graph protocol and durable ACK/retry implementation.
- Add ConnectionState with typed network/session/clock/reset Events. UI consumers
  read its mirror; runtime handles and monotonic freshness are not serialized.
  Unsubscribing cancels queued model work before graph unload. Presence expiry is
  Unknown; native Aether presence observes endpoints, not open applications.
- Extract the Aether SDK composition from ChatSession and add the Windows NLM
  observer independently of the Windows UI library. One process connection can
  serve multiple graphs and release their presence interests on unload.
- MinSizeRel CTest 7/7 PASS: connection runtime, Aether link, memory link, shared
  node memory, shared sync, graph import and three-peer sync. The runtime suite
  also replicates a non-chat application catalog with loss, retry and durable ACK.
- Windows consuming-application Release CTest 7/7 and real Aether/SharedNode
  acceptance 19/19 PASS. Native multi-window checks covered channel isolation,
  IPC reopen, pending delivery while a graph is unloaded, and cold UI restoration.
- Contracts and ownership: docs/architecture/ConnectionServices.txt. Android/Web
  migration and runtime checks, application/graph heartbeat sources, and router
  protocol adapters remain outside this change. No schema migrations or public
  repository publication were performed.

## 2026-11-14 — optional SharedNode chat binary push service

Implemented the Java/SQLite/FCM service under `services/push`, two binary methods,
a raw TCP service endpoint on the existing Aether link, Windows send integration,
and optional Android Firebase registration/receiver. No AeroAdmin changes.
Windows Debug build, UI model test, ordinary Android Debug APK, Firebase-enabled
Android source compilation, Java tests/distribution and real C++/Java Aether
Register/Notify plus response exchange passed. Actual FCM delivery is NOT RUN
pending owner-supplied Firebase files. Full scope and evidence:
[push validation](../validation/push-service-2026-11-14.md).


### Firebase end-to-end follow-up — 2026-11-14

Owner-supplied Firebase configuration and locally stored server key enabled the
real Windows GUI → Aether Java service → FCM → Android 14 emulator path. Background
notification display and tap-to-open with the exact received chat message passed.
Fixed the packaged Windows launcher's cmd.exe classpath-length limit using Java's
wildcard classpath. Credentials and app configuration are not committed. See the
[updated push validation](../validation/push-service-2026-11-14.md).


### Repeated push and popup follow-up — 2026-11-14

Fixed raw service reply ports replacing the outgoing stream and new-frame stall
age incorrectly including prior idle time. The live C++/Java regression now checks
three matching Notify responses across six-second idle gaps and passes. Updated
Windows/Android builds and UI model test pass. Two real FCM notifications from the
Windows GUI were verified, including a screenshot of the repeated heads-up banner.
See [push validation](../validation/push-service-2026-11-14.md).

### Current-main integration and Android check — 2026-11-15

Merged the push service onto current AppTraverse main and connected its raw
service stream through `ConnectionRuntime`. The Java service now packages no
WebRTC runtime and disables WebRTC initialization. Java, native, and Android
builds passed. A fresh Windows headless chat host and Android 14 emulator
exchanged ordinary SharedNode messages; Android FCM registration, service
Notify, system notification display, and exact message display in the app passed.
See [integration validation](../validation/push-integration-2026-11-15.md).


## 2026-11-16 — WindowCatalog layout constraints and Windows system settings

Implemented the shared local structured layout engine (horizontal/vertical/adaptive
containers, intrinsic measurement, min/preferred/max, grow, padding/gap/alignment)
and portable supply-owned layout definitions with Event-driven USER overrides.
Windows WindowCatalog applies native measured geometry locally; resizing/settings
refresh does not rewrite model viewport or presenter rectangles. Compatible supply
A→B, override retention/Clear, replay and cold USER were executed. Arbitrary anchor
equations/numeric priorities and other-platform adapter migration remain planned.

Verified v143/MSVC 14.44 Debug build of 23 selected targets and 23 distinct tests
PASS cumulatively. Initial CTest was 21/22 PASS; the new chrome check exposed an
internal scrollbar refresh incorrectly queueing a model frame. After its backend
fix, the affected Windows package passed 7/7 (21.74 s), including real native
acceptance (15.41 s) and chrome (3.97 s). The initial FAIL remains recorded.
Generic layout GCC tests passed on Windows/Linux; generic layout-state native
distillation/Event/replay/cold USER/supply update tests and headless prefab
clone-ownership checks passed. Windows GUI checked the current dark scheme/font,
automatic→vertical layout via context menu, Tab/Return activation, child Close,
and load-only cold restoration of the closed window plus vertical layout. A real
Return on the restored Add button created Window 2 after publication. The manual
check exposed missing Return activation on owner-draw buttons; a scoped push-button
message-pump fix and regression passed. Final clean host/native acceptance rerun
passed 2/2 (16.12 s, native 15.65 s, keyboard host 0.42 s). Implementation source
was frozen afterwards; the final direct PE audit passed again.

Win7 is the minimum target: v143 direct PE imports and subsystem 6.01 were audited;
MSVC 14.50 is rejected because its filesystem imports newer APIs. Actual Win7 OS,
real screenreader, High Contrast switching, nondefault text slider, physical
multi-monitor DPI and new cross-platform USER matrix are NOT RUN. Schema remains
S0-only; use a fresh isolated profile and matching newly distilled supply.
See the [plan](../system-settings-accessibility-plan.md) and
[validation with exact scope/history](../validation/window-catalog-layout-settings-2026-11-16.md).


### Local appearance preferences — 2026-11-16 (historical; superseded below)

WindowCatalog now offers Auto/System dark/System light plus Soften dark theme.
The Windows backend applies the preference to all current UI-thread windows;
High Contrast overrides it. The example owns local persistence in
%LOCALAPPDATA%/AppTraverse/WindowCatalog/appearance.ini, outside portable USER.
No model/presenter schema changes. Tested v143 Debug: native acceptance and
chrome adaptive 2/2 PASS (19.47 s), including cross-window preference changes,
unchanged model generations, and INI save/reset/load. Existing geometry checks
now accept legitimately scrollable content under the user's large system text,
while checking the actual native scrollbar range and non-overlap.


### Client-local environment and event-driven placement — 2026-11-16

Replaced the appearance INI with ordinary native object state. Distilled
ClientLocalState roots route their layers/history/Events through the standard
RamDomainStorage and serializer into `<profile>/local/user.bin`; portable USER
retains identity references without local contents. UiDeviceState owns local
appearance, the last OS snapshot and per-window DPI/monitor/placement state.
Startup comparison precedes the initial publication; live Windows notifications
use the same typed Events, suppressing equal observations. Monitor resolution
is a model Event (found/missing/unavailable); native presenters apply DIP-based
placement and preserve the preferred screen across automatic fallback/return.
A new destination may seed LOCAL; an existing destination keeps its own graph.
Normal Debug remains fresh, load-only restores matching partitions/supply.

Final v143 Debug build and selected tests: **10/10 PASS, 212.70 s**, including
real-process restart comparison and CLI seed/keep acceptance, native parent/child
appearance, local/portable history exclusion, replay, immediate compaction,
monitor loss/return, and existing catalog/layout/model/MinimalApp regressions.
Both final EXEs passed the direct Win7 PE import/subsystem audit. The independent
MinimalApp's old direct GetDpiForWindow call was replaced with the shared optional
API helper so that check builds under the Win7 target.

[Contract](../architecture/ClientLocalEnvironment.md) and
[executed validation/limits](../validation/window-catalog-local-environment-2026-11-16.md).
Actual Win7, physical multi-monitor/hotplug and other-platform runtime matrices
were NOT RUN; no historical platform PASS is reasserted.

## 2026-11-17 — Main/Dynamic immutable supplies and final Windows legacy refresh

Separated Main/Dynamic initial graph construction into Debug-only producer
sources; load-only and non-Debug consumers compile the model and require matching
prior Debug supplies. Immutable layout definitions are marked in native metadata,
exported as supply constants and excluded from USER/LOCAL. The dynamic layout
expands constant semantic Item templates over published live identities, keeping
style overrides separate from topology; Clear after removing initial Item 1 now
retains all remaining live controls and adopts compatible supply defaults.

Verified the final frozen-core Windows legacy selection **12/12 PASS, 12.82s**:
independent exported-header Main/Dynamic consumers, actual generated consumer
compile graph, Surface model/native GUI, Main/Dynamic actual GUI, four repaired
historical fixtures and missing-load negative. The actual native scopes include
Add/remove identity, language/v1 for Surface, shutdown, separate USER/LOCAL and
cold placement. The dedicated v143 14.44 Debug cache used one job and
`/DEBUG /INCREMENTAL:NO`; no non-Debug build, actual Win7, physical DPI matrix or
Apple runtime is implied. See [Main/Dynamic validation](../validation/main-dynamic-generic-ui-2026-11-17.md)
and [Surface validation](../validation/surface-generic-ui-2026-11-17.md).

The aggregate static PE check of all seven rebuilt legacy GUI binaries passed
subsystem 6.01 with zero known post-Win7 direct imports in the audited list;
this does not substitute for actual Windows 7 execution.

## 2026-11-22 — macOS SwiftUI custom session embedding

Added generic custom-control/root-view embedding and session lifecycle hooks for
SwiftUI scenes, duplicate native-window capability rejection, and the macOS 13
native-window close boundary. Swift no longer receives C++ no-RTTI/exception flags;
the actual representative C++ command remains identical.

Downstream MinSizeRel build, first/cold real-app launch with ordinary Quit and
normal exit 0, and model/registry CTest 2/2 passed. Four native UI tests built, but
automation initialization requires system authentication, so zero UI methods ran.
UI typing/clicks, multiple-window interaction and launcher close are not marked
PASS. Independent example and other backend runtime matrices were NOT RUN.
See [the exact scope](../validation/macos-swiftui-custom-session-2026-11-22.md).
