# Window-only development build

## Windows 7 baseline and constraint layout

Use the Visual Studio 2022 desktop v143 toolset (verified compiler 14.44).
Initialize its developer shell before configuring the Ninja Debug preset, or
use the VS2022 preset. VS2026/v145 STL introduces mandatory newer-Windows APIs;
configuration rejects it instead of silently breaking the Win7 baseline.
`WINVER`, `_WIN32_WINNT` and `_STL_WIN32_WINNT` are set to `0x0601` by the shared
compile policy. The GUI executable declares a Windows 7 subsystem and supports
optional per-monitor DPI awareness on newer Windows. An import-table audit does
not replace running the executable and its compatible CRT on an actual Win7 OS.

The [system-settings/accessibility plan](system-settings-accessibility-plan.md)
defines the shared, local layout engine and the remaining platform stages.
WindowCatalog's main-window context menu (right-click or the keyboard Menu key)
provides automatic, horizontal and vertical layout, plus reset to the current
supply definition. Changes use model Events and survive USER Save/Load; system
font, colors, measured sizes and window-local layout caches are never saved as
layout overrides. Use a new `--state-dir` for this S0 development schema and pair
USER with its matching supply; older experimental profiles are preserved.

The main-window Theme menu offers From system, Light, Dark and Soft dark.
These settings are stored on ordinary `UiDeviceState` objects marked
`ClientLocalState`, persisted with native object serialization in
`<profile>/local/user.bin`. `<profile>/user.bin` contains portable state.
No INI is read or written. Preferences now belong to the profile rather than all
WindowCatalog instances of a Windows account. From system follows OS colors;
the other choices use the platform's light colors or dark palette. Soft dark uses graphite
(#202020/#2B2B2B); High Contrast overrides appearance preferences.

The local graph also stores the previous OS environment and window/monitor
placements. Startup compares current Windows settings before presenting windows;
changes, missing/returned monitors and placement decisions use local Events.
See [the contract](architecture/ClientLocalEnvironment.md). Use a **fresh profile**
with this S0 revision; old experimental profiles are preserved and not migrated.
For a portable transfer, pass the matching model USER to the destination profile.
To additionally seed a new destination's LOCAL, use the load-only binary with
`--state-dir <destination-profile> --local-seed-dir <source-profile>/local`.
An existing destination LOCAL is retained, even when a seed is supplied.
Normal Debug deliberately starts fresh; use `win32_window_catalog_demo_load_only`
for restart/persistence checks.

WindowCatalog stores the list viewport in LOCAL by the first visible row's
object ID and its offset in logical pixels where the native control supports
partial rows. A USER-only transfer keeps the destination's viewport. If that
row is absent from the received catalog, the viewport opens at the start and
the retained anchor can resolve again when the row returns. Regenerate the
embedded supply for each platform before running the load-only consumer.

## Desktop Debug and embedded supply

| Platform | Ordinary Debug | Cold-start test consumer | Debug supply exporter |
| --- | --- | --- | --- |
| Windows | `win32_window_catalog_demo` | `win32_window_catalog_demo_load_only` | `win32_window_catalog_supply_exporter` |
| Linux GTK | `linux_window_catalog_demo` | `linux_window_catalog_demo_load_only` | `linux_window_catalog_supply_exporter` |

Build `apptraverse_window_catalog_embedded_supply` in Debug to generate
`examples/window_catalog/generated_distilled/embedded_distilled_window_catalog_supply.h`
in the build tree. Each cold-start consumer also depends on that target. The
standalone exporter accepts one positional output directory and can run without
a graphical session. For a non-Debug build, point
`APPTRAVERSE_WINDOW_CATALOG_DEBUG_SUPPLY_HEADER` to the matching header for that
platform. The non-Debug application loads the embedded supply.

Use `--state-dir <directory>` to isolate a profile. The cold-start consumer and
non-Debug application also accept `--local-seed-dir <directory>` for a new LOCAL.
The ordinary Debug application constructs a fresh graph in memory and allocates
a separate `debug-run-*` profile directory on each launch.

The opt-in historical Surface UI (`APPTRAVERSE_BUILD_LEGACY_EXAMPLES=ON`) has
separate Debug exporters `apptraverse_export_surface_ui_windows`,
`apptraverse_export_surface_ui_windows_v1` and `apptraverse_export_surface_ui_linux`.
They accept one positional output directory and produce
`embedded_surface_ui_supply.h`. The Surface UI's Debug `--load-only` argument
uses the matching embedded supply, including the separate Windows v1 supply.

All AppTraverse-owned serialized classes have one current schema, v0, retaining
ClassId. The previous development formats are deliberately unsupported. Use a
new `--state-dir` for this revision; existing profiles are never deleted or
migrated automatically.

Serialized scalar defaults are set by explicit `ae::ObjProp` creation
constructors (distillation/dynamic creation), not in member declarations.
Deserialization supplies persisted fields. Native handles, replay cursors and
other nonserialized lifecycle state are initialized by both construction paths.
`base_{*this}` in the object macro is an inheritance binding, not a data default.
Business defaults in non-object records (for example journal retention) remain.

C++ exceptions and RTTI are disabled. Unsupported version readers and throwing
stubs were removed. Fatal boundary diagnostics remain stderr+abort, not a logging
subsystem. Publication profiling and instrumented storage logging are removed.
The dependency telemetry is disabled by `cmake/aether_user_config.h`.

MinSizeRel intentionally retains `/GS-`, `/GUARD:NO`, `/fp:fast`, and the size/LTCG
settings requested for this development demo. Debug/Release test code must use
the same schema and object layouts as the linked libraries.

Optional extended controls dispatch through `Presenter::OnCommand` on the
actual child object. Registration no longer installs a process-global router.
