# Windows Calendar application canon review, 2026-12-18

This review covers the [Calendar example](../../examples/calendar_demo/README.md)
and the Windows host, tray and dropdown paths it uses. The numbers refer to
the [application canon at the time of this review](https://github.com/apptraverse/apptraverse/blob/6db1c2825d665c49f0374e6e79661958ac963891/docs/architecture/ApplicationCanon.md).
Calendar runs without managed distribution. The [original prototype review](https://github.com/apptraverse/apptraverse/blob/6db1c2825d665c49f0374e6e79661958ac963891/examples/calendar_demo/CANON.md)
describes an earlier build.

## Scope of each rule

| Rule | Disposition and evidence |
|---|---|
| 1 | The supply builder links both windows, their controls, layout and locale, including the list presenter's application and view references, before the final graph capture. |
| 2 | The host handles standalone windows without a session callback. Tray installation checks the protocol version and the shell can show the calendar if the icon is unavailable. |
| 3 | The builder sets text control defaults and initial selections. Event producers populate snapshots, reminder decisions and acknowledgments before commit. |
| 4 | Authorization, disconnection, disabled commands and hidden windows retain distinct model states. |
| 5 | Service results, clock decisions and successful reminder submissions enter the model as native Events. UI commands use the model proxy. |
| 6 | The model chooses the next meeting, filters the list and groups reminders. Presenters handle native input, measurement and display. |
| 7 | Both windows use the common application host, model and presentation sessions and shared layout. The shared Windows backend has no Calendar dependency. |
| 8 | Application, distiller and test entry points register the required types, including both project presenters. |
| 9 | Ordinary Debug builds a fresh graph. The build invokes a separate distiller. Only test executables have fixture controls. |
| 10 | The MinSizeRel executable consumes the embedded graph and launches without arguments. See the artifact checks below. |
| 11 | USER and LOCAL have separate RAM stores. Debug constructs BACKING in RAM and the embedded path reads the supplied graph. |
| 12 | The embedded app saves only device settings, view and window state to LOCAL at normal exit or confirmed session end. Google remains the source for meetings. |
| 13 | Native storage and Event replay cover session meetings, reminder groups and acknowledgments. Windows Credential Manager holds the refresh token. |
| 14 | Presenters remove their subclasses and release owned fonts. The shared host drains accepted work before returning from confirmed session end. |
| 15 | The graph preserves existing LOCAL identities. The compatibility check below reopened the same isolated profile with both builds. This change adds no Clone path. |
| 16 | Both layout definitions carry constant ownership metadata. The generated supply lists IDs 2005 and 2011 as constants. |
| 17 | Both windows are eager. This change adds no lazy window or graph traversal requirement. |
| 18 | The headless model test replays retained Events and round-trips native RAM storage, including delivery acknowledgment, without issuing service requests during replay. |
| 19 | Close hides the window. Tray commands reopen retained windows and Exit stops the session. |
| 20 | Native tests switch language and restore translated controls. This review covers English and Russian. |
| 21 | The shared layout, environment, native measurement and placement paths handle the two window scales tested below. |
| 22 | Five headless test executables run separately from native presentation tests. The model test uses the application session and publication mirror without creating windows. |
| 23 | LOCAL retains its existing layers. Headless tests load an S0-only view. The updated session graph is rebuilt with matching supply and is never persisted as a calendar cache. |
| 24 | Failed native submission remains pending. A successful submission queues an acknowledgment. The disconnect path diagnoses failed remote revocation without printing credentials. |
| 25 | Library dropdown presenters handle the four choices. The project library `calendar_demo_components` extends the common text and list presenters for the clock and scroll position. |
| 26 | C++20 common code owns the model and delivery bookkeeping. Native handles and platform operations stay in the Windows layer. |
| 27 | Incremental Debug and the requested MinSizeRel builds used x64 MSVC v143 and Ninja. |
| 28 | The C++ service talks to Google directly. No distribution, replication or synchronization client was added. |
| 29 | The tests, observed behavior and limits are recorded below. |
| 30 | Work used `feature/google-calendar-prototype` and the repository's normal integration policy for `main`. |

## Executed checks

The [build instructions](../../examples/calendar_demo/README.md#components-and-tests)
give the headless and native CTest labels. Both configurations used
`BUILD_TESTING=ON`. The headless executables cover Calendar data, the
service, OAuth, the model and reminder delivery. They use synthetic inputs.

| Configuration | Calendar headless | Calendar native | Related regression tests |
|---|---:|---:|---:|
| Debug | 5/5 | 3/3 | 16/16 |
| MinSizeRel | 5/5 | 2/2 | 12/12 |

The shared regression set exercises runtime publication, Windows host and
loading window, layout and geometry, text, frame synchronization, drag,
placement and HWND persistence. Debug also exercises the message host, UI
command routing, WindowCatalog and MinimalApp.

The native fixtures check hover across clock updates, arrow preview, Escape,
Enter and mouse selection. They cover long text, window hiding and reopening,
pinning, scroll restoration, maximization and separate monitors. An initial
Debug run during concurrent linking missed the five-second startup deadline.
The driver now allows 15 seconds for initial readiness, reports process and
control state on failure and still requires all 24 rows and the full widget.
Ordinary input waits remain five seconds.

The embedded MinSizeRel fixture exercised 144 → 192 → 144 DPI without
scrollbars. A separate pixel check sampled the rendered clock and meeting
label at both scales. Both had black glyphs in light mode and white glyphs
in dark mode. An isolated LOCAL file went from the previous embedded fixture
(`e5c5ba22`) to the new one and back. All three runs agreed on Russian,
soft dark, a 14-day widget, a three-day list, first visible row index 4 and
pinning. This checks one compatible profile format.

## Shipping artifact

`win32_calendar_demo.exe` measured **1,050,624 bytes (1,026 KiB)**.
The Ninja link rule includes the production entry point, component library
and Google service. The graph builder, fixture service and distiller are
absent from that target. Debug and MinSizeRel supply headers matched, with
213 object scopes. The binary contained the real read-only events scope.
ASCII and UTF-16 scans found no fixture argument diagnostic, fixture titles,
`--state-dir`, `--distill-only`, `--demo` or `--debug`. The direct imports
reported by `dumpbin /dependents` were all Windows DLLs.

The actual MinSizeRel application started without arguments using an
existing Google grant. It reported a connected calendar and populated the
list both before and after tray Exit and relaunch, without interactive
authorization. During the first run, the clock and meeting label rendered
black in light mode and white in dark mode. Each of the four dropdowns kept
its keyboard preview open through a clock tick and reverted on Escape.
The original theme and visibility were restored before Exit. Both launches
matched the previous build's monitor assignments, pinning, visibility and
all four choices. No event content or credentials are recorded here.

## Limits

Tests sent Windows session messages to owned windows and simulated failed
notification submission. They did not sign the user out, stop Explorer or
revoke the live Google grant. The tray acknowledgment records acceptance by
Windows. It cannot establish whether the user saw the notification. If a
new reminder becomes due before the model receives an earlier acknowledgment,
the combined reminder may repeat the earlier meeting. The checks cover
Windows x64 on this desktop. They do not cover other operating systems,
Windows 7 or arbitrary profile migrations.
