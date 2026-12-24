# AppTraverse Telemetry v1

Applications submit events and read individual events or aggregate counts over the
direct AppTraverse Æther byte transport. The receiver authorizes each operation
using the source UID provided by that transport. A request's app is a selector.
It is verified against the operator's UID-to-application grants before storage
or queries. A source filter in an event query is a lookup key.

This directory contains the wire contract, Python SDK, CLI, native transport
bridge and local acceptance receiver. The fixture database and its grants are
for testing. The production collector and its storage are private deployment
components. The existing Æther Keeper uses its own protocol and identity.

## Wire format

Each AppTraverse byte-link message carries one UTF-8 JSON object, at most 16,384
bytes. All objects reject duplicate keys and non-finite JSON numbers. UIDs and
identifiers use nonzero lowercase UUIDs. App and event names match
`[a-z][a-z0-9_.-]{0,63}`. Clients use a fresh UUID for every logical request
and keep the original request and event IDs on send retries.

Every request has `protocol` set to `apptraverse.telemetry/1`, a `request_id`,
an `app` and an `op`. Operations add the following fields.

| Operation | Additional fields | Successful response |
|---|---|---|
| `submit` | `event` with UUID `id`, `name`, UTC `utc` (RFC 3339, millisecond precision, Z), and object `data` | `accepted` or `duplicate`, with `event_id` and stable UUID `receipt_id` |
| `catalog` | `digest`, `size`, `offset`, base64 `data` | `continue` with `next_offset`, then `accepted` or `duplicate` with `build_id`, `digest`, `receipt_id` |
| `log` | AETLOG01 artifact chunks, using the catalog chunk envelope | `continue`, then `accepted` or `duplicate` with `digest`, `build_id`, `receipt_id`, `count` |
| `logs` | Artifact `digest`, zero-based `index` | `ok` with `record`, `source`, `index`, `count`, `digest` |
| `stats` | None | `ok`, with integer `events` and `event_bytes` |
| `event` | Sender UID `source` and UUID `event_id` | `ok`, with the original `event` |

Replies contain `protocol`, `request_id`, `app` and `status`. The client
accepts a reply only from the configured service UID and only for the app and
request ID it sent. Valid requests without a grant receive `forbidden` for
both unknown and known apps. An authorized lookup for an absent event returns
`not_found`. Bad frames are discarded.

The commit and receipt identity are atomic in the fixture. The replay key is
the verified app, authenticated sender UID and event ID. An identical replay
returns the original receipt. A different event for that key returns `conflict`.
Stats count committed unique events and their event bytes for the verified app.
The fixture uses compact JSON with sorted keys and ASCII escapes for byte
accounting. This counter has no billing semantics.

## Upload a decoder catalog directly over Æther

Add a dedicated `catalog` list to the receiver's existing grants for the app.
For example, replace the placeholders below with actual SDK UIDs.

```json
{"sample":{"submit":["WRITER_UID"],"read":["READER_UID"],"catalog":["PUBLISHER_UID"]}}
```

The list defaults to empty. The receiver checks the authenticated sender on
every frame, including retries. A publisher for another application gets
`forbidden` (exit 3). The publisher uses the generated build directory with
`build.json` and `catalogs/<sha256>.json` in the same checkout as the CLI.
The CLI and receiver share the catalog validation code in
`services/release_diagnostics/collector/import_catalogs.py`.

```sh
CLI=services/telemetry/telemetry_cli.py
BUILD_CATALOG="$PWD/build-telemetry/_deps/aether-client-cpp-build/generated/aether-catalog"
python3 "$CLI" catalog-upload sample "$BUILD_CATALOG" \
  --link "$LINK" --parent "$TEST_PARENT" --profile ./publisher \
  --registration-port "$REG_PORT" --registration-key "$ROOT_PUBLIC_HEX" \
  --service-uid "$SERVICE_UID"
```

The command uses one Æther session. Use the same command after interruption.
The fixture stages chunks under the app, sender UID and bundle digest. Identical
chunks can be repeated. A successful replay returns the original receipt.
The receiver checks the bundle digest, exact maps, source revisions, namespaces,
schema and the generated build ID before installing the maps. A different bundle
for an already installed app/build pair returns `conflict`. The fixture keeps
the build manifest and receipt in its SQLite database. For a database named
`receiver.sqlite`, point the decoder at `receiver.sqlite.catalogs/app-sample`.
Use a private directory on Linux. The direct upload requires neither SSH nor a
Distribution release.

The wire bundle is zlib-compressed UTF-8 JSON with keys `manifest` (the parsed
build.json object) and `maps` (digest filenames mapped to standard base64 of
the original bytes). The sender serializes compact JSON with sorted keys and
ASCII escapes. `digest` is lowercase SHA-256 of the compressed bundle.
`size` and `offset` count compressed bytes. Each request carries up to
11,000 bytes, with offsets starting at zero in 11,000-byte steps. Limits are
4 MiB per map, 8 MiB compressed, and 24 MiB expanded. The final request
returns a receipt only after installation. An invalid bundle returns
`invalid_catalog`. Catalogs do not affect event statistics.

## Application logs on the private collector

Use the writer's `submit` grant to send an AETLOG01 artifact. The collector
requires the application product and build to match the previously uploaded
catalog. The `digest` is the SHA-256 of the exact file bytes, without additional
compression. The catalog framing rules apply, with an 8 MiB artifact limit.
An unknown build returns `missing_catalog`. A malformed artifact returns
`invalid_log`. The collector stores the artifact and decoded records together.
Log counts include both messages and metrics, separate from event statistics.

Use the reader's `read` grant to retrieve records by the digest printed by
`log-upload`. The CLI requests one record at a time and prints JSON Lines.
The public fixture returns `unsupported` for these two operations.

```sh
python3 "$CLI" log-upload apptraverse-app host.aetlog \
  --link "$LINK" --parent "$TEST_PARENT" --profile ./writer \
  --registration-port "$REG_PORT" --registration-key "$ROOT_PUBLIC_HEX" \
  --service-uid "$SERVICE_UID"
python3 "$CLI" logs apptraverse-app "$ARTIFACT_DIGEST" \
  --link "$LINK" --parent "$TEST_PARENT" --profile ./reader \
  --registration-port "$REG_PORT" --registration-key "$ROOT_PUBLIC_HEX" \
  --service-uid "$SERVICE_UID"
```

## Local CLI and SDK

Run from the AppTraverse checkout with Python 3.10 or later. Local acceptance
uses synthetic UIDs and a temporary SQLite receiver.

```sh
python3 services/telemetry/acceptance.py
CLI=services/telemetry/telemetry_cli.py
UID_A=00000000-0000-4000-8000-000000000001
printf '{"sample":{"submit":["%s"],"read":["%s"]}}\n' "$UID_A" "$UID_A" > grants.json
printf '{"result":"ok"}\n' > event.json

EVENT=$(python3 "$CLI" record journal.sqlite sample startup event.json)
python3 "$CLI" journal journal.sqlite
python3 "$CLI" send journal.sqlite "$EVENT" --fixture-uid "$UID_A" --database receiver.sqlite --grants grants.json
python3 "$CLI" stats sample --fixture-uid "$UID_A" --database receiver.sqlite --grants grants.json
python3 "$CLI" event sample "$UID_A" "$EVENT" --fixture-uid "$UID_A" --database receiver.sqlite --grants grants.json
```

For a local stdin/stdout receiver use
`python3 "$CLI" fixture receiver.sqlite grants.json --fixture-uid "$UID_A"`.
Give the journal and fixture database a private directory. On timeout retry
`send` with the same journal event and identity profile. Rejected and timed-out
events stay in the journal without a receipt. The native SDK exchange resends
the same request during idle response intervals and keeps the original IDs. The CLI exits 3 for a refusal or
missing event and 1 for invocation, transport or I/O failure.

Put `services/telemetry` on Python's module path for the SDK.

```python
from aether_transport import exchange
from telemetry_sdk import Journal

journal = Journal("journal.sqlite")
event_id = journal.record("sample", "startup", {"result": "ok"})
reply = exchange(native_link, test_parent_uid, client_profile, service_uid,
                 journal.frame(event_id), registration_port=registration_port, registration_key=root_public_hex)
if reply["status"] in {"accepted", "duplicate"}:
    journal.acknowledge(event_id, reply)
```

## Isolated Æther integration

Build the native link on Linux. With Clang 18, configure with
`CXXFLAGS=-frelaxed-template-template-args` for the pinned SDK.
The transport uses AppTraverse's pinned SDK,
cloud routing and direct application frames. It carries no offline mailbox.
A nonzero registration port overrides bootstrap endpoints with
`127.0.0.1:<port>` for that connection and keeps the SDK's trust verification.
Use a private network namespace or VM with its own Æther registration and work
servers, its own database, and loopback endpoints advertised by those servers.
The platform's private `AbstractTestStarter` describes the registration/work
server arrangement. Point it at a fresh database. Use fresh platform test signers and provision a local registration parent with
child registration enabled. Pass the matching 32-byte Hydro or Sodium root
public signing key as 64 lowercase hex digits in `--registration-key`. The
option requires a nonzero loopback port. Keep private profiles and credentials out of the checkout.

```sh
cmake -S . -B build-telemetry -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DAPPTRAVERSE_BUILD_AETHER_LINK=ON -DAPPTRAVERSE_BUILD_TELEMETRY_LINK=ON
cmake --build build-telemetry --target apptraverse_telemetry_link
LINK="$PWD/build-telemetry/services/telemetry/apptraverse_telemetry_link"

python3 "$CLI" uid --link "$LINK" --parent "$TEST_PARENT" --registration-port "$REG_PORT" --registration-key "$ROOT_PUBLIC_HEX" --profile ./sender
python3 services/telemetry/acceptance.py --link "$LINK" --parent "$TEST_PARENT" --registration-port "$REG_PORT" --registration-key "$ROOT_PUBLIC_HEX"
```

Before provisioning, wait until the registration server knows the workers it
will assign to new clients. The live acceptance command provisions four
profiles and checks distinct UIDs.
It runs the fixture with its own service UID and grants the writer, reader and
foreign client different permissions. To run it manually, provision the test
clients with `uid`, add their UIDs to the grants file and run
`fixture receiver.sqlite grants.json --link "$LINK" --parent "$TEST_PARENT"
--registration-port "$REG_PORT" --registration-key "$ROOT_PUBLIC_HEX" --profile ./receiver`. Use the UID printed by
the receiver as `--service-uid` on the client commands, alongside the same
`--link`, `--parent`, `--registration-port`, `--registration-key` and the client's `--profile`.
Native fixture mode requires an explicit loopback registration port and uses
the UID in the SDK's receive callback. Keep each profile tied to its initial
parent, role, registration port and root signing key.

The platform defines a standard anonymous UID and a separate example test UID
under the root used by its private test startup. An operator may provision a
test parent under anonymous in its isolated database and pass that UID
explicitly. The test-startup source alone does not establish anonymous
registration eligibility on any shared installation.

## Acceptance on 2026-12-23

The Windows Python fixture and the Linux native SDK acceptance both exited 0
with this result.

```text
PASS journal, receipt, replay/conflict, scoped usage, event read, foreign write/read denial
```

The live path used WSL2 Ubuntu, Clang 18 Debug, pinned Æther C++ SDK
`4163a08ebf8a841bbb4f1f21319143e792b1399a`, and private Æther Java platform
`76669e97`. The SDK build used AppTraverse's transport patches and matching
exception/RTTI settings. The PostgreSQL 16 database, SDK profiles, Java work
and registration servers, and freshly generated test signers belonged to a
new network namespace with loopback as its only interface. The native bridge
ran with its usual SDK signature verification.

Registration SID 10 accepted native bootstrap on TCP 29010. Work SID 21
advertised TCP 29020. Internal server-mesh ports were TCP 29011 and 29021.
The upstream test template's public-looking mesh address was bound as a
loopback alias inside that namespace. The server processes had no route to
the shared deployment. Before the successful run the platform had 10 seconds
to exchange server descriptors, and the registration log showed SID 21
assigned to every new client. Starting registration before mesh discovery had
previously produced valid identities with an empty work cloud.

In the private platform test copy, Gradle 9.2.1 with JDK 25 built the admin shell
after the common API generator was explicitly configured to extend
`IPAddressAndPortsList` with `IPAddressAndPortsListUtil`. The server consumed
uppercase hex in the generated private signer configuration. The Telemetry
bridge received only the lowercase public test key. The runner provisioned
the local anonymous UID, then a dedicated registration parent owned by it.
The local database confirmed that parent relationship and four clients owned
by the test parent. The receiver fixture had its own UID. The platform
processes and test database stopped at the end of the run.

The shared test root and the private production collector remain integration
items. The successful run covers the public protocol and the isolated
receiver over live Æther.

## Direct upload acceptance on 2026-12-24

Run against the isolated registration and work servers described above, after
they exchange server descriptors. The acceptance script provisions a fifth UID
for the catalog publisher when passed `--catalog-dir`.

```sh
python3 services/telemetry/acceptance.py --link "$LINK" --parent "$TEST_PARENT" \
  --registration-port "$REG_PORT" --registration-key "$ROOT_PUBLIC_HEX" \
  --catalog-dir "$BUILD_CATALOG"
```

Two isolated live runs exited 0. The real SDK build catalog compressed to
54,586 bytes in five frames. The test checked byte-for-byte equality of the
decoder map, the recorded build ID, an empty staging table after commit and
the same receipt on replay. Both the foreign app's publisher and the event
writer received `forbidden`. The test checked that the denials created no
files, staged chunks or build records. The existing event suite passed too.
A separate local check verified restart after the first chunk, duplicate
chunks, out-of-order rejection, a corrupt bundle and decoding a synthetic
record using the installed map. Production deployment remains separate.
