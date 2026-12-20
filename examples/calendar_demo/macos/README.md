# Google Calendar on macOS

The SwiftUI Calendar runs on macOS 13 and later. Open the main list from
the status menu. The same menu shows, hides and pins the widget. The widget
shows the clock and the next timed meeting in its own window. Choose the
widget horizon, main list period, language and theme in the main window.

## Build and run

Configure with a macOS AppTraverse C++20 toolchain and Xcode.

```sh
cmake -S . -B build/macos-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 -DAPPTRAVERSE_BUILD_CALENDAR_DEMO=ON
cmake --build build/macos-debug --target macos_calendar_demo calendar_macos_supply
open build/macos-debug/examples/calendar_demo/macos/macos_calendar_demo.app
```

Debug creates a fresh graph. The dedicated `calendar_macos_distill` tool
produces the embedded supply at build time.

```sh
cmake -S . -B build/macos-minsize -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 -DAPPTRAVERSE_BUILD_CALENDAR_DEMO=ON \
  -DAPPTRAVERSE_CALENDAR_MAC_SUPPLY_HEADER="$PWD/build/macos-debug/examples/calendar_demo/macos/generated_distilled/embedded_calendar_macos_supply.h"
cmake --build build/macos-minsize --target macos_calendar_demo
```

Launch the MinSizeRel application without arguments. On quit it saves
`user.bin` and `local/user.bin` under
`~/Library/Application Support/AppTraverse/CalendarS0`.
The saved calendar remains available offline. The model expires meetings
and updates USER through its native events.

## Connect Google Calendar

Enable the Calendar API and create a Google OAuth client of type **Desktop
app**. Provide its client ID through
`APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_ID` in the process environment. Set
`APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_SECRET` if required by the client
configuration. Launch the executable from the same shell so it inherits
those variables, then choose **Connect Google Calendar**.

```sh
build/macos-minsize/examples/calendar_demo/macos/macos_calendar_demo.app/Contents/MacOS/macos_calendar_demo
```

The system browser handles consent. The app requests read-only access to
calendar lists and events, uses URLSession for HTTPS, and stores the refresh
token in Keychain. [Google Desktop OAuth](https://developers.google.com/identity/protocols/oauth2/native-app)

## Tests

Configure Debug with `BUILD_TESTING=ON`, then build and run:

```sh
cmake --build build/macos-debug --target apptraverse_calendar_mac_data_test \
  apptraverse_calendar_mac_model_test calendar_mac_fixture
ctest --test-dir build/macos-debug -L 'calendar_headless|calendar_native' --output-on-failure
```

The native fixture uses an isolated profile and a synthetic calendar
provider. It exercises the native meeting-list viewport, keeps the first
visible row when a language change replaces the rows, and restores the
saved position during a cold offline start. It also checks Refresh while
connected and offline. Run it in a logged-in macOS desktop session.
