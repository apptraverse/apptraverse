# Joint Editor on SharedNode

The editor is a separate example of AppTraverse: two participants open the same text, see carriages with each other's names, write at the same time and continue to work after a network is turned off, each has its own device profile, the release unit being checked is the version of the application along with the state, the platform code and the packages published for it.

## Initiation of inspections

Turn it on `APPTRAVERSE_BUILD_SHARED_EDITOR=ON` and `BUILD_TESTING=ON` in the Debug configuration `apptraverse_shared_editor_model_test` and `apptraverse_shared_editor_session_test` use the regular SharedNode library. For GUI and CLI, also turn on `APPTRAVERSE_BUILD_AETHER_LINK=ON`. On Windows for Visual Studio, specify and `-DCMAKE_BUILD_TYPE=Debug`, and `--config Debug`.

```sh
cmake --build build/shared-editor --config Debug --target apptraverse_shared_editor_model_test apptraverse_shared_editor_session_test
ctest --test-dir build/shared-editor -C Debug -R "^apptraverse_shared_editor_(model|session)_test$" --output-on-failure
```

With an explicit choice of Objects source, prepare **new caller-owned copy** it reads the Git object database of an existing clone, archives the selected commit into a separate directory, and applies the current patch chain only there

```powershell
python cmake/scripts/verify-aether-patch-chain.py `
  --source-git-dir C:/cpm/aether-objects/30ce/.git --variant default
# $prepared is the absolute tree path from the printed Evidence/result.json catalog.
cmake -S . -B <your-build> "-DCPM_aether-objects_SOURCE=$prepared"
```

For Windows IPv4-minimum/x86, select `--variant x86` git object database with corresponding pinned commit `cmake/scripts/verify-aether-patch-chain.sh` he makes the same argument `tools/build_update_lab.ps1 -ObjectsSource $prepared` it can be used instead of CPM `-DFETCHCONTENT_SOURCE_DIR_AETHER-OBJECTS=$prepared`; if both override are given, they should point to one real-world directory: Old tree without current RNG patch is deflected until dependency is connected; do not fix it or active CPM source in place.

Isolated verification of both pins and overrides without configuration of existing build directories:

```powershell
python cmake/scripts/test-aether-source-overrides.py `
  --source-git-dir C:/cpm/aether-objects/30ce/.git `
  --x86-source-git-dir C:/cpm/aether-objects/7a5b/.git
```

On December 9, 2026, Windows x64 in Debug underwent model and session checks (CTest, 2/2). Session uses three replicas and real native storage in temporary directories. Scenarios include named carriages, simultaneous changes, late input, package replay and cold recovery. In a separate run, the mailbox test confirmed delivery after restarting the service and disabling the author. Linux x64 in the WSL passed the CTest model. On the physical Android API 31, the native model test was performed for Android `armeabi-v7a`. One WASM model test was done in Node.js and Chrome 158.0.8127.108, and these tests are performed by a model without an editor on the screen.

To check the present interface on Windows an auxiliary program `apptraverse_shared_editor_legacy_fixture` recorded a 743-byte file of the standard S0 scheme with text `legacy 🌍`. They opened the same file in four independent profiles, added a character to the actual document control, pressed Undo and Redo, and counted the text from the control after each action.

| Wednesday | Executed scenario |
| --- | --- |
| Windows x64 | Native EDIT and both buttons. After the usual closing and re-starting, the edits remained. |
| Linux x64, GTK/X11 | Native input via X11, pressing GTK buttons, checking text through AT-SPI. |
| Android API 31, armeabi-v7a | Editing on a physical device, both buttons, leaving in the background, stopping the process and cold recovery. In portrait orientation, the screen places the account fields and commands. |
| Chrome, WebAssembly | The file is restored from IndexedDB, the text is entered into the browser editor, both buttons are checked. |

These four runs did not require registration in the cloud. Shared delivery, service authority and customer release are verified in separate scenarios below.

## Contract of instrument

The document is SharedNode. One custom replacement is made with a single Event with a start anchor, deleted item identifiers and pasted text. Distilled view sends commands via proxy. The model publishes a new value, after which the UI mirror updates the text, carriages and Undo/Redo availability. The native control update does not generate a second edit.

In the editor's protocol, the position addresses the element by the operation ID and the displacement within the insert. The remote element remains the anchor. For two inserts in the same position, you need a deterministic order `AB` one participant deleted `Aah`, And the other one put it in after it `X`, both lines should show `CBB` the platform input translates its coordinates into Unicode scalar values. The completed IME composition yields one user edit.

Undo and Redo change the appearance of the author's own operation through an event with its permanent ID. The alien insert retains an anchor even when the author has canceled the surrounding text. If two participants independently deleted the symbol, canceling only one deletion does not return it. The carriage anchor is transmitted with the name and identity of the participant. The expired cursor information disappears from the view. The cursor does not fall into the cancellation history.

## Device and services

| Opportunity | Validity and Boundary of Confirmation |
| --- | --- |
| Accounts and access | Password login, or Google login, is linked to an internal account. Invitation entitles you to a specific document. Transport UID identifies the device. The two login modes require a validated link. |
| Rendezvous and push | Rendezvous agrees a direct path between online contributors. Push wakes the customer up or informs the user of the changes available. Successful push delivery changes nothing in the document log. |
| The Æther mailbox | Accepts the operations addressed, saves them until they are received, and allows the author to turn off the device. Confirming the entry in the box and confirming that the operation is saved with a replica have a separate meaning. Repeat after the response is lost has the same ID. |
| Constant user replica | The user runs a headless copy of the document on his or her machine, and the returning participant submits his or her unconfirmed edits and receives a missed event or a snapshot with a coverage boundary. Operations that are not in the picture are saved. With late connection, the picture and new events produce the same result as a full exchange. |
| Distribution | The device reports appId, platform, current R/E, installed revision packages, and confirmed ranges. The service returns the transition plan and the amount of download remaining. |
| Telemetry | SDK Æther has its own on-demand issuing mechanism. AppTraverse and the editor use separate namespaces, a shared reception service, and exact build decoding directories. The release panel has enough setups, successful launches, failures, rollbacks, and the time of the last accepted entry with the release filter. |
| Diagnostics | The service accepts playback packets and runs headless replay. Access to case details and document text is separate from access to panel aggregates. Networking and reporting work outside the editable document box. |

## Failure capture

A regular runtime model folds a supported event immediately after Commit. SharedNode additionally has synchronization obligations and verified checkpoint boundaries **till**, It's different from both mechanisms `max_events` the runtime Node does not provide emergency capture. [canon](architecture/AppTraverse_Architecture.md) · [SharedNode](architecture/SharedNode.md)

1. In Diagnostic Mode, we capture the agreed starting point, ObjId, input sequence, R/E release, and exact build identifier. A window size example is 128 inputs. A new checkpoint becomes active only after recording all the data needed to reproduce the remaining tail.
2. Before applying the test input, save its sequence number and contents. After applying, mark the end. To fail the UI model, store the observed state and the UI input, such as an explicitly transmitted width. The button turns on the test condition. The error occurs in logic when processing this condition.
3. After restarting, the local queue sends the finished packet with a permanent ID. Loss of communication or ACK leaves the packet on the device. The service saves it once. Uncompleted input indicates interrupted processing. The cause is determined by playback or a separate malfunction certificate.
4. The playback uses the corresponding delivery archive and the external results already obtained. The criterion for a test failure is the same input, the logic layer and the point of failure. The report is not sent to its own dump.

## Development and production

| Release | Change of change | Acceptance scenario |
| --- | --- | --- |
| R0 / E0 | One window, joint text, names above carriages, Undo/Redo. English in delivery, Russian on request. | Two independent devices edit at the same time. During slow loading of Russian, you can type and pause the download. After restarting, the language switches only when the entire package is ready. |
| R1 / E0 | The third language is downloadable German. | It appears on the list after the status update. Before selecting a German device receives only a description. A user with Russian installed receives its delta if the Russian has changed. |
| R2 / E1 | A new code, an app icon and a logo in the window. The object of control references the image. | The installer prepares a local Bitmap cache. Separately check the clean installation of R2, the transition R0 → R1 → R2, the change of the prefab S1 at the clone and the return to the previous release. |

The publisher prepares an immutable set once `publish_shared_editor.ps1` the desktop machine transmits the artifacts over SSH `shared_editor_pack` builds a full image of each R, compresses LZMA1 packets, calculates the forward and reverse adjacent deltas, and publishes the directory last. Devices request updates through the Æther client. Windows receives separate checks for switching to the same E, replacing E, and returning to the working slot in the absence of startup confirmation. [Script of delivery](../tools/shared_editor_release.md) · [UpdateLab Protocol](update_lab.md)

### Setting up services from CLI

For desktop Windows build with SDK enabled targets `shared_editor_push_cli` and `shared_editor_authority_cli` give two programs in `examples/shared_editor/Debug` the second one executes the same commands as the `simplenote_cli` both programs accept a password from a terminal, a stdin, or a closed file `--password-file` or `--password-stdin` it is indicated before the UID service.

Windows authority CLI includes a common encoder/client `distribution-publish`, `distribution-manifest`, `distribution-select` and `distribution-rollback`. Check help and closed input without network context: `services/release_diagnostics/test_private_cli_windows.ps1 -Executable build/shared-editor-network/examples/shared_editor/Debug/shared_editor_authority_cli.exe`. On Windows x64 Debug, December 10, 2026, it passed: owner-only file/stdin accepted; public ACL, blank input, and conflicting flags rejected without password output. This is a local CLI validation, not a network publication certificate.

| What are we setting up | What the owner of the application transmits | What happens when the device works |
| --- | --- | --- |
| FCM | JSON service account in push-service | Firebase gives the app an installation token, and when you rotate, the device replaces the previous address. |
| APNs | Team ID, Key ID and private key in push service | Apple returns the device token. The app transmits it with the theme and delivery environment. |
| Web Push | Pair VAPID and contact in push-service | The browser receives the subscription address with the consent of the user. |
| Entry through Google | OAuth client ID separate for desktop and web to account service | The service checks the ID token and receives a permanent user ID from `iss` and `sub`. |
| Registration of the device in Æther | Parent UID in the application settings | The SDK registers the new identity and stores it in a private profile. |

Device, application and user have different identifiers. Æther assigns an endpoint UID to the device when registering. The owner of the application can choose a parent UID for new installations. For Google, the owner specifies the registered OAuth client ID separately for desktop and Web. After login, the service checks the ID token and links the internal account to the pair `iss` and `sub`.

```sh
simplenote_cli "$ACCOUNT_UID" "$PRIVATE_PROFILE" shared-editor "$OWNER_EMAIL" google-set desktop "$GOOGLE_DESKTOP_CLIENT_ID"
simplenote_cli "$ACCOUNT_UID" "$PRIVATE_PROFILE" shared-editor "$OWNER_EMAIL" google-status desktop
simplenote_cli "$ACCOUNT_UID" "$PRIVATE_PROFILE" shared-editor "$OWNER_EMAIL" registration-export registration.json
```

To push, the owner uploads FCM, APNs, or Web Push credentials to the service. The device separately logs the delivery address received from the provider's SDK. The service verifies the right to do this for the specific application and the sender's UID. The password is requested at the terminal. To automate, both values can be transmitted through private files. The status command returns the configuration information without the keys. [Push operations and examples](../services/push/SCOPED_DEPLOYMENT.md)

```sh
shared_editor_push_cli --operation configure --app shared-editor --profile "$ADMIN_PROFILE" --email "$OWNER_EMAIL" --accounts-service "$ACCOUNT_UID" --push-service "$PUSH_UID" --provider fcm --input-file "$FCM_CREDENTIAL_FILE"
shared_editor_push_cli --operation register --identity gui --app shared-editor --profile "$DEVICE_PROFILE" --email "$USER_EMAIL" --accounts-service "$ACCOUNT_UID" --push-service "$PUSH_UID" --provider fcm --password-file "$PASSWORD_FILE" --input-stdin
```

The second call reads the device token from the stdin, and the password takes from the file. Options for entering, rotating, exporting the public key of the account service and setting trust on the push service are described in the instructions. [Push deployment](../services/push/SCOPED_DEPLOYMENT.md) · [Google Setup and Registration](../services/release_diagnostics/README.md)

For `register`, `remove` and `wake` parameter `--identity` mandatory: `gui` select the existing identity of the graphic editor, `headless` — - headless editor, `operator` — - old push CLI. Pass the same root `--profile`, which is used by the editor, and first close it.Native SDK is stored in `PROFILE/sdk`; `PROFILE/ui` — Administrative operations retain the old operator identity by default `--operation check-profile --identity gui --profile PATH` shows the client name and path of the SDK and checks for an exclusive lock without registering a new UID.

### Panel and CLI

In the release bar, select the application, platform and issue. The summary shows the number of log entries, errors, warnings, measurements and sources per period. The records without a confirmed release binding have no effect on these counters. The details are given to the native Æther client. The viewer role is enough to summarize, the developer or owner is required for details. [Protocol and configuration](../services/release_diagnostics/README.md)

```sh
simplenote_cli "$RELEASE_SERVICE_UID" "$PRIVATE_PROFILE" shared-editor "$EMAIL" diagnostics windows r2
simplenote_cli "$RELEASE_SERVICE_UID" "$PRIVATE_PROFILE" shared-editor "$EMAIL" logs windows r2 details.json
```

When you manually start, the CLI will ask for a password with hidden input `--password-file` or `--password-stdin` it's in front of the UID `SIMPLENOTE_PASSWORD`. The second call binds portions of the response to one photo of the magazine, so if the photo changes during reading, the client will report an error.

For a replica that's always on, run an editor with a separate profile once, log in to the account, and accept a name invitation to the document. After saving and exiting the same profile, you can run it in the background. In email mode, a separate process stores the addressed packets until the device is confirmed `--mailbox`. [Remark by the user](../services/shared_editor_replica/README.md) · [Postal service](../services/shared_editor_mailbox/README.md)

```sh
shared_editor_headless --profile "$DEVICE_PROFILE" --replica-store "$REPLICA_DIR" --accounts "$ACCOUNTS_UID" --serve
shared_editor_mailbox_headless --profile "$MAILBOX_PROFILE" --store "$QUEUE_DIR"
```

## Confirmation matrix

First, the headless checks reproduce the same events of the document and the UI model. Then the native test checks the input route, the display of the name near the real carriage, the update after scroll/reflow, Undo/Redo and cold start. The local echo is visible immediately. A belated update of the carriage or text should not transfer editing to another position.

| Platform | Mandatory surveillance |
| --- | --- |
| Windows | Two profiles, enter into the native window, stop the process, replace the EXE and test run. |
| Linux | GTK in the present graphics session, cold start and USER transfer with the existing LOCAL. |
| macOS | SwiftUI, separately closing the window and completing the process, restarting. |
| iOS/iPadOS | SwiftUI, transition to the background, stop and restart, standard installation of the new assembly. |
| Android | Native input, Activity re-creation, cold process, and package updates with profile saving. |
| Web | Two independent browser profiles, tab hiding, completed IndexedDB entry, and reopening the same origin.The code is updated as delivery of a web application. |

The end-to-end test starts with two devices on R0. The first one sends offline editing and turns off. The second one goes to R2, gets edited, responds and rolls back. After the next connection, the text and transaction identifiers converge. The script repeats with the inbox and with the user's replica constantly running. For each run, builds, platforms, communication mode, actual result and certificate are recorded. The verification plan itself is not the result of execution.
