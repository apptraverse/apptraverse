# Google Calendar for Windows

This AppTraverse example shows upcoming Google Calendar events in a native
Windows window and desktop widget. It runs in the notification area, checks
for updates in the background and schedules reminders from the events it
has already read.

## Build and try the demo

Use the VS 2022 x64 developer shell and configure an ordinary Debug build.

```powershell
cmake --preset win64-ninja-msvc-debug -DAPPTRAVERSE_BUILD_CALENDAR_DEMO=ON -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF
cmake --build --preset win64-ninja-msvc-debug --target win32_calendar_demo
& .\build\win64-ninja-msvc-debug\examples\calendar_demo\win32_calendar_demo.exe
```

Build `win32_calendar_demo_load_only` to run the same application from the
embedded supply. This variant restores device-local window placement from
`%LOCALAPPDATA%\AppTraverse\CalendarPrototype` automatically. Launch the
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
code and WinHTTP for Google's token and Calendar endpoints. Windows Credential
Manager holds the refresh token for the current Windows user. The account can
be disconnected from the application. Google accounts can also revoke access
from their account settings. External Testing authorizations for Calendar
expire after seven days. Public release generally requires verification of the
Calendar scope. [Desktop OAuth](https://developers.google.com/identity/protocols/oauth2/native-app)
· [Google OAuth audiences](https://support.google.com/cloud/answer/15549945).

The service replaces its event list only after it has received every page of the
next 30 days of events. It refreshes every five minutes or on request from
the window or tray. The model records successful snapshots in USER through
native Events. The embedded build saves USER on normal exit or confirmed
Windows session end in `%APPDATA%\AppTraverse\CalendarPrototype\user.bin`.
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
· [Windows canon review and test results](../../docs/validation/calendar-windows-canon-2026-12-18.md)
· [Earlier Calendar prototype audit](CANON.md)
