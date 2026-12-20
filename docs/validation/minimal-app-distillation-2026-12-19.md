# MinimalApp supply authoring and profile audit

S0 base `7283d04a92670e4226664e205cbb6c9e65dfd8fc`.
Audited source and build wiring `714ac32dd349ccc62a8d6bcc52e1f12cbe95ceaf`.

- Windows authors its supply through
  `apptraverse_export_minimal_distilled_graph_windows`. The ordinary Debug
  application builds a fresh graph. The embedded session is shared by the
  load-only fixture and shipping configurations.
- Windows and Linux resolve default USER and LOCAL paths via the desktop
  profile library. `--state-dir` retains the existing isolated fixture layout.
- The Web adapter reports viewport measurements through the model proxy.
  The published LOCAL viewport decides page presentation. A resize observed
  during a save is resubmitted after input resumes.
- Windows, Linux, Web and Android identify partition failures and attempt
  both writes at checkpoint.

## Executed checks

- The macOS Debug exporter generated a new embedded MinimalApp header. Both
  macOS headless tests passed. The model scenario took 398.46 seconds and the
  disk round trip took 38.89 seconds.
- The Windows exporter entry compiled on macOS with a headless graph
  adapter. It wrote a header, returned failure for an unwritable output
  path, and returned a usage error when the path was absent.
- The Windows load-only session source compiled on macOS with headless
  presenters. A fresh session wrote separate USER and LOCAL files. Cold
  startup restored `Activated Row A` from USER and open Detail from LOCAL.
- The actual Windows CMake file passed host-side builds with small stand-ins
  for native sources. The probe covered single-config Debug, MinSizeRel
  with an imported supply, a sibling target consuming the header, and
  Ninja Multi-Config with separate headers. Multi-config can schedule the
  exporter when building Debug. The Debug link uses the fresh model
  session. The load-only fixture and MinSizeRel link the embedded session.
- Host compiler syntax checks covered Windows Debug and the Linux and Android
  embedded model-session sources.

```sh
cmake --build build/macos-debug --parallel 2 --target \
  apptraverse_export_minimal_distilled_graph_macos \
  apptraverse_minimal_app_headless_test \
  apptraverse_unload_presented_window_minimal_disk_roundtrip_test
build/macos-debug/examples/minimal_app/macos/apptraverse_export_minimal_distilled_graph_macos \
  build/macos-debug/minimal-app-distillation-s0/embedded-distilled-minimal-macos.h
ctest --test-dir build/macos-debug --no-tests=error --parallel 2 --timeout 3600 \
  --output-on-failure \
  -R '^apptraverse_(minimal_app_headless|unload_presented_window_minimal_disk_roundtrip)_test$'
```

The other local checks used
`check-windows-build-graph.py`, `check-export-and-restore.py` and
`check-portable-session-syntax.py` under
`build/macos-debug/minimal-app-distillation-s0`. The same directory contains
the logs and generated test supplies.

Native Win32 compilation and acceptance are assigned to the Windows host.
This pass used isolated profiles and headless fixtures. Native GTK and browser
runs were unavailable because the local environment lacked the GTK and
Emscripten development tools. The existing iPhone evidence belongs to the S0
base audit.
