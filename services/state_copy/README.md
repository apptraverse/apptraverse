# State Copy

State Copy is an opt-in C++ Æther endpoint for application-scoped trees of
opaque state blobs. It uses the existing direct AppTraverse adapter in
cloud-relay mode and SQLite on the endpoint. Applications decide which UID
connections may participate. The service never accepts an acting UID in the
request frame.

## Identities and permissions

- Provision an application by enrolling its authenticated Æther UID through
  the local operator CLI. The enrolled UID identifies the namespace and
  administers membership and usage. Protect this SDK profile as an admin
  credential. Membership changes cannot be made by clients.
- A client must be authorized in an application to use that namespace, even
  when it knows a valid tree ID. Storage keys include the application UID.
  The same UID can independently participate in multiple applications.
- A tree owner can add immutable blobs, delete the tree or a branch,
  and grant or revoke access to a current member of its application.
  A node grant permits reading that one blob. A tree grant permits enumeration
  and reading of the entire current tree and authorizes an independent copy.
  Recipients cannot edit, delete or share the source. Application administrators
  have aggregate access within their namespace.
- Membership revocation blocks access immediately and removes grants issued by
  or to the revoked UID within that namespace. The owner's trees and aggregate
  history are retained. Reauthorization restores the owner's access to its
  trees. Previously downloaded bytes and independent copies remain with their
  recipients.

## SC1 wire contract

A frame is a single Æther message (maximum 512 KiB). Fields are tab-delimited
ASCII. Empty fields are significant. Network frames have no line terminator.
All UID and object ID fields use nonzero lowercase UUID strings. Clients choose
random UUIDs for trees, nodes and request correlation. IDs of trees are scoped
by application. IDs of nodes are scoped by tree. The root is implicit. An empty
parent marks a node directly below the root. The endpoint accepts up to 4096
nodes per tree. Payload is lowercase hex and can be empty.

Request fields are **SC1 | request UUID | command | application UID | arguments**.
Reply fields are **SC1 | request UUID | status | result fields**. The vertical
bars in this document represent tabs. A syntactically invalid version or
correlation prefix, invalid transport UID or oversized frame is dropped.

| Command | Arguments | Result on OK |
| --- | --- | --- |
| ALLOW | client UID | Authorize UID in this application. |
| REVOKE | client UID | Revoke membership and clear related grants. |
| USAGE | client UID | Tree count, node count, stored bytes, GET count, GET bytes. One field per number. |
| CREATE | tree | Create an empty tree owned by the caller. |
| ADD | tree, parent, node, payload | Add a new node under the specified parent. |
| LIST | tree, after node ID | Up to 64 fields in node ID order, each formatted as node:parent. Start with an empty cursor and pass the last ID to continue. An empty page ends enumeration. Pages reflect the tree at each call. |
| GET | tree, node | One field containing the payload, including an empty field for a zero-byte node. |
| SHARE | tree, node or empty, recipient UID | Grant read access to a node or the entire tree. |
| UNSHARE | tree, node or empty, recipient UID | Remove the specified grant. A separate applicable grant still gives access. |
| COPY | source tree, new tree | Atomically copy the tree into a fresh tree owned by the caller. Keeps node IDs and parent relationships. Grants are excluded. |
| DELETE | tree, node or empty | Delete a branch recursively or the entire tree. |

Non-success statuses are DENIED, MISSING, CONFLICT, BAD_REQUEST, LIMIT and
STORE_ERROR. MISSING applies to missing nodes or parents in an accessible tree.
CONFLICT is an occupied tree ID or node ID. A denied operation yields no
payload or usage. Each accepted operation and any counter changes commit in one
transaction before the reply. The CLI resends the same frame at five-second
intervals while awaiting a reply, up to its 30-second deadline. The endpoint
remembers the last 64 requests in memory for up to 45 seconds, keyed by
authenticated UID and request UUID. Reuse with a different frame returns
CONFLICT. A repeated mutation returns the original status. Reads that return
data recheck permissions, and a repeated GET within the window counts once.
The window ends on eviction or endpoint restart. On timeout after admission the CLI
reports an unknown outcome. Reconcile by reading the applicable tree before
retrying a mutation. Issue the next command for a profile after its previous
command finishes.

The endpoint stages up to 64 replies in memory and offers them to the live
transport after processing incoming frames. It waits up to 15 seconds for
local send admission. When that queue is full, new requests are dropped before
processing.

USAGE is scoped by verified application and client UID. Live storage reflects
trees owned by that UID and the decoded blob length. Cumulative GET counts and
bytes record each authorized committed GET against the requesting UID, even if
delivery of the reply later fails. COPY is server-side and contributes to the
new owner's storage. Usage survives tree deletion and restarts.

## Build and CLI

Use the repository C++20 toolchain and SQLite development headers/library
(3.24 or later). Building with tests also uses Python 3.

~~~sh
cmake -S . -B build-state-copy -DCMAKE_BUILD_TYPE=Debug \
  -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF \
  -DAPPTRAVERSE_BUILD_LINUX_GUI=OFF \
  -DAPPTRAVERSE_BUILD_AETHER_LINK=ON -DAPPTRAVERSE_BUILD_STATE_COPY=ON
cmake --build build-state-copy --config Debug --target apptraverse_state_copy
~~~

Run the network commands only against an approved private test deployment with
isolated profiles and an explicit parent UID. See [private setup](private/README.md).
The CLI sends one frame from stdin and exits with 0 for OK, 3 for a service
status other than OK, 2 for invalid command usage, or 1 for a local or transport
failure. The SDK adapter interface is
[IConnectionTransport](../../include/apptraverse/connection_runtime.h).
An SDK client sends the bytes with Send(service_uid, bytes) and accepts a reply
only from that service UID and with its own correlation UUID.

~~~sh
bin=build-state-copy/services/state_copy/apptraverse_state_copy
# Set parent to the private registration parent UID before running this block.
umask 077
mkdir -p trial
app=$("$bin" identity trial/app "$parent")
source=$("$bin" identity trial/source "$parent")
"$bin" enroll trial/state.db "$app"
"$bin" serve trial/endpoint "$parent" trial/state.db &
# Set service_uid to the reported STATE_COPY_UID before calling sc.

newid() { python3 -c 'import uuid; print(uuid.uuid4())'; }
sc() {
  local profile=$1 command=$2 request
  shift 2
  request=$(newid)
  { printf 'SC1\t%s\t%s\t%s' "$request" "$command" "$app"
    printf '\t%s' "$@"
    printf '\n'
  } | "$bin" request "$profile" "$parent" "$service_uid"
}

tree=$(newid)
node=$(newid)
sc trial/app ALLOW "$source"
sc trial/source CREATE "$tree"
sc trial/source ADD "$tree" '' "$node" 000102ff
sc trial/app USAGE "$source"
~~~

### First migration to a device with an initially unknown UID

Start with the source tree above. Register the destination on its own device
when it is available. Confirm the displayed UID over an authenticated channel
before authorizing it. The following uses separate profiles to show both sides
from one CLI host. On separate hosts the destination retains its own profile.

~~~sh
target=$("$bin" identity trial/target "$parent")
copy=$(newid)
sc trial/app ALLOW "$target"
sc trial/source SHARE "$tree" '' "$target"
sc trial/target COPY "$tree" "$copy"
sc trial/target LIST "$copy" ''
sc trial/target GET "$copy" "$node"
sc trial/source UNSHARE "$tree" '' "$target"
# Once the destination is verified, the source owner can DELETE its own tree.
~~~

The new tree is readable after the source grant is revoked and can be deleted
by the new owner. A migration initiated when the destination is unavailable
would need a separate redeemable handoff protocol. SC1 waits for the recipient
UID and uses explicit approval and sharing, avoiding a bearer credential.

## Local and live acceptance

The local CLI uses synthetic transport identity and the same C++ store.
Its test exercises membership, app isolation, storage and GET counters, node and
tree grants, revocation, transfer, recursive deletion, reopening the database,
committed WAL recovery after a killed writer, and concurrent creation of the
same tree ID.

~~~sh
cmake -S services/state_copy -B build-state-copy-local -DCMAKE_BUILD_TYPE=Debug
cmake --build build-state-copy-local --config Debug
ctest --test-dir build-state-copy-local -C Debug -V
~~~

With a private root, run the equivalent matrix over authenticated Æther
connections. It creates distinct profiles, restarts the endpoint and checks
that the service UID survives. Supply a fresh mode-0700 profile root on Unix.

~~~sh
python3 services/state_copy/tests/acceptance.py "$bin" \
  --private-parent "$parent" --profile-root ./trial-live
~~~

This baseline uses one worker and a local database. Restrict filesystem access
to the state database and identity profiles. SQLite stores recoverable payload
bytes on disk. Logical deletion does not promise physical erasure. Deploy one
endpoint per database. Requests can time out or race with revocation while a
previously authorized reply is in flight. Quotas, cross-application transfers,
operational backup/restore and multi-instance failover are outside SC1.
