# AppTraverse Telemetry SDK

## Wire format

Each AppTraverse byte-link message carries one UTF-8 JSON object, at most 16,384
bytes. All objects reject duplicate keys and non-finite JSON numbers. UIDs and
identifiers use nonzero lowercase UUIDs. An application selector may be a UID.
Legacy app names and event names match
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
| `stats` | None | `ok`, with integer `events`, `event_bytes`, `logs` and `metrics` |
| `records` | `kind` (`log` or `metric`), zero-based `after` | `ok`, with `source`, `event` and the next app-local cursor `next` |
| `event` | Sender UID `source` and UUID `event_id` | `ok`, with the original `event` |

Replies contain `protocol`, `request_id`, `app` and `status`. The client
accepts a reply only from the configured service UID and only for the app and
request ID it sent. Valid requests without a grant receive `forbidden` for
both unknown and known apps. An authorized lookup for an absent event returns
`not_found`. Bad frames are discarded.

The commit and receipt identity are atomic. The replay key is
the verified app, authenticated sender UID and event ID. An identical replay
returns the original receipt. A different event for that key returns `conflict`.
Stats count committed unique events and their event bytes for the verified app.
The protocol uses compact JSON with sorted keys and ASCII escapes for byte
accounting. This counter has no billing semantics.

## Application UID, logs and metrics

Provision each application UID in the operator's grants. A UID can be a writer
for one application and a reader for another. The connection determines the
principal independently of the requested application. For binary archives,
bind the application UID to its build product with the optional `product`
field. This binding is operator-controlled. Two applications can use the same
binary build and still have independent catalogs, receipts and statistics.

```json
{"00000000-0000-4000-8000-000000000001":{"product":"apptraverse-app","submit":["00000000-0000-4000-8000-000000000001"],"read":["00000000-0000-4000-8000-000000000002"],"catalog":["00000000-0000-4000-8000-000000000003"]}}
```

Use `log` and `metric` to enqueue structured events. The log has a nonempty
`message`; a metric has a name and a finite numeric value. The SDK and CLI
use the same journal and receipt checks. For each app and kind, start reading
at zero and pass the previous `next` to `--after`. An exhausted stream returns
`not_found`. Counts cover unique committed events. The private collector
reports `artifacts`, `artifact_bytes`, `native_logs` and `native_metrics` separately.

```sh
LOG=$(python3 "$CLI" log journal.sqlite "$APP" "started")
METRIC=$(python3 "$CLI" metric journal.sqlite "$APP" duration.ms 12.5)
python3 "$CLI" send journal.sqlite "$LOG" "${WRITER[@]}"
python3 "$CLI" send journal.sqlite "$METRIC" "${WRITER[@]}"
python3 "$CLI" records "$APP" log "${READER[@]}"
python3 "$CLI" metrics "$APP" --after 0 "${READER[@]}"
python3 "$CLI" stats "$APP" "${READER[@]}"
```

The Bash arrays contain the existing connection flags with distinct profiles.
In Python, construct
`Client(app, exchange_frame)` with a callable taking frame bytes and returning
the decoded response. Use `Journal.log`, `Journal.metric`, `Client.send`,
`Client.records`, `Client.stats`, `Client.event`, `Client.upload_catalog`,
`Client.upload_log` and `Client.logs`. On Æther, bind the callable to
`aether_transport.exchange` with the configured service UID and client profile.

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
`services/telemetry/catalog_validation.py`.

```sh
CLI=services/telemetry/telemetry_cli.py
BUILD_CATALOG="$PWD/build-telemetry/_deps/aether-client-cpp-build/generated/aether-catalog"
python3 "$CLI" catalog-upload sample "$BUILD_CATALOG" \
  --link "$LINK" --parent "$TEST_PARENT" --profile ./publisher \
  --registration-port "$REG_PORT" --registration-key "$ROOT_PUBLIC_HEX" \
  --service-uid "$SERVICE_UID"
```

The command uses one Æther session. Use the same command after interruption.
The receiver stages chunks under the app, sender UID and bundle digest. Identical
chunks can be repeated. A successful replay returns the original receipt.
The receiver checks the bundle digest, exact maps, source revisions, namespaces,
schema and the generated build ID before installing the maps. A different bundle
for an already installed app/build pair returns `conflict`. The receiver keeps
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

Use `telemetry_sdk.py` for the Python API or `python telemetry_cli.py --help` for the client CLI.
