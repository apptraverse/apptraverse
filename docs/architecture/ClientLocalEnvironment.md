# Local state of device and environment events

The contract was updated by the user on November 16, 2026
first consumer; common objects and comparisons are independent of Win32.

## Storage and transfer

`ClientLocalState` — A stored marker of the root of the local graph
it creates an ordinary object with its own area of ownership `ObjectScope.root_id`.
Its meanings, historical bases and Events use the same serialization of layers
`ObjId/ClassId/S`, New local events get the area
owner `CommitLocal`. Purely runtime objects don't become local
stored objects: HWND/HMONITOR/HFONT, subscriptions and layout results are not written.

`ClientLocalDomainStorage` sends the records of the marked graphs to a separate
`RamDomainStorage`; `OverlayDomainStorage` continue to apply the usual rules
USER/BACKING.Staff Retention records `<profile>/user.bin` portable
facilities `<profile>/local/user.bin` it's a single object format for LOCAL
storage, not your own INI/JSON or checkpoint
still saves only in RAM; the disk is written when the application is completed.
The reference to the local root remains in the portable graph, its contents remain in the LOCAL.
The historical directory snapshot holds this identity as a live-reference, not a live-reference
incorporates an old copy of the local state into its history.

When moving, the model is always updated. The local graph can be translated as seed
to a new device. `SeedClientLocalStorage` takes seed only in the absence of
its own destination graph, completely retains the existing LOCAL and does not mix
photos of two devices in Windows load-only assembly `--local-seed-dir <source-local>`
it plugs in this original seed. With the LOCAL available, the source doesn't even read.
After the transfer, the device independently changes local objects.

`UiDeviceState` contains a preference for Auto/Light/Dark and dark theme mitigation
the latest OS image, window observations and desired placement
via Proxy/Event/publication, isolated by profile, applied to all windows
this appendix exists `%LOCALAPPDATA%/.../appearance.ini` no more
it is readable and does not change; there is no automatic migration of the experimental format.

## Picture and events

Picture `UiDeviceEnvironment` contains:

- system DPI X/Y and text scale in thousands;
- current system theme, semantic colors, High Contrast
- system message font (name, height, weight, italic);
- preference to reduce animation, keyboard prompts, system flag
  screenreader; the latter is a prompt of the OS, not a check of the presence of the reader;
- signs of supported settings: the absence of an API is different from the settings turned off;
- active logic screens: key, boundaries, and workspace in desktop pixels
  Primary, orientation and refresh rate. The number is removed from the list.

The list is sorted by key: changing the order of the listing does not create an Event.
Compare the values, not the names of Windows messages.

When you start Windows adapter reads the real OS on UI thread. Model prepare
compares it to a downloaded LOCAL **before the first publication and creation of windows**:

- there's no previous picture — `UiDeviceEnvironmentChangedEvent` signified
  `kEnvironmentInitialized`, `had_previous=false`;
- values have changed - the same Event with the previous / new pictures, the reason
  `kStartup` dPI/displays/resolution/work-area/text/colors/accessibility mask
- event and new generation are not created.

While working, the same path uses the cause `kSystemNotification`.
`ObserveEnvironment` it does not change the business status of the directory or the constraints.
`UiWindowEnvironmentChangedEvent` describes the actual monitor, the DPI
and the geometry of a particular window by its ObjId, without saving HWND.
The DPI window can be read via optional `GetDpiForWindow`, on Win7 - system DPI.
The number of DPIs from a single window is never considered the DPI of all monitors.

## Accommodation permit through Events

For each window, the preferred and actually selected windows are stored separately
Windows maps a GDI name to an active target `QueryDisplayConfig` and
reads her PnP path `monitorDevicePath` through `DisplayConfigGetDeviceInfo`.
For drivers without such a path, the adapter looks for an active monitor through
`EnumDisplayDevicesW(..., EDD_GET_DEVICE_INTERFACE_NAME)`. For the virtual
or an RDP screen without a PnP path using a prefixed key `gdi:`.
This is a local connection identity, not a global serial number: a driver replacement
the change of the DISPLAY1/DISPLAY2 port or installation can give another key
it does not cancel the binding if there is a PnP interface path.

`ObserveEnvironment` after taking the picture, it forms
`UiWindowMonitorResolvedEvent` for changed accommodation permits:

- `kFound`: Preferred screen exists, it is selected;
- `kMissing`: The screen is gone, the primary screen is selected, or the first screen available
- `kUnavailable`: There are no screens, the application of placement is postponed.

Modification of Workspace/Permission/DPI also issues a new audit of the request
replay applies the choice already made, does not address the OS and does not create
if the screen returns, the new event returns the window to it.
Automatic fallback retains original preference
user displacement (`WM_EXITSIZEMOVE`) or an explicit model frame request
updates preference; service preference `WM_WINDOWPOSCHANGED` they only report facts.
If, during the absence of screen B, the user has completed the transfer of the window to C,
the return of B saves the window to C. This preference belongs to the particular window.
Closing the child window saves its placement until the next opening.
The deletion command in Windows WindowCatalog deletes the local window data from its
`ObjId`. A delayed message from the former HWND can no longer recreate them.
When booting a new USER, Windows builds a list of valid observations on the current one
if the imported catalogue temporarily lacks a window,
its preferred monitor, conventional geometry and full-screen mode are retained
at LOCAL, when you come back `ObjId` the window uses this data with consideration
actual set of monitors.

Size and position are retained in DIPs relative to the workspace, without
the global offset of the previous desktop. The presenter applies the published selection,
gets the real DPI of the target HWND, converts DIPs to pixels and limits the window
the overflow of content remains a common task
layout engine/scrollbars. Observation of the resulting geometry goes back
and does not convert the application of the request into a new user migration.
Observations of iconic/zoomed frames do not override normal placement
preservation of the maximized state remains a previously deferred separate possibility.

### Full-screen Windows WindowCatalog window

Windows Delivery specifies a bilingual button in the upper right corner of the client
in normal mode, the system header remains above it. Button and F11
they switch the mode, Esc returns the window to the normal view
the exit button remains visible when scrolling the content.

The activated mode is stored by `ObjId` window `CatalogUiState` via the LOCAL Event.
Windows applies publication to HWND and uses the full boundaries of the selected
the actual monitor and the DPI continue to be updated
recovery model stores the geometry of a normal window relative to the working window
hWND styles and `WINDOWPLACEMENT` acting in the current session.

### Full-screen mode Linux, Android and Web

Linux/GTK, Android and Web use the same `CatalogUiState`, window key
`ObjId` and LOCAL Event. Deliveries are set by localized commands and options
the commands change the model via proxy, and the UI applies
explicit deletion clears LOCAL windows
this window saves it to LOCAL until the same window returns `ObjId`.

- GTK transmits the native fullscreen request to the window manager on the selected model
  monitor and uses normal placement when exiting. GTK retains the name
  exit, if it is provided by the window system
  information about the monitor is used, and for the same descriptions - an index
  on Wayland, the composer chooses the position of the usual window.
- Android applies immersive to the active page and saves access to the menu
  back brings this page out of fullscreen through the same Event
  system panels in split screen mode are determined by Android.
- The Web deploys an active page in the viewport tab
  Escape uses the same Event
  browser mode fullscreen level monitor is not requested.
- Headless checks model and publication for desktop and paged deliveries with the same
  storage format and with the same window keys.

## Geometry of desktop and logical surfaces

`frame_dip` geometry of a particular kind of presentation; between species
it is not interpreted as the same physical desktop frame
it replaces the portable semantic request of the window.

- Windows and Linux/GTK desktop retain external frames, including native windows
  decorations, in DIPs relative to the workspace of the selected monitor.
  Client viewport and measured control rectangles remain runtime data.
- Android retains logical client surface in Android dp: native pixels
  divide `densityDpi / 160`. This is the surface inside Activity, no desktop
  decorations and global position; its origin is equal to `0,0`.
- Web Stores Logical Client Surface in CSS Pixels with Origin `0,0`.
  `devicePixelRatio`/DPI describes the environment and rasterization, but does not add native
  cSS viewport is not a physical external desktop frame.

Therefore, Android/Web does not promise desktop relocation or external recovery
the representative of each backend applies his or her explicit
predetermined surface view; LOCAL transfer is allowed only as initial
seed and then compared to the actual environment of the device.

Explicit `RequestFrame` — The command to present even when the arguments coincide
with stored semantic values: after local native movement
this command has to apply the original target again
the journal does not change, and the runtime publication marker awakens the presentation.
Repeated identical commands up to one publication are combined.Replay Apply
it restores data and does not create new native request or native feedback.

## Windows adapter and boundaries

Used `WM_SETTINGCHANGE`, `WM_THEMECHANGED`, `WM_SYSCOLORCHANGE`,
`WM_DISPLAYCHANGE`, `WM_DEVICECHANGE`, `WM_POWERBROADCAST`, `WM_DPICHANGED`,
and existing optional WinRT text/color subscriptions.
Repeated identical notifications from multiple windows are suppressed by comparison
images and model no-op. Metrics and rendering are updated immediately on UI thread;
you don't have to wait for the text to be available
baseline comparison, not a command to apply the old settings to Windows.
High Contrast retains priority over the chosen theme.

The Win7 path uses User32/GDI/SPI; the new DPI/WinRT APIs load dynamically.
Automatic layout is not delegated by system layout solvers.
Normal Debug keeps its fresh graph policy separate `debug-run-*/user`;
for recovery, you need to use load-only and the same profile/delivery.
Prototype S0-only: previous experimental profiles are stored separately
they are not migrated or read by a new incompatible scheme.

Inspections and actually executed volume:
[Windows local environment validation](../validation/window-catalog-local-environment-2026-11-16.md).

API documentation:
[EnumDisplayDevices](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumdisplaydevicesw),
[QueryDisplayConfig](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-querydisplayconfig),
[goal-track](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-displayconfig_target_device_name),
[EnumDisplayMonitors](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumdisplaymonitors),
[WM_DISPLAYCHANGE](https://learn.microsoft.com/en-us/windows/win32/gdi/wm-displaychange),
[WM_DPICHANGED](https://learn.microsoft.com/en-us/windows/win32/hidpi/wm-dpichanged).
