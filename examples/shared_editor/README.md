# SharedEditor on Windows and Linux

Configure a desktop Debug build with `APPTRAVERSE_BUILD_SHARED_EDITOR=ON`
and `APPTRAVERSE_BUILD_AETHER_LINK=ON`. On Linux, enable
`APPTRAVERSE_BUILD_LINUX_GUI` for the GTK executable. Build `shared_editor`
to run the editor with the checked-in native UI supply.

Start a host with `--host --profile <profile>`. Use `--client <invitation>`
with its own `--profile` for a client. Reopen the same profile to restore its
document and device state with the matching supply. On Linux, the default
profiles are `AppTraverse/SharedNodeEditor/host` and `client` under
`XDG_DATA_HOME` (or `~/.local/share`). Use `--profile` to reopen an existing
directory explicitly, including a previous working-directory profile.

## Author the UI supply

Build `apptraverse_shared_editor_supply_exporter` in Debug. Pass an output
header to this standalone executable. It uses the portable presenter
factories and runs headlessly. To deliberately regenerate the checked-in
header, build `apptraverse_generate_editor_ui_supply`.

Build `apptraverse_shared_editor_event_supply_exporter` in Debug to generate the
session and private push Event catalogs. The exporter takes two output headers,
in that order. The ordinary session and push consumer load the resulting
immutable catalogs from their embedded supply. To deliberately regenerate both
checked-in headers, build `apptraverse_generate_editor_event_supply`.

## Check cold restore

With `BUILD_TESTING=ON`, build `apptraverse_shared_editor_ui_model_test` in
Debug and run `ctest -C Debug -R '^apptraverse_shared_editor_ui_load_only_test$'`
from the build directory. This fixture restores an isolated native LOCAL
snapshot against the embedded supply and verifies presenter links, window
placement and appearance. For an end-to-end desktop smoke, use an isolated
`--profile` for both launches.
