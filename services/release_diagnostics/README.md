# Scoped release diagnostics over the existing Æther service

The existing release console is `C:/Users/nickc/Documents/Codex/2026-12-01/simplenote`
and the existing collector is
`C:/Users/nickc/Documents/Codex/2026-11-21/new-chat-2/aether-services`.
This integration reads the collector's `records` SQLite table. It does not call,
proxy or publish its unauthenticated HTTP administration API. It does not change
the collector's native telemetry receiver or its archived source catalogs.

The release backend still authenticates the account/session, binds the session
to the native Æther sender UID and application, and checks the application's
existing role. No deployment or test-admin login was performed by this change.

## Attribution and actual data

The collector has `product`, `source`, `commit_id` and original/receipt clocks,
but no authoritative application/release ownership field. The primary path is
authenticated publisher declaration and device enrollment: a developer/owner
declares the release product and commit once with command 26; the device
extends its existing authenticated RecordInstall request with that product and
commit. The service verifies the declaration and derives the source UID from
the actual Æther sender. The exporter reads those native enrollment records
automatically. No operator maintains a per-device binding list. The existing
pinned SDK RequestTelemetry/OnRequestTelemetry/SendTelemetry route remains the
collector transport; this integration adds no second keeper.

For historical captures without enrolled devices, an explicit operator binding
can be supplied as a fallback:

```json
{
  "schema": 1,
  "bindings": [
    {
      "application": "your-application",
      "platform": "windows",
      "release": "your-published-release",
      "product": "EXACT_CAPTURED_PRODUCT",
      "source_uid": "00000000-0000-0000-0000-000000000001",
      "build_commit": "EXACT_CAPTURED_COMMIT"
    }
  ]
}
```

This is an example, **not an installed binding**. Replace the product, UID and
commit from the intended application's actual captured records and deployment
evidence. The script refuses an empty binding set and ambiguous emitter/build mappings
across releases or applications. Identical manual/enrolled entries are idempotent. It never maps unknown
telemetry to the current account, current application or latest release. Shared
library module names are insufficient ownership evidence. The SDK `aether`
module stays excluded, matching the existing collector's separate SDK boundary.

Queries use exact product, canonical/compact UID, exact commit and the explicit
keeper receipt-time window. Aggregate counts cover all matching rows; detail
exports retain the newest 500 rows by default, at most 1800 KiB, with explicit
`total_records`, `returned_records` and `truncated`. A matching binding with no
records produces `no-matching-telemetry`, rather than fabricated sample values.
The original `time_us` emitter clock is retained separately from `received`.
Error record counts are not labeled crashes. Detail JSON retains the collector's
decoded site/stack payload when present; no new trace is invented.

The exporter opens SQLite read-only under one read transaction. SQL aggregates
do not materialize the whole telemetry history. Reports are atomically replaced,
and the native service binds a chunked detail download to its opaque UUID snapshot
generation, so a concurrent export cannot silently mix two detail snapshots.

## Changed sources and wire protocol

The reviewable `simplenote.patch` contains these already edited local files (including the editor account authority):

- `native/protocol.h`: new commands 24 (`DiagnosticsSummary`), 25
  (`DiagnosticsDetails`) and 26 (`DeclareTelemetryBuild`); RecordInstall 14 has
  an optional product/commit tail; existing command numbers and protocol remain unchanged.
- `native/service.h`, `native/service.cpp`: optional diagnostics export root;
  account/session/application/role checks before any read.
- `native/cli.cpp`: real Æther commands `diagnostics PLATFORM VERSION` and
  `logs PLATFORM VERSION [OUTPUT_JSON]` using the existing native connection.
- `native/editor_access.h`, `native/editor_access.cpp`, `native/CMakeLists.txt`:
  isolated app-scoped editor account authority described below.
- `native/test.cpp`: positive retrieval, app/session/sender rejection, viewer
  summary-only policy, multi-chunk details and changed-snapshot rejection.
- `web/panel.js`, `web/index.html`: release-scoped aggregate-only panel. It
  requests command 24 through the existing WASM Æther connection, validates the
  returned application/platform/release and uses DOM text nodes. Sign-in clears
  the previous application's diagnostics. Detailed records are not fetched.

Bodies use the existing `note::Writer` codec (little-endian uint64 and
length-prefixed UTF-8/byte blobs), inside the ordinary existing Æther Frame:

| Command | Request body | Reply body | Role |
| --- | --- | --- | --- |
| 14 | app, token, platform, release, optional product and commit | empty success; authenticated source enrollment | signed-in device |
| 26 | app, token, platform, release, product, commit | empty success; immutable build declaration | developer/owner |
| 24 | app, session token, platform, release | JSON summary as Text | viewer/developer/owner |
| 25 | app, token, platform, release, byte offset, expected snapshot generation as Text | generation as Text, total bytes, Blob of up to 48 KiB | developer/owner |

Each `details.snapshot` file atomically contains a UUID line followed by the JSON
report; it introduces no content checksum. The first detail request uses offset 0 and an empty generation. Every later request
must repeat the returned generation. A changed snapshot returns an ordinary Error
and the CLI stops without writing a partial file. The CLI's password continues
to come from `SIMPLENOTE_PASSWORD`; the browser never receives a server-side
admin credential. Commands do not permit arbitrary paths or raw collector SQL.

## Local validation

```powershell
python -m unittest discover -s services/release_diagnostics -v
node --check C:/Users/nickc/Documents/Codex/2026-12-01/simplenote/web/panel.js
```

Executed on 2026-12-09: Python 6/6 PASS (app/product/source/commit isolation,
unknown release, ambiguous mapping rejection, receipt window and explicit
truncation, authenticated native enrollment import and mismatched sender/path
rejection); JavaScript syntax PASS. These are local fixture tests, not evidence
of a deployed release emitting live telemetry. Native service/CLI runtime and
browser execution against the staged service remain separate acceptance steps.

## Staging and test VM commands (deployment belongs to the parent operator)

1. Stage the current SimpleNote sources or apply the included patch to the
   matching original source tree. Check before applying; it is already applied
   in the local Windows directory above.

   ```bash
   cd "$NOTE_SOURCE"
   git apply --check "$APPTRAVERSE_SOURCE/services/release_diagnostics/simplenote.patch"
   git apply "$APPTRAVERSE_SOURCE/services/release_diagnostics/simplenote.patch"
   cmake --build "$NOTE_BUILD" --config Debug --target simplenote_service simplenote_cli simplenote_test
   env -u SIMPLENOTE_TEST_ADMIN "$NOTE_BUILD/native/simplenote_test"
   ```

   Use the existing compatible configured build and its matching SDK profile/
   crypto configuration. No new dependency or SDK identity copy is required.

2. Stage this directory on the VM, then install the oneshot/timer without
   restarting an application or enabling collection yet:

   ```bash
   sudo bash /path/to/staged/release_diagnostics/install-exporter.sh
   ```

   This idempotent script creates `apptraverse-diagnostics`, installs the Python
   helper and systemd units, and preserves an existing runtime configuration at
   `/etc/apptraverse-release-diagnostics/export.env`. The helper reads the
   collector index and the enrollment-only mirror at
   `/var/lib/apptraverse-diagnostic-attribution`; it is denied the private
   `/var/lib/simplenote-service` account/session/SDK store entirely. The release
   service writes that narrow mirror after authenticating publisher/device
   requests, and reconstructs it from its existing native records on restart.
   No private account/session/profile record is mirrored.

   The export helper has no network, no Linux capabilities, a protected system
   and home, explicit read-only input paths, and only its output directory
   writable. The release service gets group-read access only to the output at
   `/var/lib/apptraverse-release-diagnostics`, not collector group membership or
   collector database access. The setup requires the host `acl` package and
   the two existing service accounts; it does not install packages or read
   bootstrap credentials. It grants the helper read access to existing SQLite
   index/WAL/SHM files. The narrow helper supplementary collector group allows
   newly created index sidecars; raw telemetry/profile directories are hidden
   in its service sandbox.

3. Stage the newly built native service/CLI and the updated static panel using
   the existing deployment procedure. Preserve the SDK identity, store,
   accounts, sessions, releases and replicas. Then explicitly enable:

   ```bash
   sudo bash /path/to/staged/release_diagnostics/install-exporter.sh --enable
   systemctl status apptraverse-release-diagnostics.timer
   journalctl -u apptraverse-release-diagnostics.service -n 20 --no-pager
   ```

   The service drop-in sets `SIMPLENOTE_TELEMETRY_ENROLLMENTS_DIR` to the narrow
   mirror and `SIMPLENOTE_DIAGNOSTICS_DIR` to the output directory; it adds only
   the mirror to the release service's writable paths. The timer refreshes
   every 60 seconds. Runtime defaults are a 24-hour receipt window and 500
   detail records; `RECEIPT_WINDOW_SECONDS=0` selects the full captured history.
   An optional `HISTORICAL_BINDINGS` config entry supplies an explicitly reviewed
   historical manifest. With no authenticated enrollment, the helper reports
   `waiting-for-authenticated-enrollment` and exports no invented data.

   Publisher automation declares the exact build once via the authenticated
   CLI command `declare-telemetry-build PLATFORM RELEASE PRODUCT COMMIT`.
   Actual devices include that product/commit in RecordInstall or use
   `enroll-telemetry PLATFORM RELEASE PRODUCT COMMIT` with the very same SDK
   identity that emits telemetry. The backend verifies the declaration and
   derives source UID from the authenticated transport; it never accepts a
   caller-supplied source UID. Existing SDK request-driven telemetry collection
   remains unchanged.

   Deploy only updated `panel.js`/`index.html` to `/simplenote/`; the existing
   generic WASM `NoteSend` accepts these commands. No HTTP administration
   endpoint is added. Keep the historical test-admin switch out of the new
   acceptance flow: all new summary/detail/declaration/enrollment operations
   explicitly reject the reserved synthetic `test` principal, even if the
   legacy SimpleNote dashboard switch happens to be enabled.

4. Authenticate with an existing real app-scoped developer/owner account; do
   not enable `SIMPLENOTE_TEST_ADMIN`. Run the existing CLI:

   ```bash
   simplenote_cli "$RELEASE_SERVICE_UID" "$PRIVATE_CLIENT_PROFILE" "$APPLICATION" "$EMAIL" diagnostics windows "$RELEASE"
   simplenote_cli "$RELEASE_SERVICE_UID" "$PRIVATE_CLIENT_PROFILE" "$APPLICATION" "$EMAIL" logs windows "$RELEASE" scoped-details.json
   ```

   Set `SIMPLENOTE_PASSWORD` privately for those processes. Compare the returned
   counts and row identities with the exact bound collector query and export.
   In the browser, sign into that same application and request that release:
   counts should match, and network traffic remains native Æther requests.
   Verify another app/token combination and a viewer detail request are denied.
   For an unmapped release expect an unavailable message, with no fallback to
   another application's data. The existing unauthenticated `/services/` HTTP
   page remains outside this integration and must not be exposed over Æther.

## Editor account authority on the same authenticated service

Commands 70–74 retain the existing normal Register/Login/password verifier and
native sender-bound session. App `shared-editor` has no test-admin route.

| Command | Fields after app and token | Single Text reply |
| --- | --- | --- |
| 70 EditorDocument | native uint32 object ID as Number | empty Text on ownership registration |
| 71 EditorInvite | document ID, allowed account email | random invitation secret |
| 72 EditorClaim | document ID, host UID, invitation secret | random endpoint-bound grant |
| 73 EditorAdmission | document ID, peer UID, grant | approved account email |
| 74 AccountIdentity | none | authenticated account email |

The owner is durably bound to account plus host UID. An invitation authorizes
one named account, document and host for 24 hours; a claim derives the peer UID
from the native sender and grants admission for ten minutes. Only the recorded
owner/host can approve that exact peer/document/grant. Membership is durable.
No password, session token, invite secret or admission grant is written into a
replicated editor document/publication. Invitations are deliberately explicit
capabilities shared with the chosen account, not public discovery strings.
Native tests cover owner takeover rejection, account identity, invitation/claim,
wrong document/peer rejection and persisted authority after replica restore.
Google OIDC is not implemented by this base authority increment.
