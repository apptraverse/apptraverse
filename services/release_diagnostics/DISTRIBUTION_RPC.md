# Distribution publication RPC

An authenticated publisher can send a prepared native distribution store over
Æther. Build `simplenote_cli` using the [public backend build instructions](backend/README.md).
Obtain the authority UID, application ID and account role from the service
operator. Use an owner or developer account for mutations. Supply credentials
through the CLI's private password file, stdin or hidden terminal prompt.

```sh
"$CLI" --password-file "$PASSWORD_FILE" "$AUTHORITY" "$PROFILE" "$APP" "$ACCOUNT" distribution-publish r2-complete /staged/apps/app-example
"$CLI" --password-file "$PASSWORD_FILE" "$AUTHORITY" "$PROFILE" "$APP" "$ACCOUNT" distribution-manifest stable active-catalog.bin
"$CLI" --password-file "$PASSWORD_FILE" "$AUTHORITY" "$PROFILE" "$APP" "$ACCOUNT" distribution-select beta none r2-complete
"$CLI" --password-file "$PASSWORD_FILE" "$AUTHORITY" "$PROFILE" "$APP" "$ACCOUNT" distribution-select stable r1-complete r2-complete
"$CLI" --password-file "$PASSWORD_FILE" "$AUTHORITY" "$PROFILE" "$APP" "$ACCOUNT" distribution-rollback stable r2-complete r1-complete
```

The prepared app directory contains `catalog.bin`, `images/` and optional
`fixtures/`. Use the same publication ID and CLI profile to resume a transfer.
Publishing stages a release. Selecting a publication changes the channel.
For selection and rollback, pass the publication ID last observed for that
channel. Pass `none` for an empty or unmanaged channel. Standard update clients
use stable. Authorized accounts can inspect the beta manifest with this CLI.

Commands use the existing [native protocol](backend/native/protocol.h). After the
app ID and session token, the request fields and successful replies are:

| Command | Request | Success payload |
| --- | --- | --- |
| 40 Begin | publication, descriptor blob (schema 1, count, path/size pairs) | count, durable offsets |
| 41 Chunk | publication, path, offset, blob | next offset |
| 42 Commit | publication | publication |
| 43 Select | channel, expected publication (empty for unmanaged or empty), next publication | selected publication |
| 44 Manifest | channel | selected publication, native catalog blob |

The descriptor carries relative paths and byte lengths. The supported limits
are 512 files, 256 MiB per file, 2 GiB in total and 48 KiB per descriptor,
catalog or chunk. Mutations require owner or developer access. Viewers can
inspect a manifest for their own application.