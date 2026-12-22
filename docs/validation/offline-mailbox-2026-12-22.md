# Offline mailbox integration — 2026-12-22

Ported only the mailbox change from `5773866c` onto current main
`73671c7f4cf7bc40c9c557dbcd24f8d88c59478b`. The older feature branch's unrelated
history was not merged. Current SDK/dependency pins and neighboring recovery,
relay, routing, telemetry and example changes remain in place.

Stable transport IDs now follow native recovery and relay completion paths.
Recovery handshakes and native ACKs bypass mailbox storage. A configured service
is admitted alongside the existing peer policy. Current send-priority and retry
admission behavior is preserved.

## Executed verification

Windows x64, VS2022 desktop v143, Debug:

- PASS: `apptraverse_offline_mailbox_test`.
- PASS: `apptraverse_offline_mailbox_rocksdb_test`.
- PASS: `apptraverse_offline_mailbox_crash_test` (separate writer/reader, WAL restore).
- PASS on the integrated main: `apptraverse_shared_sync_test`,
  `apptraverse_connection_runtime_test`, `apptraverse_aether_link_test`.
- Built and linked `apptraverse_mailbox_service` and
  `apptraverse_shared_chat_session` with a synthetic configured service UID.
- PASS: empty service UID rebuild removes `OfflineMailboxLink` references from
  `aether_connection.obj` (0 symbol matches, versus 60 when enabled).

The SDK metadata generator required `GIT_CONFIG_COUNT=0` in the build process
because inherited Git configuration variables were incomplete in its MSBuild
subprocess. No SDK source fix was needed. The initial testing-only CXX_FLAGS
override also omitted the standard WIN32 definition; the successful verification
restored Windows definitions before rebuilding.

## Scope

The November report remains historical evidence with its original dependency
versions. This integration keeps main's SDK `4163a08e`, Objects `2e2ac62e`,
Telemetry `d7b05610` and Numeric `d5969e7a` pins.

Live cloud delivery, GUI, actual Windows 7 and other platforms: NOT RUN here.
Callback handoff is not an application durability receipt. Delivery remains at
least once, client retry state remains runtime-only, and the existing chat RAM
policy is unchanged. License and transitive-notice boundaries remain those in
the [service README](../../services/offline_mailbox/README.md).
