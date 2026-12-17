The opt-in editor uses the existing multi-application lifecycle service. Build
incremental Windows Debug E0/E1, the native pack producer and health-aware launcher:

```powershell
./tools/build_shared_editor.ps1
```

This explicitly chooses static Debug CRT and inspects all delivered executable,
launcher and bitmap-helper DLL imports with `dumpbin`; historical development
defaults remain unchanged. It fails if a Debug CRT DLL is still required.

Publish Windows R0/E0 (English supplied, Russian optional), R1/E0 (adds optional
German) or R2/E1 (new linked ImageControl/Image and executable icon):

```powershell
./tools/publish_shared_editor.ps1 -Remote USER@HOST -Through 2 -NoBuild -RegistrationConfigFile registration.json -LinuxPublisherFile /path/to/linux/shared_editor_pack
```

`registration.json` must come from the real owner-authenticated authority:

```text
simplenote_cli AUTH_UID PRIVATE_PROFILE shared-editor OWNER_EMAIL registration-export registration.json
```

For the initial public test deployment, `-AcceptDefaultRegistrationParent`
explicitly selects the documented built-in Æther parent without owner credentials
or a manufactured export. Configured per-application deployment uses an authentic
export. Add `-LinuxBuildDirectory PATH` to stage the existing Linux CMake build's
`examples/shared_editor/linux/shared_editor`, `shared_editor_e1`, and
`examples/shared_editor/shared_editor_launcher` alongside Windows. The producer
publishes both clean-install images and their executable components.

The CLI accepts a protected password file (`--password-file PRIVATE_FILE` before
the positional arguments), `SIMPLENOTE_PASSWORD`, or its hidden TTY prompt.
The publisher forwards `-RegistrationPasswordFile PRIVATE_FILE` without reading
or printing its contents. Alternatively,
pass `-RegistrationExporter /path/to/simplenote_cli.exe -AuthorityProfile PROFILE
-AccountOwner EMAIL` to the publisher; it exports current metadata into a temporary
file and removes only that file afterward. No password or private key enters the
package. The typed supplied deployment carries the actual registration parent UID.

The server needs a compatible Linux x64 `shared_editor_pack`: upload it explicitly
with `-LinuxPublisherFile`, or install it beforehand and select `-ServerPublisher`.
The default runtime is `/opt/apptraverse-lifecycle/runtime` and the default store
is `/var/lib/apptraverse-lifecycle-store`. SSH uses batch authentication and an
already known host key; `-IdentityFile` chooses an existing key. The server account
needs the same noninteractive sudo permissions as the lifecycle publisher.

The script uploads only the selected binaries, logo assets and public deployment
metadata to its isolated staging directory. The native producer locks
`apps/app-shared-editor`, preserves immutable component files, writes native full
images and adjacent deltas, then atomically replaces `catalog.bin`. The running
provider reads the updated catalog without a restart. This is **SSH transport and
server-side native packaging**; it does not claim a native Æther publisher-upload
API. Editor clients use the existing native Æther component read protocol.

For a local packaged acceptance run, first create a store with the same producer:

```powershell
./build/shared-editor-network/examples/shared_editor/Debug/shared_editor_pack.exe --store artifacts/editor-acceptance --assets examples/shared_editor/assets --registration-config registration.json --through 2 --windows-x64-e0 build/shared-editor-network/examples/shared_editor/windows/Debug/shared_editor.exe --windows-x64-e0-helper build/shared-editor-network/examples/shared_editor/cache-e0/Debug/shared_editor_bitmap_cache.exe --windows-x64-e1 build/shared-editor-network/examples/shared_editor/windows/Debug/shared_editor_e1.exe --windows-x64-e1-helper build/shared-editor-network/examples/shared_editor/cache-e1/Debug/shared_editor_bitmap_cache.exe --windows-x64-launcher build/shared-editor-network/examples/shared_editor/Debug/shared_editor_launcher.exe
./tools/start_shared_editor.ps1 -Store artifacts/editor-acceptance -Installation artifacts/editor-installed -Profile artifacts/editor-user -Release 0
```

For a two-device smoke test, use different installation and profile directories
and pass `-AccountsService UID` to both launches. Start the guest with
`-Joiner` so it waits for an invitation after sign-in. The default launch
creates the host's own document. Add `-MailboxService UID` to
test delivery while the sender is stopped. Use a fresh email and a password of
at least ten characters with Register. For an existing email, use the password
already associated with that account. Register immediately signs in if successful.

Pass `-GooglePython PATH` with the path to a Python executable to enable the
desktop browser flow. The script uses the repository's
`services/shared_editor_accounts/google_login.py` by default. Set
`-GoogleHelper PATH` to use a different copy. The account authority must also
have the real desktop OAuth client ID provisioned for the application.
If Google requires a client secret for the Desktop client, pass its private
installed OAuth JSON to `-GoogleCredentials PATH`. The launcher's subprocesses
inherit the file path. Keep the JSON outside the repository and the release
store. The helper checks its client ID against the published ID.

Use a fresh installation/profile for the first launch. Reuse those exact paths
afterward to exercise persistent downloads, language selection, data activation,
E1 executable replacement and rollback through the actual launcher. The launcher
does not create pretend participants, automate UI assertions or delete USER/LOCAL.
For server downloads, add `-UseRemoteProvider` to the script to use the supplied
provider, or select an explicit `-Provider UID`. These modes seed the initial image
locally and retrieve subsequent catalogs/components through the remote provider.
