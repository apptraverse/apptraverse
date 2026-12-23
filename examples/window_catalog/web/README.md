# WebAssembly WindowCatalog

WindowCatalog uses the shared `WebApplicationHost`, model session, publication
buffer, UI mirror and DOM presenters. The browser shell forwards native input
and viewport observations through model Events. The model owns the active page,
localized text and semantic layout constraints. Native DOM measurement and the
shared AppTraverse engine produce UI-local control rectangles. List commands capture holder IDs from the
displayed mirror; Wasm-to-JavaScript object IDs retain their unsigned 32-bit
identity.

## State and lifecycle

USER and LOCAL use separate ordinary `RamDomainStorage` partitions over embedded
BACKING. Language and appearance belong to LOCAL; portable windows and constraint
overrides belong to USER. Add, child Close, reopen, Delete, menu changes, paging
and resizing do not write files.
The browser captures the current model at `visibilitychange` to hidden and at
`pagehide`. An earlier capture does not suppress a later boundary after new
commands have been accepted. Accepted model commands finish before the model serializes its
current state into the same binary `user.bin` representation. The main browser
thread queues `user.bin`, `local/user.bin` and their directory metadata in one transaction
against the already-open IDBFS database, and calls `commit()` before returning
from the lifecycle event. Returning to the visible page keeps the live model.
There are no object-layer files, checkpoint sidecars or gesture saves.

**Close application** queues this snapshot before requesting model shutdown,
so immediately closing/reloading the tab does not depend on the later worker
teardown callback. While the page remains alive, the existing asynchronous
shutdown path also saves, unloads the UI and awaits IDBFS completion before
displaying **Stopped**. A lifecycle commit request is not a synchronous durability
acknowledgement; crashes and termination without a lifecycle event remain outside
this boundary.

Normal Debug starts with fresh USER over the build-produced initial BACKING.
It never deserializes earlier USER; its shutdown file is
`/persistent/window_catalog_web_state/debug-run-<id>/user/user.bin`. Previous
profiles are left unchanged. The shell accepts a `state-dir` URL query for a
different profile parent. IDBFS is initially populated for both variants so a
fresh Debug run can preserve the earlier browser files.

Use **`web_window_catalog_demo_load_only.html`** for manual close/reopen checks.
It is a Debug consumer for cold-restart acceptance, reads `user.bin` from the
exact `state-dir` query directory (default `/persistent/window_catalog_web_state`) and
uses the same embedded BACKING as the normal Debug application. The separate
build-host producer runs under Node; builder and distillation definitions are
absent from both runtime application translation units. Non-Debug builds consume
the header prepared by Debug and do not build the producer. Non-Debug browser
packaging was not run in this port acceptance.

## Native menu controls

The shared `CatalogUiState` and `ComposeCatalogMenu` supply author Theme and
Language. The shell reflects model labels and selection through labeled native
DOM selects and forwards command indices through the model proxy. The old
content Language button and separate appearance checkbox are absent. Pager
accessible labels and lifecycle status strings also come from model localization.
Native selects retain browser keyboard and accessibility behavior.

Auto follows live browser color-scheme notifications; forced colors takes
priority over explicit themes on shell and window surfaces. Existing device
LOCAL wins over an optional whole native LOCAL seed. Save/stop input blocking
includes menus, pager buttons, dots, keyboard paging and swipes.

## Incremental build

The verified Windows toolchain is Emscripten 3.1.64 with its explicit Node
24.19.0 executable. Run from the repository root in an Emsdk environment; avoid
an unrelated Node executable earlier in `PATH`.

```powershell
cmake -S . -B build/wasm-ninja-debug -G Ninja `
  -DCMAKE_BUILD_TYPE=Debug `
  -DCMAKE_TOOLCHAIN_FILE=C:/Users/nickc/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake `
  -DCMAKE_CROSSCOMPILING_EMULATOR=C:/Users/nickc/emsdk/node/24.19.0_64bit/node.exe `
  -DAPPTRAVERSE_BUILD_AETHER_DEMOS=OFF -DAPPTRAVERSE_BUILD_LINUX_GUI=OFF `
  -DBUILD_TESTING=OFF

cmake --build build/wasm-ninja-debug --parallel 6 --target `
  web_window_catalog_demo web_window_catalog_demo_load_only `
  apptraverse_window_catalog_web_embedded_session_test

& C:/Users/nickc/emsdk/node/24.19.0_64bit/node.exe `
  build/wasm-ninja-debug/examples/window_catalog/web/apptraverse_window_catalog_web_embedded_session_test.js
```

Change the toolchain and Node paths for another SDK installation. The verification
run additionally passed `-C .artifacts/android-dependency-sources.cmake` to reuse
existing dependency sources with the verified 27-patch Æther chain. That local
initial-cache file is not a required repository artifact. `AE_NO_DEBUG_LOG=ON`
was used; Debug assertions remained enabled.

## Browser acceptance

Serve with COOP/COEP headers; the pthread model worker requires cross-origin
isolation and `SharedArrayBuffer`. The repository server supplies those headers.

```powershell
python tools/serve_wasm.py build/wasm-ninja-debug/examples/window_catalog/web --port 8785

# Run in a second terminal with Chrome available to Playwright.
python tools/window_catalog_web_display_test.py `
  --url http://127.0.0.1:8785/web_window_catalog_demo.html `
  --load-url http://127.0.0.1:8785/web_window_catalog_demo_load_only.html `
  --artifacts .artifacts/window-catalog-display
```

The browser display check exercises the current WindowCatalog fixture. The
portable state, scroll, and supply update checks share the same browser helper.
