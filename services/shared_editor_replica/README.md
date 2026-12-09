# User-owned always-on replica

`shared_editor_headless` uses the same native Document, account access rules,
SharedSync and private replica storage as the GUI. It is independent of the
addressed mailbox service. Give this replica its own SDK profile and store;
its native endpoint becomes an ordinary admitted document participant.

Build/install the native executable with the editor and Æther options enabled.
First run it interactively with a private profile, the account service UID and
an account email. Supply the password through the protected prompt or the
temporary `APPTRAVERSE_EDITOR_PASSWORD` environment variable supported by the
CLI, then unset it. Sign in, create a document or join an account-specific
invitation, and checkpoint. Do not put passwords in command arguments, logs,
the systemd unit or its environment file. The endpoint-bound account session
is stored only inside this replica's private native state.

Copy [`replica.env.example`](replica.env.example) to
`~/.config/apptraverse-editor/replica.env`, replace its values with absolute
paths and the actual service UIDs, and restrict it to the owning user. Install
[`apptraverse-editor-replica.service`](apptraverse-editor-replica.service) into
`~/.config/systemd/user/`, then run:

```sh
systemctl --user daemon-reload
systemctl --user enable --now apptraverse-editor-replica.service
journalctl --user -u apptraverse-editor-replica.service -f
```

If it should continue after logout, the machine administrator can enable
lingering for that user. The unit restarts on failure and stops through SIGTERM.
It resumes the native document and outstanding packets; it does not create a
new document on each restart. A restored owned document opens locally before
SDK readiness. Sharing and participant admission still use account authority.

On Windows, run:

```powershell
& .\shared_editor_headless.exe --profile C:\EditorReplica\profile --replica-store C:\EditorReplica\state --accounts ACCOUNT_SERVICE_UID --mailbox MAILBOX_SERVICE_UID --serve
```

A Task Scheduler logon/startup task under the owning user can run this command
and restart it on failure. This is a native console process, not an SCM service.
Do not reuse the GUI's profile or store: both are exclusively locked across
processes. To use a GUI with the same document, create a separate profile and
admit its endpoint through the regular account invitation flow.

The private replica contains identity-bound account state and local delivery
records. It is not a portable USER export. CLI `load`/`save` handle UTF-8 text;
they do not copy SDK identity, account sessions or a native profile to another
device. `export-user DIRECTORY` writes a separate native portable `user.bin`
containing the document and shared authorship metadata. `import-user DIRECTORY`
merges retained Events into the same open document, keeping this destination's
account, endpoint, pending local edits and ACK state. Import rejects unrelated
documents or incompatible compacted historical bases. A fresh endpoint must
still use account/host admission; importing USER never clones SDK identity or
silently replaces a live native replica with a snapshot.
