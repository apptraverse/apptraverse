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

## Managed Shared Node releases over Æthernet

Use the trusted discovery UID supplied by the deployment operator to find the
distribution endpoint. The UID is also the expected authenticated sender of the
lookup reply. Use the same account profile and selected distribution UID across
publish retries. If discovery lists several providers, pin the selected provider
with `--distribution-uid`.

```sh
"$CLI" distribution-discover "$DISCOVERY_UID" "$PROFILE" distribution
python3 tools/publish_managed_shared_node.py --discovery-uid "$DISCOVERY_UID" \
  --distribution-uid "$DISTRIBUTION_UID" --aether-cli "$CLI" \
  --profile "$PROFILE" --email "$ACCOUNT" --password-file "$PASSWORD_FILE" \
  --app "$APP" --manifest release.json --artifacts ./release-files
```

The managed publisher uses the schema-2 release manifest and artifact inventory
accepted by the HTTPS endpoint. The immutable envelope carries a bounded manifest
and the exact artifacts in manifest order. If the deployment requires a beta
payment check, prepare that envelope and its digest, obtain a corresponding check,
then pass `--envelope release.atp --beta-check CHECK_ID` in place of the manifest
and artifacts options. [Managed Chat release example](../../examples/managed_chat_starter).

```sh
python3 tools/publish_managed_shared_node.py --app "$APP" \
  --manifest release.json --artifacts ./release-files --prepare-envelope release.atp
```

The public CLI prints `{application, release}` after the authority returns a durable
publication receipt. A retry resumes at the last durably accepted byte. The authority
requires sign-in with a workspace owner or developer account and binds the upload
and any payment check to the authenticated Æthernet sender UID.

| Command | Request fields after app ID and session | Success fields |
| --- | --- | --- |
| 45 Managed Begin | Release ID, descriptor blob containing size, SHA-256 and optional check ID | File count `1`, durable offset |
| 46 Managed Chunk | Release ID, `publication.atp`, offset, bytes | Next offset |
| 47 Managed Commit | Release ID | Application ID, release ID |
| 48 Discovery | Service kind or empty string, using the discovery UID and a standalone credential-free request | Directory schema `1`, count, service-kind/UID pairs |

The managed transport supports a 512 MiB envelope and reuses the 48 KiB native
chunk limit. The discovery response includes all advertised UIDs for the requested
kind, with at most 16 service entries per directory.

## Create and deploy an always-on application

An account enrolled for app creation can sign in to `console` on the
distribution authority and create an application. Discover hosting separately
through the trusted directory, then use the same account and app for both
commands. Use an owner or developer account to deploy. An app viewer can
inspect deployments.

```sh
"$CLI" --password-file "$PASSWORD_FILE" "$DISTRIBUTION_UID" "$PROFILE" console "$ACCOUNT" create "$APP"
"$CLI" distribution-discover "$DISCOVERY_UID" "$PROFILE" hosting
"$CLI" --password-file "$PASSWORD_FILE" "$HOSTING_UID" "$PROFILE" "$APP" "$ACCOUNT" \
  hosting-deploy room-v1 "$RELEASE" 2 site "$ALICE_UID" "$BOB_UID"
"$CLI" --password-file "$PASSWORD_FILE" "$HOSTING_UID" "$PROFILE" "$APP" "$ACCOUNT" \
  hosting-status room-v1
```

Publish a release manifest with `sharedNode.alwaysOn: true` before deploying.
A deployment request uses an app-scoped ID and returns its current status.
Repeat the same request to continue an existing deployment. The status object
has the deployment `phase` and `replicas`, each with its own `phase`, `uid`,
`site` and `release`. Wait for `ready` on the deployment and `running` on its
replicas before using their UIDs.

| Command | Request fields after app ID and session | Success payload |
| --- | --- | --- |
| 51 Hosting Deploy | Count of following strings, then deployment ID, release ID, replica count, spread, and peer UIDs | Deployment status JSON string |
| 52 Hosting Status | Deployment ID | Deployment status JSON string |
