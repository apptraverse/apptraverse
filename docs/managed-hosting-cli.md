# Managed Hosting over Æther

Managed Hosting accepts AppTraverse Linux x64 workers built against the
[Managed SharedNode IPC SDK](architecture/ManagedSharedNodeIpc.md).
The host starts each replica with its own UID and checkpoint. Keep the worker
compatible with the state versions it declares and use the IPC commit receipt
before treating a worker response as durable.

## Package and CLI

Build the Linux client gateway:

```sh
cmake -S . -B build-hosting -DCMAKE_BUILD_TYPE=Debug -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DAPPTRAVERSE_BUILD_AETHER_LINK=ON -DAPPTRAVERSE_BUILD_MANAGED_HOSTING=ON
cmake --build build-hosting --target apptraverse_hosting_aether
```

Use a schema 2 managed manifest with `sharedNode.stateStorage: "ipc"` and
`sharedNode.alwaysOn: true`. Place the referenced executable and assets next to
the manifest. The existing package tool can write the envelope locally:

```sh
python3 tools/publish_managed_shared_node.py --app "$APP" --manifest manifest.json --prepare-envelope worker.pkg
```

The operator supplies the registration parent and Hosting service UID and
grants the Æther client UID access to an application. Each client and service
uses a separate private profile. Copy the `version` and `deployment` fields
from the JSON responses as needed. Run one gateway or CLI at a time on each
profile.

## Workspaces and roles

An eligible Æther UID creates an application workspace with
`hosting workspace-create`. The service assigns ownership to the authenticated
connection. The application name is unique on that Hosting service. A creator
cannot claim another UID's workspace or a previously configured application.

```sh
hosting workspace-create
hosting workspace-grant "$SUBJECT_UID" uploader
hosting workspace-grant "$OPERATOR_UID" operator
hosting workspace-grant "$READER_UID" viewer
hosting workspace-status
hosting workspace-revoke "$SUBJECT_UID"
```

Each UID has one role per workspace. Grant replaces a prior role. Owners can
upload, manage deployments, inspect status, grant and revoke roles. Uploaders
can upload and read status. Operators can deploy, scale, stop, restart and
read status. Viewers can only read status. A revoked UID immediately loses
access, including to retries of earlier mutations. Revoking a grant does not
change the desired state of a running deployment.

For a single Linux x64 ELF implementing the Managed SharedNode IPC v1 ABI:

```sh
hosting upload-binary ./worker
hosting deploy "$VERSION" --instances 1
hosting status "$DEPLOYMENT"
```

The CLI wraps the binary in a schema 2 envelope locally, with always-on IPC,
state version 1, 500 CPU millis, 128 MiB memory, 1 MiB checkpoint limit and
64 PIDs. The existing package upload allows custom manifests and resources.
Both commands use the same direct upload protocol and return `version`.

```sh
hosting() {
  python3 tools/managed_hosting/hosting.py --gateway build-hosting/apptraverse_hosting_aether --profile "$CLIENT_PROFILE" --root-uid "$ROOT_UID" --service-uid "$HOSTING_UID" --app "$APP" "$@"
}
hosting identity
hosting upload worker.pkg
hosting deploy "$VERSION" --instances 2
hosting status "$DEPLOYMENT"
hosting scale "$DEPLOYMENT" --instances 3
hosting stop "$DEPLOYMENT"
hosting restart "$DEPLOYMENT"
```

To deploy a published worker, supply its immutable managed release ID and the
Æther UID of the Distribution endpoint that serves worker packages:

```sh
hosting deploy "$DISTRIBUTION_VERSION" --instances 2 --distribution-uid "$DISTRIBUTION_UID"
```

Hosting retrieves the package using its own service profile. The deployment
reports `fetching` during retrieval. After a failed fetch, status reports
`degraded` and `fetch_error`. Use `restart` to retry.

An application grant covers all the application's deployments. Exit 3 is a
service refusal. For a transport failure after a lifecycle mutation, retry
with the same arguments and the same `--request-id` before the subcommand.
The CLI prints the request ID on transport or reply failure. An interrupted
upload resumes with the same file by reissuing `upload`.

## External API

Send an AppTraverse Æther byte-link message to the configured Hosting service
UID through the direct cloud relay transport. A message starts with a
32-character lowercase hexadecimal request ID and continues with a UTF-8 JSON
object. The complete request can be up to 768 KiB. Replies use the same request
ID followed by JSON. A client verifies the replying peer UID and request ID.
The service obtains the caller UID from the authenticated peer. Every request
has `op` and `app` fields. App IDs start with a lowercase letter and have up
to 48 lowercase letters, digits or hyphens.

| `op` | Additional request fields | Success fields |
| --- | --- | --- |
| `workspace-create` | None | `app`, `owner`, `role` |
| `workspace-status` | None | `app`, `owner`, `role`, plus `grants` for the owner |
| `workspace-grant` | `subject` UID, `role` | `app`, `subject`, `role` |
| `workspace-revoke` | `subject` UID | `app`, `subject`, `role: null` |
| `upload-chunk` | `sha256` as lowercase hex, package `size`, zero-based `offset`, Base64 `data` | Next durable `offset` |
| `upload-finish` | `sha256`, package `size` | `version` |
| `deploy` | `version`, integer `instances` | `deployment`, `desired`, `generation` |
| `deploy-from-distribution` | Distribution release ID in `version`, `distribution_uid`, integer `instances` | `deployment`, `desired`, `generation` |
| `status` | `deployment` | `deployment`, `version`, `desired`, `running`, `generation`, `state`, `runtime_seconds` |
| `scale` | `deployment`, integer `instances` | `deployment`, `desired`, `generation` |
| `stop` | `deployment` | `deployment`, `desired`, `generation` |
| `restart` | `deployment` | `deployment`, `desired`, `generation` |

Uploads are limited to 128 MiB per package and 512 KiB per chunk. The package
begins with a four-byte little-endian JSON manifest length, then the manifest
and the artifacts in manifest order. An upload for the same caller,
application, digest and size can repeat already accepted bytes. A new digest
from offset zero replaces an incomplete upload for that caller and app.
The SDK can advance to the durable offset returned by the service. Verify
the entire package with `upload-finish` before deploying it. The CLI sends
16 KiB blocks and resumes a partial transfer when the same upload is retried.

The deployment ID is distinct from the version ID. The instance count is
1–16, subject to the Hosting capacity. Mutation success records the desired
state. Poll status for `starting`, `running`, `degraded`, `stopping` or `stopped`.
Stop retains checkpoints. Restart uses the last nonzero target, advances the
generation and restores each slot from its committed checkpoint. The service
reports `runtime_seconds` for the verified application's deployment, including
the latest live samples. For a single slot, `usage.received` and `usage.sent`
are worker traffic totals in bytes. A fresh running sample adds `usage.seconds`
for the current sandbox, `usage.cpu` as a percentage of one CPU and
`usage.memory_bytes` when available. Missing measurements are omitted.
For deployments sourced from Distribution, status includes `distribution_uid`
and `distribution_version`. The local content-addressed `version` is filled
after verification and installation.

An error reply contains an `error` string. `forbidden` indicates a missing
application grant and `not_found` indicates an inaccessible version or
deployment. `request_id_conflict` means a different lifecycle mutation already
used the ID for that authenticated UID. A matching replay within 24 hours
returns the original mutation result. `controller_unavailable` indicates a temporary service
failure. The cluster operator configures capacity, sandbox limits, and grants
through the private controller.

## Panel API

The server-side `tools/managed_hosting/panel_api.py` adapter accepts a UID
resolved by the panel from its authenticated session. It selects the matching
private profile from trusted server configuration and verifies that profile's
UID before calling the CLI. The browser provides no profile, service address,
or caller UID. The panel must verify the session, organization and permitted
profile before invoking the adapter. Use POST with `/api/hosting/<op>?app=...`
and these additional parameters:

| Operation | Query fields or body |
| --- | --- |
| `workspace-create`, `workspace-status` | No extra fields |
| `workspace-grant`, `workspace-revoke` | `subject`, plus `role` for grant |
| `upload-binary`, `upload` | Raw binary or existing envelope in the body |
| `deploy` | `version`, `instances` |
| `status`, `restart`, `stop`, `scale` | `deployment`, plus `instances` for scale |

Successful requests return the CLI JSON response. HTTP 403 denotes an
authorization refusal, 400 malformed input or a rejected operation, and 502
an unavailable gateway. The panel's authenticated router can strip its
external prefix before forwarding the request.
