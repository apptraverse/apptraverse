# Account-authorized push deployment

The service launcher remains `bin/aether-push-service` in the Gradle
`installDist` package. The system unit expects that package under
`/opt/apptraverse/push` and JRE 25 under
`/opt/apptraverse/temurin-25-push`. It starts without Firebase ADC: legacy FCM is
disabled, no legacy Notify senders are allowed, and no provider secret is needed
to register the service's own Æther identity.

On the test VM, the account service provisioned the `shared-editor` workspace for its configured bootstrap owner and restored its existing Æther UID after restart. The operator installed the workspace's authority-generated public Ed25519 key under `/etc/apptraverse/push-shared-editor-authority.properties`. The push unit reads that public trust file and keeps its private state in a mode-0700 directory. Its first Æther registration timed out and is being retried by systemd. An active process alone does not confirm a recipient UID or delivery.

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

It also builds independently through the standalone account/release project:

```sh
cmake -S services/release_diagnostics/backend -B build/release-console \
  -DAPPTRAVERSE_SOURCE="$PWD" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/release-console --target shared_editor_push_cli
cmake --install build/release-console --component editor-push-cli --prefix /private/tools
/private/tools/bin/shared_editor_push_cli --help
```

Both projects use `examples/shared_editor/editor_push_cli.cmake` and the same
canonical native sources. The standalone target links the common service
clients, debug-record codec, existing wire/resolve implementation, AppTraverse
and native Æther transport. It builds no editor Document/session/UI. Its direct
application sources are `main_push.cpp`, `editor_accounts.cpp`, `editor_push.cpp`,
`editor_private_input.cpp`, `editor_debug.cpp` and their headers. No provider
credential or SDK identity is embedded in the executable or installation.
On the test VM use `shared_editor_push_cli` and `shared_editor_authority_cli` from PATH.
The installed Linux clients passed the protected-input checks. The deployed native
account handler issued two ordinary collaborators document-specific wake grants.
The deployed Java implementation accepted both directions using those grants
and rejected an unauthorized recipient. This interoperability check used an
isolated test application authority and a substituted provider network sink.
Use a distinct private profile directory per running native endpoint. The
profile lock rejects a second owner. The same profile must be used for login,
grant acquisition and push authorization; the authority binds the real native
sender UID, application, capability, destination push UID and five-minute expiry.

`register`, `remove` and `wake` require an explicit `--identity gui`, `headless`
or `operator`. GUI selects the unchanged `shared-node-editor` client name;
headless selects `shared-editor`; operator preserves `shared-editor-push-cli`.
Administrative commands default to operator. An existing device replica requires
an explicit selector even for administration, preventing an accidental new UID.
Use the editor's actual profile root with the editor stopped: SDK identity lives
in `PROFILE/sdk`, and `PROFILE/ui` holds only the UI graph. No transport child is
added by `gui::Session`. Do not pass the sdk/ui child as the profile. The CLI and
editor use the same `editor-session.lock`; `--operation check-profile` tests the
public name/path/lock without opening the SDK or contacting a registrar. For a
new explicit device identity, supply the application's actual public
`--registration-parent UID` when required by its deployment. Existing SDK client
names and identities are preserved; no profile is renamed or copied.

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

`register --identity gui --provider fcm --input-file /private/device-token` updates the native
sender's delivery address under the signed-in account. Use the actual device
endpoint profile, never an administrator's profile for another device. `remove`
removes only that sender/account's address. `notify --target DEVICE_UID` obtains
the owner/developer notification capability and consumes current scoped provider
credentials and current device registration from the database.

Ordinary editor participants use `wake`, not the administrative `notify` path:

```sh
shared_editor_push_cli --operation wake --identity gui --profile /private/member \
  --accounts-service ACCOUNT_UID --push-service PUSH_UID --app shared-editor \
  --email member@example.com --password-file /private/password \
  --document NATIVE_DOCUMENT_ID --target MEMBER_DEVICE_UID
```

Authority command 86 checks the authenticated sender and exact recipient against
the same document's durable membership (or ownership). Its signed v2 grant binds
application, source account/UID, push service UID, document ID, recipient UID and
recipient account. Both ordinary collaborators may wake each other. It confers
no provider administration, registration or broader publishing role. Push method
12 carries application, target UID and native document number; the service checks
all signed bindings and the recipient's current registered account before using
the provider. A v2 wake grant cannot use frozen method 2, which lacks a document
field. Administrative v1 methods remain compatible.

All commands accept `--password-stdin`; configure/register also accept
`--input-stdin`. If both use stdin, send password as its first line and the
credential/address as the remaining bytes. Terminal echo is disabled for private
input. Private files must deny access to other users (POSIX 0600 or owner-only
Windows ACL; SYSTEM/Administrators access is accepted). No secret values are
accepted as command arguments or printed on failures. `check-input` exercises
actual detached file/stdin reading without registration or sending. Provider
acceptance is printed as `PUSH_ACCEPTED`; it is not a device-display receipt.

The editor consumes `ReleaseDeployment.push_uid` before starting the native
connection. Android `-PeditorPush=true` enables Firebase Messaging 24.1.2 using
the installation's own `app/google-services.json` (ignored by Git); the default
build has no Firebase dependency. Token callbacks and cold/resume `getToken()`
feed the runtime capability, then a separate native `ClientLocalState` graph at
`<profile>/local/push/user.bin`. Pending address/removal survives cold opens and
connection retries; it is absent from portable USER and diagnostic UI/Document
graphs. The actual private LOCAL graph retains complete native reflection for
serialization and is never used as a diagnostic capture root.

Web `editor-push.js` restores the browser-owned subscription and reports its
endpoint through the same native LOCAL path. A host user gesture may call
`AppTraverseEditorPush.subscribe(publicVapidKey)`; permission denial/removal
queues native deregistration. The payload-free service worker never caches an
invitation/account URL. The subscriber/provider must use the same real VAPID
public key; native source/isolated tests do not establish browser delivery.

The service holds an operating-system file lock on its state directory before
opening identity or provider/device storage. A second owner is rejected. Preserve
the directory when restarting; remove neither its identity nor database to
recover from registrar unavailability.
