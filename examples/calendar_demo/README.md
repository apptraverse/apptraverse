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
& .\build\win64-ninja-msvc-debug\examples\calendar_demo\win32_calendar_demo.exe --demo
```

`--demo` displays sample events and lets you exercise disconnect and reconnect
locally. Run the executable without `--demo` to use Google Calendar.

Build `win32_calendar_demo_load_only` to run the same application from the
embedded supply. This variant restores device-local window placement from
`%LOCALAPPDATA%\AppTraverse\CalendarPrototype` on a normal launch. You can
choose another directory with `--state-dir`. The demo defaults to an in-memory
profile.

## Window and appearance settings

The main window has language and theme dropdowns. English and Russian are
available, with system, light, dark and soft dark appearance. Right-click the
notification-area icon and select **Keep widget on top** to pin or unpin
the Next meeting window. Turning pinning on also shows the widget if it was
hidden. **Show widget** shows it without changing the pin.

Click the tray icon to open the main window. The widget uses a larger Windows
message font and blinks the clock separator once a second. Use the widget
dropdown to choose a window of 1, 3, 7, 14 or 30 days for the next timed
meeting. The main event list shows the next 30 days.

Use **Exit** in the tray to save the profile. The embedded application restores
language, theme, pinning, widget horizon, the first visible list row, window
visibility and maximization from LOCAL.
Window sizes and positions use AppTraverse's device state, including preferred
monitor, DPI and the monitor work area.

To build the embedded MinSizeRel executable, first build
`win32_calendar_demo_load_only` in Debug to generate its supply. Then configure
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
next 30 days of events. It refreshes every five minutes and keeps the last
successful list in memory during network interruptions. The model receives
connection state and event data through its queue. Only the service and the
operating-system credential store handle OAuth tokens.

[AppTraverse canon review and verification](CANON.md)
