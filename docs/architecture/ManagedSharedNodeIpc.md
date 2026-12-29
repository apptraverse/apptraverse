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

The host keeps one active checkpoint file per managed instance. A new image
is written and synchronized separately before the host atomically publishes
it as the active checkpoint. The previous image remains usable until that
commit succeeds. Branching USER/LOCAL snapshot history remains a local
application feature.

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
The trusted controller checks that the selected release can read the state
version of the active checkpoint before starting it.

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

## Multiple Æther identities in one worker

Use `managed::IpcMultiplexer` instead of the single-channel helpers on a
trusted host with multiplexing enabled and IPC checkpoint storage. Read the
same initial `I` using `mux.Read`. The empty key identifies the service.
Open every stable room UUID from the restored checkpoint using `mux.Open`
and declare its members and explicit inbox rules using `mux.SetRoom`. The model keeps the
room key and its business state. Only the host binds a key to a local UID.

After each `mux.Read`, a nonempty `mux.Endpoint(key)` allows creating the
room's `mux.Adapters(key)`. A change in membership or rights makes `SetRoom` return
false until the host confirms the exact revision. `Status` distinguishes pending
assignment or permissions from denied membership. For a `D`, submit its
packet to `mux.Open(command.channel)` and service that transport. The SDK
collects each channel's outgoing packets independently. Use
`mux.WriteCheckpoint` followed by `ReadCommit` for every exchange.

The multiplex protocol uses the same frame sizes and commit receipts as v1:

- The worker replies with `M` instead of `R` at startup and `N` instead of
  `C` thereafter. Following the checkpoint, a byte counts the rooms. Each
  record contains the 36-byte room key, a byte counting peers and their UIDs.
  A byte counts inbox receivers. Each receiver UID is followed by a byte
  counting the allowed sender UIDs and the sender list. An empty sender list
  revokes explicit grants. The service has implicit parent rights.
  A one-byte account request flag precedes an optional service peer, four-byte
  code length and code. Each outgoing record has the room key before its
  destination, size and bytes. The all-ASCII-zero key denotes the service.
  A route of 36 exclamation marks carries an Æther command. The destination
  field identifies the actor bound by the host. Its payload is ASCII
  `id method target source limit`, with a dash for an unused source.
- The host wraps each subsequent request in `B`. A byte counts room records,
  each containing the key, the bound UID (all ASCII zeroes while unassigned)
  and the permission result `P`, `R` or `D`. A byte indicates whether an
  account result follows as a two-byte profile length and ASCII value. The
  final field is `T`, `Q`, or `D` followed by the destination channel key,
  authenticated source UID and bytes.
- An `E` delivery carries the actor UID and `id name result` as UTF-8.
  The ID matches `mux.Request`. ID zero denotes a notification, such as
  `0 child UID`. The worker must keep IDs unique while requests are pending.
  The host records commands with the checkpoint and atomically enqueues a
  response when it consumes a command. Network timeouts are explicit results.
  A write may have succeeded before a timeout. Read back the state before
  issuing a new mutation.
- The limits are 64 rooms, 64 peers per room, 4096 bytes per account code
  and 256 bytes per profile. The optional account exchange starts on a service
  delivery and is polled once more with the same arguments after the next
  host command. An empty profile signals rejection.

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

For a room with two active silent nodes, use distinct hosted UIDs and separate
checkpoints. Configure the founding worker with
`APPTRAVERSE_APP_CHAT_REPLICA_UID` and the second worker with
`APPTRAVERSE_APP_CHAT_JOIN_UID` set to the founding UID. Clients first join
through the founding UID and learn the second from the authenticated room
state, including when that worker is still stopped. SharedSync exchanges
events between the two room members and preserves their original identities.
The saved receipt of each node describes its own durable snapshot prefix.
Host placement may put those UIDs on separate sites without sharing their
storage. Clients that already joined keep their room identities across an
outage and can communicate through the remaining replica.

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
  --discovery-uid "$APPTRAVERSE_DISCOVERY_UID" --app "$APPTRAVERSE_APP_ID" \
  --profile .profiles/publisher --email "$PUBLISHER_EMAIL" \
  --password-file "$PUBLISHER_PASSWORD_FILE" --manifest build/chat-release/manifest.json
~~~

Pin `--distribution-uid` throughout a publication when discovery advertises
several writers. When the provisioned service uses beta credits, prepare
the exact envelope first, obtain a check for that envelope and pass
`--envelope` and `--beta-check`. An existing HTTPS stand can use
`--endpoint` with `APPTRAVERSE_PUBLISH_TOKEN` and its public CA.

Publishing creates an immutable release. The hosting provider separately
installs the release, provisions the gateway UIDs and configures allowed
peers and resource limits. The sample manifest starts the worker as always-on.
For wake-on-message, set `sharedNode.alwaysOn` to false and route ingress
through the trusted gateway or hosting wake interface. Run the worker under
gVisor using the restore and ready protocol above.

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
