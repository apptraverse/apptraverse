# Snapshots client

Snapshots transfers application state between authorized devices. Each client
uses its own Æther profile. The application UID identifies the project namespace
in SC1, and the service UID identifies the Snapshots endpoint.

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

Use [user_profile.py](user_profile.py) to save, share, copy or restore the
portable USER file of a stopped application. LOCAL data and Æther credentials
stay on the device. Restore checks the complete snapshot before publishing
`user.bin` and preserves an existing file.

Build the CLI with `APPTRAVERSE_BUILD_AETHER_LINK=ON` and `APPTRAVERSE_BUILD_STATE_COPY=ON`.
Run `apptraverse_state_copy request PROFILE REGISTRATION_PARENT_UID SERVICE_UID` with one frame on stdin.
The client prints the correlated response on stdout. Exit code 0 indicates success, 3 a service rejection.
