# AppTraverse Command Library

This Windows example catalogs terminal commands as plain text. Open a
workspace directory, organize commands in nested folders, edit them, mark
favorites and copy a selected command to the clipboard. The application
does not execute commands and requires no account or service.

## Files and application state

The application creates a separate Markdown file for each command. The file
contains a stable identifier, a favorite flag, a heading and a fenced code
block. Keep the metadata comment when editing the file elsewhere. The
filename can change while the identifier stays the same. Opening or
reactivating the window and choosing **Refresh** reads external changes.
A save with a stale revision is rejected and the editor
retains its draft. The format was authored for this example.

The selected workspace, filters, expanded folders, selection, scroll
anchor, draft and window state are device-owned LOCAL state. Markdown
files are the portable data, so this example has no writable USER archive
for command contents. The external workspace files are read and written
at the filesystem boundary. Applying or replaying model Events never
repeats those operations. The authored window graph and event prefabs
are in the embedded BACKING.

Windows uses the standard AppTraverse profile for `TermemoS0`. The
**Use local workspace** button creates a workspace under that local
profile. **Choose workspace** uses a native directory picker.

## Build and check

Enable `APPTRAVERSE_BUILD_TERMEMO` when configuring AppTraverse.
On Windows, a Debug build of `termemo_embedded_supply` generates the
header with the separate `termemo_distill` executable. Set
`APPTRAVERSE_TERMEMO_SUPPLY_HEADER` to that
`examples/termemo/generated_distilled/termemo_supply.h` file in the Debug
binary tree when configuring a separate MinSizeRel build. Build and run
`termemo_windows` in MinSizeRel without application arguments.

With `BUILD_TESTING=ON`, build `termemo_files_test` and
`termemo_headless_test`. Run both with CTest.
`termemo_windows_acceptance` is an explicit Windows Debug target that
drives the actual installed-style build. Pass the path to the
MinSizeRel executable to the acceptance runner on an interactive desktop.
It requires a fresh Termemo profile and writes only synthetic commands
in the new workspace.

The Windows acceptance checks the real ListBox selection and top row,
search, a multiline draft, and window placement across separate processes.
It also restarts after maximizing the window and verifies its normal
placement when restored. The placement assertion allows one physical
pixel for DPI rounding.

This S0 prototype uses the [application canon](../../docs/architecture/ApplicationCanon.md).
Managed distribution is out of scope.
