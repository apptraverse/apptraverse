# Google Calendar for desktop

This AppTraverse example shows upcoming Google Calendar events in a native
window and desktop widget on Windows, Linux, and macOS. It runs in the notification area, checks
for updates in the background and schedules reminders from the events it
has already read.

The current prototype uses an isolated CalendarS0 profile. It starts with
fresh settings and an empty event cache, leaving earlier experimental files
untouched. Credentials remain in the operating system credential store.

## Build on Windows

Use the VS 2022 x64 developer shell and configure an ordinary Debug build.

```powershell
cmake --preset win64-ninja-msvc-debug -DAPPTRAVERSE_BUILD_CALENDAR_DEMO=ON -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF
cmake --build --preset win64-ninja-msvc-debug --target win32_calendar_demo
& .\build\win64-ninja-msvc-debug\examples\calendar_demo\win32_calendar_demo.exe
```

Build `win32_calendar_demo_load_only` to run the same application from the
embedded supply. This variant restores device-local window placement from
`%LOCALAPPDATA%\AppTraverse\CalendarS0` automatically. Launch the
application without command-line arguments.

## Window and appearance settings

The main window has AppTraverse dropdown presenters for language, theme, and
the two event periods. While a list is open, arrow keys preview an option,
Enter or a click confirms it, and Escape restores the previous choice.
English and Russian are available, with system, light,
dark and soft dark appearance. Right-click the
notification-area icon and select **Keep widget on top** to pin or unpin
the Next meeting window. Turning pinning on also shows the widget if it was
hidden. **Show widget** shows it without changing the pin.

Click the tray icon to open the main window. The widget uses a larger Windows
message font and blinks the clock separator once a second. Use the widget
dropdown to choose a window of 1, 3, 7, 14 or 30 days for the next timed
meeting. The Events dropdown chooses the main list's period independently and
defaults to 30 days. The widget sizes itself to the clock and the meeting text
within the monitor's work area, wrapping longer titles. Its optional glass
backdrop uses a solid surface when blur is unavailable, high contrast is on,
or the app theme differs from the system theme.

The embedded application saves the profile on **Exit** in the tray and when
Windows confirms that the user session is ending. Cancelling sign-out keeps
the application running. The embedded application restores
language, theme, pinning, both periods, the first visible list row, window
visibility and maximization from LOCAL.
AppTraverse restores the main window's size and each window's location,
including the preferred monitor. The widget calculates its size for its
current content and display.

To build the embedded MinSizeRel executable, first build
`win32_calendar_demo_load_only` in Debug to generate its supply with the
separate `calendar_distill` build tool. Then configure
a separate Ninja build with `CMAKE_BUILD_TYPE=MinSizeRel` and
`APPTRAVERSE_BUILD_CALENDAR_DEMO=ON`. Set
`APPTRAVERSE_CALENDAR_DEBUG_SUPPLY_HEADER` if the Debug build used a directory
other than the standard preset. Build the `win32_calendar_demo` target.

## Build on Linux

Use a C++20 compiler, CMake, Ninja, GTK 3, libcurl, GLib/GIO and libsecret
development packages. For example, Ubuntu provides `libgtk-3-dev`,
`libcurl4-openssl-dev` and `libsecret-1-dev`. A Secret Service provider in
the desktop session stores the Google refresh token. The tray icon uses GTK
status icons where the desktop supports them. Only desktops without a tray show
the header menu for widget visibility, pinning, refresh and exit. If the tray
disappears while the main window is hidden, the shell requests a visible main
window through the model so the menu remains reachable.

```sh
cmake -S . -B build/calendar-linux -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DAPPTRAVERSE_BUILD_CALENDAR_DEMO=ON -DAPPTRAVERSE_BUILD_EXAMPLES=OFF \
  -DAPPTRAVERSE_BUILD_AETHER_LINK=OFF -DBUILD_TESTING=OFF
cmake --build build/calendar-linux --target linux_calendar_demo
./build/calendar-linux/examples/calendar_demo/linux/linux_calendar_demo
```

The Linux build runs a separate distiller. The embedded build automatically
uses `$XDG_DATA_HOME/AppTraverse/CalendarS0` for USER and
`$XDG_STATE_HOME/AppTraverse/CalendarS0/local` for LOCAL. The XDG
defaults are `~/.local/share` and `~/.local/state`. As on Windows, ordinary
Debug starts with a fresh graph. For Linux tests, configure with
`BUILD_TESTING=ON` and `APPTRAVERSE_SHARED_NODE_TESTS_ONLY=ON` to omit
unrelated desktop example fixtures. Build the Calendar test targets and
`calendar_embedded_fixture` before running the CTest labels below.
The native test uses Xvfb when available. Wayland compositors can limit
absolute placement and keeping the widget above other windows.

For the SwiftUI application, follow the [macOS build and test instructions](macos/README.md).

Linux Calendar enables its size profile for `MinSizeRel` by default. The
shipping targets use the system C++ runtime. Set
`APPTRAVERSE_CALENDAR_MINIMUM_SIZE=OFF` to return to the standard AppTraverse
profile with the statically linked C++ runtime.

For the smallest build, use Clang and matching LLD and LLVM archive tools.
With other example targets and Æther disabled as shown above, configure
with `APPTRAVERSE_CALENDAR_DEDICATED_SIZE=ON` to apply the optimization
across the linked application libraries. For a standalone Calendar
configuration, `APPTRAVERSE_ENABLE_TELEMETRY=OFF` removes internal
telemetry. On glibc 2.36 or newer, set
`APPTRAVERSE_CALENDAR_PACK_RELOCATIONS=ON` to reduce ELF relocation size.
Leave relocation packing at its default OFF for older glibc installations.

## Connect a Google account

1. Enable the Google Calendar API in your Google Cloud project, configure its
   consent screen and create an OAuth client of type **Desktop app**. Add the
   Google account to the test audience if the project uses External Testing.
2. Set `APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_ID` and, if the Desktop app credentials
   include one, `APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_SECRET` in the launch environment.
3. Start the executable and choose **Connect Google Calendar**. Approve access in the system
   browser. The client asks for read-only access to the calendar list and events.
   It reads the calendars selected in Google Calendar that allow reading events.
   Users of earlier builds can select **Connect Google Calendar** again to
   add the calendar-list permission while keeping their original connection
   until the new consent succeeds.

The C++ client uses a temporary loopback callback for the OAuth authorization
code. Windows uses WinHTTP and Windows Credential Manager. Linux uses
libcurl, GIO, and Secret Service. macOS uses URLSession, the system browser,
and Keychain. The account can
be disconnected from the application. Google accounts can also revoke access
from their account settings. External Testing authorizations for Calendar
expire after seven days. Public release generally requires verification of the
Calendar scope. [Desktop OAuth](https://developers.google.com/identity/protocols/oauth2/native-app)
· [Google OAuth audiences](https://support.google.com/cloud/answer/15549945).

The service replaces its event list only after it has received every page of the
next 30 days of events. It refreshes every five minutes or on request from
the window or tray. The model records successful snapshots in USER through
native Events. The embedded build saves USER on normal exit. On Windows
it also saves on confirmed Windows session end in
`%APPDATA%\AppTraverse\CalendarS0\user.bin`.
Device settings and window state go into the separate LOCAL profile.
Only the service and the operating-system credential store handle OAuth tokens.

When Google is temporarily unavailable, the list and widget use the saved
calendar for the existing connection and the main window shows the last
successful sync time. The model removes events through an expiration Event
once they end, even offline. All-day events expire on their exclusive end
date in the local calendar. Reconnecting fetches the current Google data.
Selecting **Disconnect** clears the saved calendar.

## Components and tests

The project's `calendar_demo_components` library extends the AppTraverse
text and list presenters for the clock font and the first visible meeting.
The desktop host handles session shutdown. The notification adapter retries
failed submissions and sends an acknowledgment to the model after Windows
accepts the reminder. If another meeting becomes due while the tray is
unavailable, the model groups it with the pending meetings that have yet to start.

Configure with `BUILD_TESTING=ON` for the test executables. Run the headless
suite independently of the Windows presentation tests. Both suites use
synthetic meetings and require no Google sign-in.

```powershell
cmake --preset win64-ninja-msvc-debug -DAPPTRAVERSE_BUILD_CALENDAR_DEMO=ON -DBUILD_TESTING=ON
cmake --build --preset win64-ninja-msvc-debug --target apptraverse_calendar_data_test apptraverse_calendar_service_test apptraverse_google_oauth_test apptraverse_calendar_model_test apptraverse_calendar_reminder_delivery_test
ctest --test-dir build/win64-ninja-msvc-debug -L calendar_headless --no-tests=error --output-on-failure
cmake --build --preset win64-ninja-msvc-debug --target apptraverse_calendar_win32_test
ctest --test-dir build/win64-ninja-msvc-debug -L calendar_native --no-tests=error --output-on-failure
```

The native tests send simulated sign-out messages only to their own fixture
windows. For cross-monitor coverage, use two displays with different scaling
and check the DPI values printed by verbose CTest.

[AppTraverse Application Canon](../../docs/architecture/ApplicationCanon.md)
· [UI Architecture Canon](../../docs/architecture/UIArchitectureCanon.md)
· [UI Component Canon](../../docs/architecture/UIComponentCanon.md)
· [Windows canon review and test results](../../docs/validation/calendar-windows-canon-2026-12-18.md)
· [Earlier Calendar prototype audit](CANON.md)
