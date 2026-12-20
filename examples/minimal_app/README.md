# Minimal AppTraverse application template

Independent application-template example. On Windows it uses the
shared platform stack (`ApplicationModelRuntime`, `WinApplicationHost`,
`ApplicationUiSession`) with its own model, events and window composition.

## Build

Configure the repository with `APPTRAVERSE_BUILD_EXAMPLES=ON`. The Windows
application target is `win32_minimal_app`. The explicit restore fixture is
`win32_minimal_app_load_only`.

## Prepare the Windows supply

Build the supply target in a Debug Ninja build. It invokes the standalone
`apptraverse_export_minimal_distilled_graph_windows` executable and writes
`examples/minimal_app/windows/generated_distilled/embedded_distilled_minimal_app_supply.h`
under that build directory.

```text
cmake --build <debug-build> --target apptraverse_minimal_app_embedded_supply
```

The exporter also accepts an explicit output header path. Its parent
directory must exist.

```text
apptraverse_export_minimal_distilled_graph_windows.exe <output-header>
```

For a separate single-config MinSizeRel build, set
`APPTRAVERSE_MINIMAL_APP_DEBUG_SUPPLY_HEADER` to the generated header. A
multi-config build uses per-configuration headers from the separate exporter.
The load-only fixture and shipping session read those headers.

## Run the Windows application or restore fixture

```text
win32_minimal_app.exe [--state-dir <profile>]
win32_minimal_app_load_only.exe [--state-dir <profile>]
```

Ordinary Debug starts a fresh graph for each run. The load-only fixture and
MinSizeRel load the matching embedded BACKING and restore the current S0
USER and LOCAL partitions when present. A missing partition is valid on
first launch.

On Windows the default profile uses Roaming AppData for USER and Local
AppData for LOCAL. They use the `AppTraverse/MinimalApp` namespace, with
a `local` subdirectory for LOCAL. On Linux the default
profile uses XDG data and state directories. An explicit `--state-dir`
stores the partitions at `<profile>/user.bin` and
`<profile>/local/user.bin`. Ordinary Windows Debug and the default Linux
Debug profile add a new run directory.

## Where things live

| Concern | Location |
|--------|----------|
| Application model type | `common/minimal_application.h` |
| Initial object graph and export | `windows/minimal_app_graph.cpp`, `windows/minimal_app_export_windows.cpp` |
| Model thread / persistence | `windows/minimal_app_model_session.cpp` |
| Win32 entry + host wiring | `windows/minimal_app_main.cpp` |

USER and LOCAL use separate ordinary `RamDomainStorage` instances. Closing
Detail keeps its graph in session RAM. On Windows and Linux the session
writes one `user.bin` per partition when the application shuts down.

## Extending

Add model nodes/events under `common/`, extend the graph builder for bootstrap,
and register presenters through existing UI composition APIs. Do not copy
platform message loops or publication plumbing — keep using `WinApplicationHost`.
