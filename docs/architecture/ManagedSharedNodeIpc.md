# Managed SharedNode IPC

Build the Linux sample and the public managed IPC adapter with CMake.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DAPPTRAVERSE_BUILD_MANAGED_SHARED_NODE=ON \
  -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DAPPTRAVERSE_BUILD_LINUX_GUI=OFF
cmake --build build --target shared_node_chat_managed
python3 tools/test_managed_shared_node.py build/shared_node_chat_managed
```

`apptraverse_managed_ipc` implements `IConnectionTransport` and its `IByteLink` byte delivery contract. `MakeIpcAdapters` supplies the transport and reports unknown presence. The model worker calls the byte receiver, retaining SharedSync journal, retransmit, and duplicate-handling semantics. The adapter buffers outgoing packets until the next host exchange that collects them. It requires no Æthernet SDK, registration profile, or secrets. A local or private host can implement the same protocol and substitute its own trusted routing.

`shared_node_chat_managed` restores its native combined USER and LOCAL checkpoint
directly from IPC bytes. Startup validates the checkpoint against the executable's
embedded supply and the host-provided UID. It creates the room when bootstrapped
with empty bytes. The worker serializes snapshots in memory in the same format
as a native profile. The host owns persistence and supplies the last committed
snapshot to each replacement.

The worker configures `APPTRAVERSE_SHARED_NODE_CHECKPOINT_INTERVAL_MS` before
starting its model. The default is `60000` (one minute). A value of `0` writes
after each new ordinary indexed Event. Positive values batch writes in milliseconds, up to
`INT64_MAX / 1000`. `disabled` retains the input snapshot as the recovery
baseline and leaves new ordinary Events without durable confirmations. Set
the policy on the managed host with `sharedNode.checkpointIntervalMs` in the
release manifest.

The example manifest sets `sharedNode.stateStorage` to `"ipc"`. In this mode
the Host Agent exposes the program and assets read-only and omits the writable
`/work` mount. `sharedNode.resources.diskBytes` limits the encoded bytes of
each native snapshot, up to the wire limit of 32 MiB. The controller applies
this check to restored state and to every new snapshot before publishing it.
The existing release/state compatibility checks and retained release snapshots
remain in the trusted controller.

The demo also selects `sharedNode.stateHistory: "user-local-tree"`. The host
sets `APPTRAVERSE_MANAGED_STATE_TREE=1` on IPC placements for that release.
The checkpoint payload carries two ordinary native archives, USER and LOCAL.
It starts with the tag `ATS\x01` and two unsigned 32-bit little-endian sizes
followed by the two archives. An empty payload still bootstraps a fresh replica.
The trusted host uses `managed_state_tree` to load and save the existing AppTraverse
tree. It writes paired deltas as ordinary files and records the committed node
ID with its queues. A replacement receives the restored pair in `I`. Hosts
using legacy releases continue to exchange their existing checkpoint format.

## Wire protocol v1

The host sends requests on stdin and reads replies on stdout. Diagnostics go to stderr. Every frame starts with a four-byte unsigned little-endian body size. The body starts with one ASCII type byte. The body limit is 40 MiB. Each UID occupies 36 bytes as a nonzero lowercase UUID with hyphens. The host obtains ingress source identity from its trusted communication layer and binds the worker's UID to its own runtime assignment.

| Request | Body after type | Reply |
| --- | --- | --- |
| `I` | Worker UID and up to 32 MiB of native checkpoint bytes. Empty bytes provision a new instance. | `R` after startup, forcing a checkpoint when writes are enabled. |
| `D` | Source UID and one opaque application packet of 1 byte to 1 MiB. | `C` after the model has serviced the packet. |
| `T` | Empty. Drives service and collects pending outgoing packets. | `C` |
| `Q` | Empty. Forces a final checkpoint when writes are enabled, then exits after commit. | `C` |
| `A` | Eight-byte unsigned little-endian exchange ordinal starting at 1. Sent by the host after committing each `R` or `C` in state IPC mode. | None |

The layout of `R` and `C` is unchanged. Each contains a four-byte
little-endian checkpoint size followed by the latest written native checkpoint.
`D` and `T` can return the same bytes as a preceding response when the next
batch is still in memory. The checkpoint size is zero when no snapshot was
supplied or created. A `C` can then carry up to 64 outgoing records, each
containing a destination UID, a four-byte little-endian packet size, and packet
bytes. The parser consumes records to the end of the body. The worker buffers
outgoing records during initialization until it sends the first `C`. An outgoing
frame carries only a destination, so its source is assigned by the trusted host.

Send `I` once, then keep at most one command outstanding. `C` can contain a
SharedSync fast ACK for an Event applied in memory. `Saved` covers only the
prefix in the worker's saved checkpoint. The host durably commits the checkpoint
and outgoing obligations under its current lease before the outgoing packets
become routable. When the Host Agent sets `APPTRAVERSE_MANAGED_STATE_IPC=1`,
the worker waits for the corresponding `A` before accepting another command
or finishing a stop. A rejected or over-limit snapshot gets no commit receipt.
Workers running under the legacy transport can use the original exchanges
without `A`. Retry ingress from the durable queue after an interrupted response. During
release verification, keep the candidate's `R` checkpoint staged and withhold
its outgoing packets until the release activation decision. Malformed input or
model checkpoint failure exits with an error and leaves the host's last
committed checkpoint available for recovery.

For a local demonstration, pass `--name Alice --join HOST_UID` or `--name Bob --join HOST_UID`. This runs a client over the same byte protocol, with the host connecting each client to the room UID. Add `--send 'Hello'` to submit a message once that invocation joins or restores its room. Client diagnostics report `CHAT_SENT` for a local commit and `CHAT_MESSAGE` with quoted author UID and text for published messages. Omit `--send` on a later invocation that only observes the restored chat. To demonstrate clients with disjoint online periods, save each client's checkpoint after `Q`, keep its packets buffered outside its worker, and provide the checkpoint again in `I` at its next launch.

## Managed room delivery

Managed chat retains the logical links between room members. The star deployment
routes client packets through the headless room's trusted gateway. A node records
an accepted text event and queues the original event for its other linked peers
in the same checkpoint. A fast receipt pauses retries. A durable receipt closes
delivery to its authenticated neighbor.
The room can forward the original author and event identity to a client that
restored an older local checkpoint. Other peers can relay a copy for receipt
only after the recipient has verified that event from its authenticated origin.
Default SharedSync deployments retain their existing direct-author checks.

The room can also rebuild missing delivery obligations for retained text events
in pre-relay checkpoints. The chat only opts in its immutable text events for
that recovery. The public IPC smoke test can use a pre-relay executable through
`--legacy-worker` to prepare the original room and client checkpoints. On restore,
it discards the old transport buffer and requires the room to deliver the reply.

## Publish the managed chat example

Build both versions in Linux x64 or WSL2 from the public checkout using the
configuration above. The example accepts a persistent room UID and separate
UIDs for Alice and Bob. Its portable profile runs as either the headless room
or a terminal client using the same IPC entry point.

~~~sh
cmake --build build --target shared_node_chat_managed shared_node_chat_managed_v2
python3 tools/test_managed_shared_node.py build/shared_node_chat_managed \
  --worker-v2 build/shared_node_chat_managed_v2
mkdir -p build/chat-release
cp examples/shared_node_chat/managed-release.json build/chat-release/manifest.json
cp build/shared_node_chat_managed build/chat-release/shared-node
python3 tools/publish_managed_shared_node.py \
  --endpoint "$APPTRAVERSE_PUBLISH_ENDPOINT" --app "$APPTRAVERSE_APP_ID" \
  --manifest build/chat-release/manifest.json
~~~

Use the publication token for your provisioned application in
`APPTRAVERSE_PUBLISH_TOKEN`. With a local CA, give the publisher's public CA
file to `--ca-certificate`. The sample manifest starts the room as an
always-on instance. Configure the host to allow both client UIDs and start
the trusted room gateway on the assigned Æthernet identity. The workers
continue to exchange packets over IPC. Run the server worker in gVisor using
the host's restore and ready protocol described above.

For the update, stage `build/shared_node_chat_managed_v2` as `shared-node` in a
new release and set its manifest release to `v2`. Both releases use native
state version 1. Start Alice on v1, send a message and shut down her client.
Start Bob separately, read Alice's message and send a reply. Promote the v2
release, then reopen Alice from her saved v1 client checkpoint. The old
client can read and write the room. A v2 client can send a reaction with
`--react-to 'exact earlier message text' --reaction like` and displays received
reactions as `CHAT_REACTION`.

To reproduce this for another application, keep its existing native checkpoint
serialization and replace its transport factory with `MakeIpcAdapters` at the
headless entry point. Package that Linux executable with its actual state
version, compatible versions and resource limits in the managed manifest.
Provision identities and the trusted Æthernet gateway independently of the
application executable.
