# Managed SharedNode IPC

Build the Linux sample and the public managed IPC adapter with CMake.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DAPPTRAVERSE_BUILD_MANAGED_SHARED_NODE=ON \
  -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DAPPTRAVERSE_BUILD_LINUX_GUI=OFF
cmake --build build --target shared_node_chat_managed
python3 tools/test_managed_shared_node.py build/shared_node_chat_managed
```

`apptraverse_managed_ipc` implements `IConnectionTransport` and its `IByteLink` byte delivery contract. `MakeIpcAdapters` supplies the transport and reports unknown presence. The model worker calls the byte receiver, retaining SharedSync journal, retransmit, and duplicate-handling semantics. The adapter buffers outgoing packets until the host requests a checkpoint. It requires no Æthernet SDK, registration profile, or secrets. A local or private host can implement the same protocol and substitute its own trusted routing.

`shared_node_chat_managed` hosts the existing headless chat in a portable replica profile. Give each launch a fresh writable `APPTRAVERSE_MANAGED_WORK` directory, which defaults to `/work`. The worker restores the native combined USER and LOCAL checkpoint including SharedSync delivery metadata, or creates the room when bootstrapped with empty bytes. Startup validates the checkpoint against the executable's embedded supply and the host-provided UID. The owner must retain the checkpoint outside this directory and restore it to a new launch as needed.

## Wire protocol v1

The host sends requests on stdin and reads replies on stdout. Diagnostics go to stderr. Every frame starts with a four-byte unsigned little-endian body size. The body starts with one ASCII type byte. The body limit is 40 MiB. Each UID occupies 36 bytes as a nonzero lowercase UUID with hyphens. The host obtains ingress source identity from its trusted communication layer and binds the worker's UID to its own runtime assignment.

| Request | Body after type | Reply |
| --- | --- | --- |
| `I` | Worker UID and up to 32 MiB of native checkpoint bytes. Empty bytes provision a new instance. | `R` after the model has opened its checkpoint. |
| `D` | Source UID and one opaque application packet of 1 byte to 1 MiB. | `C` after the model has serviced the packet and checkpointed. |
| `T` | Empty. Drives service and collects pending outgoing packets. | `C` |
| `Q` | Empty. Performs a final checkpoint and exits. | `C` |

Each `R` or `C` contains a four-byte little-endian checkpoint size followed by the opaque native checkpoint. A `C` can then carry up to 64 outgoing records, each containing a destination UID, a four-byte little-endian packet size, and packet bytes. The parser consumes records to the end of the body. The worker buffers outgoing records during initialization until it sends the first `C`. An outgoing frame carries only a destination, so its source is always assigned by the trusted host.

Send `I` once, then keep at most one command outstanding. The host durably commits each accepted checkpoint and its outgoing obligations under the current lease before acknowledging ingress or delivering egress. Retry ingress from its durable queue after an interrupted response. ACKs embedded in outgoing application packets belong to SharedSync and are transferred as ordinary packet bytes. During release verification, keep the candidate's `R` checkpoint staged and withhold its outgoing packets until the release activation decision. Malformed input or model checkpoint failure exits with an error, leaving the host's last committed checkpoint available for recovery.

For a local demonstration, pass `--name Alice --join HOST_UID` or `--name Bob --join HOST_UID`. This runs a client over the same byte protocol, with the host connecting each client to the room UID. Add `--send 'Hello'` to submit a message once that invocation joins or restores its room. Client diagnostics report `CHAT_SENT` for a local commit and `CHAT_MESSAGE` with quoted author UID and text for published messages. Omit `--send` on a later invocation that only observes the restored chat. To demonstrate clients with disjoint online periods, save each client's checkpoint after `Q`, keep its packets buffered outside its worker, and provide the checkpoint again in `I` at its next launch.
