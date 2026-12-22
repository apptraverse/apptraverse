# Managed Chat Starter

The starter has an Æthernet terminal client and a headless room that the
AppTraverse host runs under gVisor. `client.cpp` and `shared_node.cpp` are your
entry points. Both use the AppTraverse chat session and its SharedSync journal.
The room receives packets and commits checkpoints through the host's IPC adapter.
Give coding agents the generated `AGENTS.md` and a concrete feature with an
acceptance scenario. The file points them to the relevant AppTraverse canons.

## Build and test

Use Linux x64 or an x64 WSL distribution with Git, CMake 3.25+, Ninja, Python
3.10+, a C/C++20 toolchain and OpenSSL development headers. A first build
downloads the pinned Æthernet SDK and other dependencies. Debug builds use the
existing chat supply directly. Start in a checkout of AppTraverse.

```sh
export APPTRAVERSE_SOURCE="$PWD"
python3 tools/create_managed_chat_project.py ../managed-chat
cd ../managed-chat
python3 release.py prepare v1 \
  --cmake-arg="-DFETCHCONTENT_SOURCE_DIR_APPTRAVERSE=$APPTRAVERSE_SOURCE"
```

This builds the client and both room targets, runs the offline native
SharedSync smoke test, and packages `shared-node` and `starter-chat` under
`build/releases/v1/`. Edit `managed-release.json` to change resource limits,
checkpoint timing or state compatibility. The `prepare` command sets the release
ID and includes the Linux client in the generated manifest. Keep
`sharedNode.alwaysOn` enabled so both silent replicas keep running.
Use repeated `--client PLATFORM:ARTIFACT=PATH` options to include builds of
the existing cross-platform chat alongside the headless worker. Pass a packaged
file for each platform, such as a Web bundle archive or Android APK.

When building without a source override, the starter fetches its pinned
AppTraverse revision.

## Connect and create the application

Get the discovery UID and an enrolled beta account from the operator. Use the
supplied `simplenote_cli` or build it from the same AppTraverse checkout.

```sh
cmake -S "$APPTRAVERSE_SOURCE/services/release_diagnostics/backend" -B build/native-cli \
  -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DAPPTRAVERSE_SOURCE="$APPTRAVERSE_SOURCE"
cmake --build build/native-cli --target simplenote_cli
CLI="$PWD/build/native-cli/native/simplenote_cli"
```

Set `APPTRAVERSE_DISCOVERY_UID`, `PUBLISHER_EMAIL` and
`PUBLISHER_PASSWORD_FILE` from the account details. Choose an unused
`APPTRAVERSE_APP_ID` of at most 48 lowercase letters, digits and hyphens,
starting with a letter. Find the distribution UID and use it to create the
application. The authority grants the creating account ownership for
publication and hosting. An account using an existing application can skip
`create`.

```sh
"$CLI" distribution-discover "$APPTRAVERSE_DISCOVERY_UID" .profiles/publisher distribution
# Set DISTRIBUTION_UID to the selected uid in the discovery JSON.
"$CLI" --password-file "$PUBLISHER_PASSWORD_FILE" "$DISTRIBUTION_UID" \
  .profiles/publisher console "$PUBLISHER_EMAIL" create "$APPTRAVERSE_APP_ID"
```

## Publish and deploy

Start each client with a private profile to get its own UID. It prints its UID
when the Æthernet connection is ready. Run the clients in separate terminals
and save their UIDs as `ALICE_UID` and `BOB_UID`.

```sh
build/releases/v1/starter-chat .profiles/alice Alice
build/releases/v1/starter-chat .profiles/bob Bob
```

Publish the prepared release through Æthernet.

```sh
python3 release.py publish v1 --discovery-uid "$APPTRAVERSE_DISCOVERY_UID" \
  --distribution-uid "$DISTRIBUTION_UID" --app "$APPTRAVERSE_APP_ID" \
  --profile .profiles/publisher --email "$PUBLISHER_EMAIL" \
  --password-file "$PUBLISHER_PASSWORD_FILE" --aether-cli "$CLI"
```

A test-credit authority requires `--beta-check` for the exact envelope. Run
`python3 tools/publish_managed_shared_node.py --help` for envelope preparation.
For an existing HTTPS-only stand, use `--endpoint` and
`APPTRAVERSE_PUBLISH_TOKEN`.

The receipt identifies the uploaded release. On a hosting-enabled installation,
the discovery endpoint advertises a separate hosting UID. Request two active
replicas in distinct sites with independent checkpoints. Hosting grants the
client UIDs passed at deployment access to the room.

```sh
python3 release.py deploy demo-room --release v1 --replicas 2 --spread site \
  --peer "$ALICE_UID" --peer "$BOB_UID" --app "$APPTRAVERSE_APP_ID" \
  --discovery-uid "$APPTRAVERSE_DISCOVERY_UID" --profile .profiles/publisher \
  --email "$PUBLISHER_EMAIL" --password-file "$PUBLISHER_PASSWORD_FILE" --aether-cli "$CLI"
python3 release.py status demo-room --app "$APPTRAVERSE_APP_ID" \
  --discovery-uid "$APPTRAVERSE_DISCOVERY_UID" --profile .profiles/publisher \
  --email "$PUBLISHER_EMAIL" --password-file "$PUBLISHER_PASSWORD_FILE" --aether-cli "$CLI"
```

Poll `status` at intervals of 10 seconds or more until the deployment reports
`phase: "ready"` and both entries in `replicas` report `phase: "running"`.
After a service interruption, repeat
`deploy` with the same deployment ID, release, placement and peers to resume
the existing request. Use the first replica's UID from the ready response as
`ROOM_UID`. In Alice's client, type `join ROOM_UID` and `send hello`, then
`stop`. Join the same room from Bob's client and reply. Reopen Alice with her
original profile to see Bob's reply.

Run `python3 release.py prepare v2` and publish `v2` with the same command to
release the room variant that recognizes reactions. The two room targets have
compatible checkpoint schemas. The managed release includes the client binary.
Activation in the client update catalog is a separate operator step.
Use a new release ID for subsequent builds. By default these package the v2
room target. Use `--room-variant v1` to select the original room target.
