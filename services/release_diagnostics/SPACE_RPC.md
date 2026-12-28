# Distribution UID spaces

The CLI and the panel use the same authority RPC. Use the Distribution UID from
trusted configuration or authenticated service discovery. Require the reply to
come from that UID. The service takes the actor from the authenticated Æther
connection. An account name, a claimed sender in a payload, a parent UID and a
registration parent do not authorize a request.

A space ID is `<owner-uid>/<app>`. The server derives the owner from the sender
of `create`. Any registered UID, including a suborganization, can create
multiple spaces. Names are unique within that UID. Repeating creation returns
the same ID. A space has one permanent owner with management, publication,
manifest and download access. Other UIDs start without rights. An explicit
version rule overrides a space-wide rule for the same operation. An empty
version in an access request applies to the whole space, including future
versions. Revoking at that scope also removes the subject's version rules for
the operation. Revoking publication removes the affected subject's unfinished
uploads. Published versions are immutable.

## CLI

Use separate Æther profiles. Each profile must be registered under its intended
test parent. The existing account-based commands still use their account
session. The `space` commands authenticate through the Æther profile.

```sh
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" create atlas
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" list
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" grants "$SPACE"
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" stats "$SPACE"
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" stats "$SPACE" v1
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" grant "$SPACE" "$GUEST_UID" publish v1
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$GUEST_PROFILE" publish "$SPACE" v1 package.zip
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" grant "$SPACE" "$GUEST_UID" view '*'
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" revoke "$SPACE" "$GUEST_UID" view v2
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$GUEST_PROFILE" releases "$SPACE"
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$GUEST_PROFILE" manifest "$SPACE" v1
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" grant "$SPACE" "$GUEST_UID" download v1
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$GUEST_PROFILE" download "$SPACE" v1 out.zip
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" revoke "$SPACE" "$GUEST_UID" download v1
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" link "$SPACE" v1 "$NEW_PRIVATE_FILE"
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OTHER_PROFILE" public "$NEW_PRIVATE_FILE" out.zip
"$CLI" --registration-parent "$PARENT" space "$SERVICE" "$OWNER_PROFILE" unlink "$SPACE" v1
```

Use the ID returned by `create` as `SPACE`. Use the registration parent of each
profile, which can differ across profiles. `manifest` prints JSON with
`space`, `version`, `bytes` and `sha256`. The CLI checks the file digest before
saving it. A link key goes into a new private file. Keep the file in a private
directory. Deliver the key only after the command succeeds. Exit codes are 0
for success, 1 for a failed request or transfer and 2 for invalid arguments,
input or link file.

## Panel RPC

Use the existing UpdateLab Æther framing on P2pStream stream 0. Encode the
`Frame` and `FramePiece` types from `examples/update_lab/wire.h` with the SDK
binary archive. Set `protocol=0x534e0001`, `kind` to the operation, `id` to
the empty string, `chunk=0` and `request` to a nonzero uint64. Use the same
request number on each piece and match it in the reply. A piece carries
`request, size, offset, bytes`. The reassembled frame is at most 128 KiB.
Keep one request outstanding per client and use a fresh request number per
operation. Retry a lost reply with the same payload and request number.

The fields below are the payload inside `Frame`. `N` is an unsigned 64-bit
little-endian number. `T` and `B` are a byte count `N` followed by that many
bytes, UTF-8 text and arbitrary data respectively. Fields appear in table
order. Every request must end exactly after the last field. App and version
are 1–64 characters from `[a-z0-9_-]`. UID is a canonical lower-case UUID
other than the zero UUID. Hashes are 64 lower-case hexadecimal characters.

| Kind | Request payload | Success payload | Access |
|---:|---|---|---|
| 100 | T app | T space | Authenticated sender |
| 101 | T cursor | N count, repeated T space | Own spaces and spaces with a positive grant |
| 102 | T space, T version, T subject UID, T action, N enabled | Empty | Owner |
| 103 | T space, T version, N size, T SHA-256 | N next offset | Publish |
| 104 | T space, T version, N offset, B data | N next offset | Publish and same uploader |
| 105 | T space, T version | Empty | Publish and same uploader |
| 106 | T space, T cursor | N count, repeated T version | View, filtered per published version |
| 107 | T space, T version | T space, T version, N size, T SHA-256 | View |
| 108 | T space, T version, N offset, optional N ticket | N size, T SHA-256, B data | Download |
| 109 | T space, T version, T link digest | Empty | Owner |
| 110 | T space, T version | Empty | Owner |
| 111 | T link key, N offset, optional N ticket | N size, T SHA-256, B data | Valid link key |
| 112 | T space, T version | Two groups of four N fields | Owner |
| 113 | T space, T cursor | N count, repeated T UID, T action, T version, N enabled | Owner |

For 102, `action` is `publish`, `view` or `download` and `enabled` is 0 or 1.
A cursor starts empty. Continue after the last name returned if the page
contains 64 entries. A list entry alone never authorizes a release. The
authority verifies the requested right on every operation and every block.

A package is 1–134217728 bytes. Upload blocks are at most 49152 bytes. Send
the next block at the returned offset. Repeating a matching block is safe.
Commit verifies SHA-256 before making the version visible. A digest failure
discards the incomplete upload. Download starts at offset 0. Increment by
the data length until reaching the announced size. Reject inconsistent size,
digest, empty or oversized chunks. Verify the SHA-256 of the complete file
before exposing it. A revoked grant stops subsequent requests. Already
delivered bytes remain with the recipient.

For 108 and 111 choose a fresh nonzero random ticket per download and reuse it
for every block, including retries. A transfer is counted when the server
serves the final contiguous block. Partial or duplicate requests do not add
another completed download. Clients that omit the ticket can still download
without statistics. Unfinished download records expire after 24 hours.

For 112 an empty version selects the entire space. The two groups are uploads
then downloads. Each contains completed count, bytes, elapsed milliseconds and
bytes with timing data. An upload counts once at successful publication.
Speed in bytes per second is measured bytes times 1000 divided by elapsed
milliseconds. A zero duration means no timing data. Historical releases
contribute upload counts and bytes. The CLI returns JSON with `uploads` and
`downloads`, each with `count`, `bytes`, `milliseconds` and `bytesPerSecond`.
The interval includes pauses between requests and excludes client-side file
verification. Public and private downloads share the same totals.

For 113 use an empty cursor initially, then the last returned
`subject/action/version` with an empty suffix for the space-wide rule.
The CLI prints one rule per line as `UID action version enabled`, using
`*` for the whole space. Disabled rules represent explicit version denials.

Success is `kind=90`. Errors use `kind=91` with one `T`. `SPACE_INVALID`
denotes invalid fields or transfer state. `SPACE_DENIED` covers access denial,
an unavailable release or an invalidated link. `SPACE_CONFLICT` means different
content for an existing upload or release ID. `SPACE_HASH_MISMATCH` means
failed commit verification. Treat other errors as service failures. Discard
the partial download on an error.

## Open links

Generate 32 random bytes with the platform CSPRNG and encode them as 64
lower-case hexadecimal characters. Send the SHA-256 of those **ASCII
characters** as the digest in operation 109. The service stores only the
digest. A public link is bound to one immutable release. Each visitor can use
an independent Æther session without joining the space or obtaining an
account role. Operation 111 accepts the key, offset and optional ticket. Operation 110
revokes all links for that version. A revoked key cannot be reactivated.

The proposed panel URL is the configured panel address followed by the
fragment `#distribution/open/<key>`. Resolve the service through trusted
configuration. Read the fragment locally and clear it from history. Never
include the key in query strings, analytics, logs or a shared cache. Public
delivery uses the dedicated RPC only. The panel needs an Æther session and
the framing above. The URL shape is an integration contract for the panel.

## Integration

Build the authority with this public tree, the pinned Æther SDK, OpenSSL
and SQLite 3.31 or newer. UID spaces use a private SQLite store in the
standalone authority state directory. Configure no legacy replica directories
for this mode. Keep the existing application and account stores separate.
The CLI uses OpenSSL on Linux and Windows CNG on Windows. The panel and
authority must agree on operations 100–113. No payment or hosting operation
participates in these commands.

For a future switch, agree on a maintenance period, stop accepting new
connections, confirm all requests and uploads have drained, then back up the
authority state and switch the matching service and clients. Verify an
authorized read, a denied read and a revoked link before resuming traffic.
