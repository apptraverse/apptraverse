# macOS WindowCatalog

The macOS port builds the shared WindowCatalog graph with native presenters
and renders it through the SwiftUI host.

## Build and run

Requires macOS 13+, Xcode with its macOS SDK and Swift compiler, Ninja, CMake,
and a C++20 compiler. The tested toolchain uses MacPorts clang 20 for C/C++ and
Objective-C++, and Xcode Swift. From the repository root:

```sh
scripts/build_macos_window_catalog.sh
open build/macos-debug/examples/window_catalog/macos/macos_window_catalog_demo.app
```

The script builds only WindowCatalog, its native acceptance/lifecycle checks,
and the named common regression checks. It preserves the build/cache and uses
Debug. `CC`, `CXX`, `CMAKE`, `CMAKE_BUILD_PARALLEL_LEVEL` and the first positional
build-directory argument can override the defaults.

The normal Debug application creates a fresh graph on every run and prints its
fresh profile directory. It does not resume a previous USER. The default parent
directory is `~/Library/Application Support/AppTraverse/WindowCatalog`; pass
`--state-dir /absolute/path` to the executable inside the app bundle to select
another parent. Child Close updates the session in RAM. Application Close or
Cmd-Q drains accepted work and writes USER to `user.bin` and device state to
the profile's LOCAL store. An explicit `--state-dir` places LOCAL at
`local/user.bin` within that profile.

`macos_window_catalog_demo_load_only` is the explicit cold-load consumer of the
embedded supply produced by `apptraverse_export_window_catalog_macos` in the
Debug build.
Start it with an empty `--state-dir`, close it, then restart with the same path
to restore its USER and LOCAL. Pair them with the matching authored S0 supply.
Use an isolated profile for a new prototype shape and keep earlier profiles
for their matching builds.

## Architecture and native behavior

The common `WindowCatalogPresenterFactory` builds the graph. The two catalog
presenters add catalog-specific list intents and main-viewport reporting to the
generic macOS presenters. The shared `WindowCatalogModelSession` owns the model
runtime, publication sidecars, separate USER and LOCAL RAM stores, and shutdown
persistence.

SwiftUI renders the shared layout in independent titled, resizable windows.
The main window owns the list and Add, Open and Delete, plus the Theme,
Language and Layout menus. Each window has one fullscreen action at the top
trailing edge, with F11 and Escape for the focused window. The existing macOS
system bridge handles placement, native Close, Cmd-W/Cmd-Q and stacking. Row
double-click opens or focuses a child. Native handles and adapters stay
transient, and UI commands reach the model through presenters and Events.

USER owns the catalogue entries. LOCAL owns selection, window visibility and
order, measured viewports, and device appearance and placement.

Desktop coordinates use the primary screen's upper-left origin and signed
positions; dimensions are client dimensions in logical points. Native work-area
and frame observations travel through Events. Ordinary publications update text
and controls without reapplying stale geometry; only explicit model frame
requests move/resize a live window. Close, reopening and deletion retain their
shared-model semantics.

The native acceptance harness uses the real host, bridge, presenters, proxy,
model thread and publications. It checks Debug startup separately from an
embedded seed/cold process pair, and writes PNGs of its own window contents to
the build's `macos-acceptance` directory. This does not require screen-recording
or Accessibility permission. It is distinct from external mouse/keyboard UI
automation, which needs a compatible Computer Use service.

The [iOS port](../ios/README.md) has its own native acceptance fixture.

## MinSizeRel size policy

`APPTRAVERSE_MACOS_MIN_SIZE_OPTIMIZATIONS` defaults to `ON` for macOS
`MinSizeRel` only. The shared `cmake/apple_min_size.cmake` policy applies `-Oz`,
ThinLTO, hidden symbols, function/data sections, no C++ exceptions or RTTI,
no Objective-C exceptions, linker dead stripping and post-link `strip -x`.
Swift retains `-Osize` whole-module optimization and its platform ABI.
The bitcode archiver and ranlib are selected from the active Clang toolchain;
this also supports MacPorts LLVM newer than Xcode's archive tools.
Debug and other platforms are unaffected. The iOS option remains independent.

Use a Debug-distilled supply from the matching model/schema revision with
`APPTRAVERSE_WINDOW_CATALOG_MACOS_DEBUG_SUPPLY_HEADER`. Preserve older
experimental profiles and select a separate `--state-dir` when validating a
new supply. See the macOS MinSizeRel validation report dated 2026-11-11.
