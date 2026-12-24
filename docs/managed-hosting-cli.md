# Managed Hosting over Æther

Managed Hosting accepts AppTraverse Linux x64 workers built against the
[Managed SharedNode IPC SDK](architecture/ManagedSharedNodeIpc.md).
The host starts each replica with its own UID and checkpoint. Keep the worker
compatible with the state versions it declares and use the IPC commit receipt
before treating a worker response as durable.

## Package and CLI

Build the Linux gateway:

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
the entire package with `upload-finish` before deploying it.

The deployment ID is distinct from the version ID. The instance count is
1–16, subject to the Hosting capacity. Mutation success records the desired
state. Poll status for `starting`, `running`, `degraded`, `stopping` or `stopped`.
Stop retains checkpoints. Restart uses the last nonzero target, advances the
generation and restores each slot from its committed checkpoint. The service
reports completed sandbox runtime for the deployment under the verified app.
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
