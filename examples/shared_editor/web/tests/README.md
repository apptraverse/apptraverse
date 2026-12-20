Run against a built Web editor and the native legacy fixture writer.

```powershell
python examples/shared_editor/web/tests/cold_reopen.py --web-build build/shared-editor-web --fixture-writer build/shared-editor/examples/shared_editor/Debug/apptraverse_shared_editor_legacy_fixture.exe --channel chrome
```

Python Playwright and Chromium must be installed. Omit `--channel` to use
Playwright Chromium. The runner serves COOP/COEP headers on a temporary localhost
port, blocks external connections, and checks that startup rejects the legacy
replica while preserving its bytes. In a separate, fresh offline audit profile,
it exercises Unicode input and Undo/Redo, navigates to `about:blank`, and checks
the restored S0 text on a cold page load. The runner leaves post-edit persistence
to the application's commit and pagehide boundaries.
