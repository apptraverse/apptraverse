# Exact document wake capabilities

Native command 86 uses the existing authenticated app/token envelope, followed by
Number document, Text target device UID, Text PUSH service UID. Its real sender
UID and account must match the document owner or an accepted durable membership.
The exact target must independently match that same document's accepted owner or
membership. An unaccepted invite, another document/account/UID, self target and
unregistered target fail. Historical admission-proof expiry does not erase an
accepted durable membership. No publisher role is granted to collaborators.

The production Ed25519 signed payload version 2 is the unchanged version 1 prefix
(Number 2, Text app, Text sender account, Text sender SDK UID, Text PUSH service
UID, Text `push-wake`, Text actual app role, Number UTC expiry, Text random nonce),
then Number document, Text target SDK UID, Text target account. Validity is 300 seconds.
Version1 command 87 admin/global notify remains unchanged and owner/developer
gated. Ordinary participants cannot obtain global `push-notify` grants.

PUSH Authorize 5 verifies the native signature and sender/service bindings.
Wake form 12 carries Text app, Text target SDK UID, Number document. It must match
the signed document/target and the currently registered device's authenticated
account. Frozen form 2 cannot accept a version 2 wake. The grant cannot register,
remove, configure or notify another target. Each participant can obtain the
opposite-direction grant from the same accepted room membership.

Executed native service tests cover authenticated ordinary viewer directions,
nonmember/doc/target/sender isolation, no broad notify, and replica restoration.
The production `simplenote_provider_grants_test --wake-fixture NEW_PRIVATE_DIR`
creates actual document/invite/claim/admit records, then writes mode 0600:
`keys.properties`, `admin.grant`, `alice-device.grant`, `bob-device.grant`,
`alice-wake.grant`, `bob-wake.grant`. Directory 0700; no bearer value is printed.
The Java WakeGrantProbe verified those real native grants and exercised actual
scoped authorize/register/wake in both ordinary viewer directions, including
wrong doc/app/target/source/missing-document/expiry rejections. Its provider is
an explicitly injected test capability; no real device push delivery is claimed.
