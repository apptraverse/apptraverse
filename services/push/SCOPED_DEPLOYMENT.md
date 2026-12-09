# Account-authorized push deployment

The service launcher remains `bin/aether-push-service` in the Gradle
`installDist` package. The system unit expects that package under
`/opt/apptraverse/push` and JRE 25 under
`/opt/apptraverse/temurin-25-push`. It starts without Firebase ADC: legacy FCM is
disabled, no legacy Notify senders are allowed, and no provider secret is needed
to register the service's own Æther identity.

Install `apptraverse-push.service` as a system service. Its private state is
`/var/lib/apptraverse-push`, mode 0700, managed by systemd's DynamicUser. It
contains SDK identity and SQLite registrations/provider configuration. Preserve
this directory across updates. The process retries startup under systemd after
30 seconds if the external registrar is unavailable; it does not manufacture a
service UID.

Optional `/etc/apptraverse/push.env` accepts these public/bootstrap settings:

```ini
PUSH_AUTHORITY_KEYS_FILE=/etc/apptraverse/push-authority-keys.properties
# Optional explicit registrar/parent configuration belongs to this deployment.
# AETHER_REGISTRATION_URI=tcp://registration.aethernet.io:9010
```

Do not set `PUSH_AUTHORITY_KEYS_FILE` before its file exists. With no trust file,
scoped authorization is unavailable and provider changes are rejected. The
trust file contains only administrator-installed per-app Ed25519 public keys:

```properties
shared-editor=BASE64URL_DER_SUBJECT_PUBLIC_KEY_INFO_FROM_ACCOUNT_AUTHORITY
```

A comma-separated key list permits a controlled authority-key transition. The
service reloads this public trust file when verifying each authorization grant.
An untrusted client cannot supply or replace authority keys. Provider secrets
arrive only through authenticated chunked provisioning and are persisted in the
private service database. They do not belong in this unit, environment file,
command arguments, status output, application packages or source control.

The frozen v1 methods 1/3/4 still register an FCM **device registration token**,
an APNs device address, or a Web Push endpoint under the authenticated native
sender UID. After explicit method-5 account authorization they use that grant's
application and account. They do not accept an OAuth access token as the FCM
delivery address. The FCM service-account credential is server-side; its OAuth
access tokens are obtained and refreshed by Firebase's provider SDK.

Provider success means provider acceptance. It does not confirm notification
display or reading. Real provider/physical-device checks are separate from
role, rotation, restart and wire regression tests.

## Native administration and device CLI

Build `shared_editor_push_cli` in an existing Debug Shared Editor configuration
with `APPTRAVERSE_BUILD_AETHER_LINK=ON`. `--help` also works in an SDK-OFF build.
The CLI has its own source/target and does not modify the account service CLI.
Use a distinct private profile directory per running native endpoint. The
profile lock rejects a second owner. The same profile must be used for login,
grant acquisition and push authorization; the authority binds the real native
sender UID, application, capability, destination push UID and five-minute expiry.

```sh
shared_editor_push_cli --operation authority-key --profile /private/admin \
  --accounts-service ACCOUNT_UID --app shared-editor --email owner@example.com \
  --password-file /private/password
```

The output is exactly the public `shared-editor=BASE64URL_DER_SPKI` entry for
the administrator-installed trust file above. Obtain it from the independently
trusted account authority; clients cannot install trust anchors. Owner role is
required. Start the push service first without trust to obtain its public UID,
then install the trust file and enable `PUSH_AUTHORITY_KEYS_FILE`.

```sh
shared_editor_push_cli --operation configure --profile /private/admin \
  --accounts-service ACCOUNT_UID --push-service PUSH_UID --app shared-editor \
  --email owner@example.com --provider fcm \
  --password-file /private/password --input-file /private/firebase-service-account.json
shared_editor_push_cli --operation status --profile /private/admin \
  --accounts-service ACCOUNT_UID --push-service PUSH_UID --app shared-editor \
  --email owner@example.com --provider fcm --password-file /private/password
```

`configure` accepts provider `fcm`, `apns` or `web`; `--upload-id UUID` permits
resuming an interrupted upload without applying an old commit over a newer
rotation. Credential JSON formats: Firebase service-account JSON; APNs
`team_id,key_id,private_key`; Web Push `public_key,private_key,subject`.
Only the real app owner may configure providers. Status shows public metadata.

`register --provider fcm --input-file /private/device-token` updates the native
sender's delivery address under the signed-in account. Use the actual device
endpoint profile, never an administrator's profile for another device. `remove`
removes only that sender/account's address. `notify --target DEVICE_UID` obtains
the owner/developer notification capability and consumes current scoped provider
credentials and current device registration from the database.

All commands accept `--password-stdin`; configure/register also accept
`--input-stdin`. If both use stdin, send password as its first line and the
credential/address as the remaining bytes. Terminal echo is disabled for private
input. Private files must deny access to other users (POSIX 0600 or owner-only
Windows ACL; SYSTEM/Administrators access is accepted). No secret values are
accepted as command arguments or printed on failures. `check-input` exercises
actual detached file/stdin reading without registration or sending. Provider
acceptance is printed as `PUSH_ACCEPTED`; it is not a device-display receipt.
