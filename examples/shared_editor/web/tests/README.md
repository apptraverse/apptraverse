Run against a built Web editor and the native S0 fixture writer:

```powershell
python examples/shared_editor/web/tests/cold_reopen.py --web-build build/shared-editor-web --fixture-writer build/shared-editor/examples/shared_editor/Debug/apptraverse_shared_editor_legacy_fixture.exe --channel chrome
```

Python Playwright and Chromium must be installed. Omit `--channel` to use
Playwright Chromium. The runner serves COOP/COEP headers on a temporary localhost
port, generates native USER with the real legacy writer, uses a fresh browser
context and unique profile, exercises Unicode input and Undo/Redo, navigates to
`about:blank`, and checks the restored text on a real cold page load. It never
calls `syncfs` after the edit: the application must persist through its normal
commit and pagehide boundaries. No existing profile or build is removed.
