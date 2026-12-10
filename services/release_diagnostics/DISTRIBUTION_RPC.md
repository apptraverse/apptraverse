The standalone authority service can publish an already packed native distribution
store over its existing authenticated Æther transport. This does not rebuild an
editor, alter an executable, or replace the existing SSH bootstrap publisher.
No application checksums or file signatures are part of this protocol.

The service operator opts in through a protected, explicit per-app allowlist:

```ini
SIMPLENOTE_DISTRIBUTION_APPS_FILE=/etc/simplenote-service/distribution-apps.conf
```

Each non-comment line binds the exact native authority app, its original verified
workspace creator and one existing absolute app directory. Example (replace the
email with the actual workspace creator; it is not an invitation or credential):

```text
shared-editor=owner@example.org|/var/lib/apptraverse-lifecycle-store/apps/app-shared-editor
another-app=publisher@example.org|/srv/distribution/apps/app-another-app
```

The file must be a regular absolute file owned by root or the service Unix user,
without group/other write permission. For deployment install it root-owned,
mode0640, group `simplenote-service`. Directories must already exist, have the exact
`app-<app>` basename, resolve without symlinks and not overlap. The service creates
no global store/app root. An unlisted workspace has no distribution access even
when its account role is owner. The service independently verifies the native
immutable `audit/workspace-created` record's creator before dispatch. Creating a
workspace with a colliding name, or granting the expected account a mutable owner
role afterward, cannot claim an existing distribution directory. Historical
workspaces without this creation record are denied explicitly; this slice does
not invent or repair provenance records.

Keep the existing private account-service state, SDK profile, bootstrap owner and
endpoint. Current deployment uses Unix users `simplenote-service` and
`apptraverse-lifecycle`. Grant the former write access only to each provisioned
app directory. Do not grant it write access to the global lifecycle root. One
operator-managed group per app is sufficient; both services join that group and
the app root is setgid. Example operator commands for an already approved app
(no recursive ownership or permission changes):

```sh
APP_ROOT=/var/lib/apptraverse-lifecycle-store/apps/app-shared-editor
GROUP=apptraverse-dist-shared-editor
getent group "$GROUP" >/dev/null || groupadd --system "$GROUP"
usermod -a -G "$GROUP" simplenote-service
usermod -a -G "$GROUP" apptraverse-lifecycle
chgrp "$GROUP" "$APP_ROOT"
chmod 2770 "$APP_ROOT"
install -o root -g simplenote-service -m 0640 vetted-distribution-apps.conf /etc/simplenote-service/distribution-apps.conf
```

Reload group membership through the operator's normal service restart. In the
account-service systemd sandbox add only the exact app roots to `ReadWritePaths`,
and the allowlist to `ReadOnlyPaths`; preserve its existing private state paths.
Keep the lifecycle provider's store read-only in its sandbox. Public output files
receive group read permission and their directories group traversal inside this
app only. Staging/account metadata retains mode0600; use service UMask0077. The
selected catalog's permissions are prepared before its atomic rename, so the
separate provider UID can read the new catalog immediately. Named default ACLs
are also compatible with this explicit public-file mask preparation.

The global-root `SIMPLENOTE_DISTRIBUTION_STORE` setting from the initial local
prototype is not supported. Without an explicit allowlist, all new operations
are disabled. These instructions are staging guidance; this source change does
not alter cloud users, groups, directories or services.

Build the standalone source bundle using its documented AppTraverse source option,
then build `simplenote_service`, `simplenote_cli` and
`simplenote_distribution_test`. No editor/GUI target is required. For the existing
operator tree:

```sh
cmake --build ~/shared-editor-console-build --target simplenote_service simplenote_cli simplenote_distribution_test -j2
~/shared-editor-console-build/native/simplenote_distribution_test
```

Use a real account with `owner` or `developer` access to the selected app. Passwords
use the CLI's existing private file, stdin, hidden terminal prompt or compatible
`SIMPLENOTE_PASSWORD` input. They are never command arguments. Example operations
after the operator deploys this service version:

```sh
CLI=./simplenote_cli
AUTHORITY=961699f8-680d-4fa0-88fc-9e7ddff7e2ac
PROFILE="$HOME/.local/state/editor-publisher"
APP=shared-editor
OWNER=owner@example.org

# Prepared directory contains catalog.bin, images/ and optional fixtures/.
# Supply the actual output of the existing packer; no archive/checksum argument.
"$CLI" --password-file /private/password "$AUTHORITY" "$PROFILE" "$APP" "$OWNER" distribution-publish r2-complete /staged/apps/app-shared-editor
"$CLI" --password-file /private/password "$AUTHORITY" "$PROFILE" "$APP" "$OWNER" distribution-manifest stable /private/active-catalog.bin
"$CLI" --password-file /private/password "$AUTHORITY" "$PROFILE" "$APP" "$OWNER" distribution-select beta none r2-complete

# Replace r1-complete with the exact ID reported by distribution-manifest.
# `none` explicitly acknowledges an empty or pre-RPC/SSH channel.
"$CLI" --password-file /private/password "$AUTHORITY" "$PROFILE" "$APP" "$OWNER" distribution-select stable r1-complete r2-complete
"$CLI" --password-file /private/password "$AUTHORITY" "$PROFILE" "$APP" "$OWNER" distribution-rollback stable r2-complete r1-complete
```

`distribution-publish` resumes the same publication ID, sender endpoint and
descriptor after interruption. Each acknowledged offset has been flushed to disk.
Commit preflights all lengths, native catalog references, old release/platform
inventory and byte-for-byte immutable-file collisions before writing final files.
It writes the immutable publication manifest last. It does not select a channel.
Retain the same CLI profile when resuming; it identifies the uploading endpoint.
Publication IDs are operator-selected identifiers, not credentials. `none` is reserved for an empty/unmanaged selection.

`distribution-select` and `distribution-rollback` perform the same compare-and-set
operation with an explicit expected current publication ID. A stale selection is
rejected. An immutable selection record is persisted before the one atomic native
catalog replacement; recovery identifies the selected ID from the catalog that
actually reached disk. A channel manifest includes historical releases,
components and reverse deltas, while its platform availability comes from the
selected snapshot. Thus a newer installed client can resolve the old target after
rollback. The original immutable files and publication snapshots remain intact.

The stable channel is the existing app-store `catalog.bin`, immediately readable
by the unchanged lifecycle provider (`kDeliveryProtocol=2`, Resolve/Preview/Chunk).
Beta has its own native manifest at `channels/beta/catalog.bin` and can be inspected
through this authenticated CLI. Existing editor clients still request stable;
this slice does not add a beta channel selector to their UI or wire requests.

All operations require a source-UID/app-bound native session. Mutations require
the current per-app owner/developer role; viewers can inspect only their own app's
manifest. The historical synthetic `test` identity is rejected. Traversal,
absolute paths, symlink traversal and writes outside catalog.bin/images/fixtures
are rejected. The existing per-app `publisher.lock` serializes RPC commits and
the existing native packer. Staging is private to app + sender UID + account. App ownership alone does not grant provisioning.

Bounds: 512 files, 256 MiB per file, 2 GiB per descriptor, 48 KiB descriptor/catalog
and chunks, 128 native releases, 1,024 immutable publications and 4,096 selection
records per app. Completed and interrupted staging is retained; this slice does
not implement garbage collection. Empty files and symlinked source trees are not
accepted. The input must be the already prepared app directory, rather than the
distribution root or a directory with unrelated private files.

Protocol additions in the existing `note::protocol` frame:

| Command | Request after app + session token | Success payload |
| --- | --- | --- |
| 40 Begin | publication, descriptor blob (schema1, count, path/size pairs) | count, durable offsets |
| 41 Chunk | publication, path, offset, blob | next offset |
| 42 Commit | publication | publication |
| 43 Select | channel, expected publication (empty for unmanaged/empty), next publication | selected publication |
| 44 Manifest | channel | selected publication, native catalog blob |

Executed locally: `simplenote_distribution_test` PASS with a 98-KiB fixture,
duplicate 48-KiB receipt, durable partial offset and process-local service reopen;
real native `Serve` resolves R1→R0 and reads its original 64-KiB component blocks.
The fixture also covers two separately provisioned apps, an unlisted existing
UpdateLab store, wrong immutable creator despite an added owner role, protected
config/path/symlink failures, stale channel CAS, immutable byte collisions and
role revocation. `test_distribution_permissions.py` PASS drops to a second real
Unix UID in the isolated fixture: public catalog/components are readable, while
bootstrap/config/staging metadata are denied. It changes traversal only on the
three checked `/tmp/distribution-test-*` fixture ancestors, never on a deployment.

Execution evidence is limited to the native local production-handler test and
the unchanged provider implementation linked into that test. Deployment and a
real cloud CLI-to-service publication remain operator acceptance steps; no cloud
publication is performed by this source change.
