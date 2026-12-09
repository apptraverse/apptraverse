# Editor mailbox service

Build the opt-in Debug native target `shared_editor_mailbox_headless` with
`APPTRAVERSE_BUILD_SHARED_EDITOR=ON` and `APPTRAVERSE_BUILD_AETHER_LINK=ON`.
Install the executable and its required runtime libraries under
`/opt/apptraverse`. Install
[`apptraverse-editor-mailbox.service`](apptraverse-editor-mailbox.service) as
`/etc/systemd/system/apptraverse-editor-mailbox.service`, then run:

```sh
sudo systemctl daemon-reload
sudo systemctl enable --now apptraverse-editor-mailbox.service
sudo journalctl -u apptraverse-editor-mailbox.service -f
```

The first successful native Æther registration publishes its service UID as a
JSON line. Configure clients with `--mailbox UID`. The system unit preserves
registration identity in `/var/lib/apptraverse-editor-mailbox/profile` and the
native addressed queue in `/var/lib/apptraverse-editor-mailbox/queue`. It runs
under a systemd-managed private account, restarts on failure, and handles
SIGTERM through the CLI's normal stop path. The store takes a cross-process
exclusive lock before reading or writing; another owner fails explicitly.
The supervised readiness deadline is 180 seconds, allowing the SDK's full
registration attempt. A failed attempt restarts after 30 seconds with the same
private SDK identity and durable queue.

`stored` means the service saved the addressed frame. `delivered` means the
recipient accepted it through SharedSync and persisted before returning its
receipt. The sender keeps its native pending Event until the normal recipient
ACK. The service retains delivered identities and frozen payloads so a lost
reply followed by a retry cannot create another queue entry. Counts describe
frames; they do not assert that a person read the text.

The queue is scoped to the configured AppId, native document identity, host's
authorized member roster, original sender, recipient, packet kind and packet
identity. Host roster updates may add members; they cannot replace the host or
silently remove previous members. New participant admission still requires the
document host and account authority. A fresh empty replica also needs a valid
host snapshot; a mailbox does not overwrite a durable replica with a snapshot.
Mobile clients retrieve queued data when their native session runs again.
Background push/wake and recovery of a lost private SDK identity are separate
acceptance boundaries.

On Windows, run the same native service from a private directory:

```powershell
& .\shared_editor_mailbox_headless.exe --profile C:\EditorMailbox\profile --store C:\EditorMailbox\queue
```

For supervision, use a Windows Task Scheduler startup task under a dedicated
user, select restart on failure, and pass the same two absolute private paths.
The CLI is a console process, not a Windows Service Control Manager service.
Do not launch a GUI or another mailbox process against either private path.

The unit and instructions are reproducible deployment templates. Deployment
and live Æther acceptance must be recorded separately from native memory tests.
