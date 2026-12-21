# Managed Chat Starter

The starter has an Æthernet terminal client and a headless room that the
AppTraverse host runs under gVisor. `client.cpp` and `shared_node.cpp` are your
entry points. Both use the AppTraverse chat session and its SharedSync journal.
The room receives packets and commits checkpoints through the host's IPC adapter.
Give coding agents the generated `AGENTS.md` and a concrete feature with an
acceptance scenario. The file points them to the relevant AppTraverse canons.

## Build and test

Use Linux x64 or an x64 WSL distribution with Git, CMake, Ninja, Python 3.10+
and a C/C++20 toolchain. The CMake dependency pins AppTraverse, which pins the
Æthernet SDK. A first build downloads those dependencies. Debug builds use the
existing chat supply directly.

```sh
python3 release.py prepare v1
```

This builds the client and both room targets, runs the offline native
SharedSync smoke test, and packages `shared-node` and `starter-chat` under
`build/releases/v1/`. Edit `managed-release.json` to change resource limits,
checkpoint timing or state compatibility. The `prepare` command sets the release
ID and includes the Linux client in the generated manifest.
Use repeated `--client PLATFORM:ARTIFACT=PATH` options to include builds of
the existing cross-platform chat alongside the headless worker. Pass a packaged
file for each platform, such as a Web bundle archive or Android APK.

To build against an existing AppTraverse checkout, pass
`--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_APPTRAVERSE=/absolute/path/to/apptraverse`.

## Connect and publish

Get a discovery UID, application ID and authorized publisher account from the
operator. For two active copies, the hosting operator provisions two silent
UIDs on separate sites with distinct checkpoints. The first declares the second
as its room replica; the second joins the room created by the first. The
operator grants the two clients access on both sites. Use the founding UID
when joining the room the first time.
Start each client with a private profile to get its own UID. It prints its UID
when the Æthernet connection is ready.

```sh
build/releases/v1/starter-chat .profiles/alice Alice
build/releases/v1/starter-chat .profiles/bob Bob
```

Publish the prepared release through Æthernet.

```sh
python3 release.py publish v1 --discovery-uid "$APPTRAVERSE_DISCOVERY_UID" \
  --app "$APPTRAVERSE_APP_ID" --profile .profiles/publisher --email "$PUBLISHER_EMAIL" \
  --password-file "$PUBLISHER_PASSWORD_FILE"
```

Supply `--distribution-uid` when the directory advertises several publishers.
A test-credit authority requires `--beta-check` for the exact envelope. Run
`python3 tools/publish_managed_shared_node.py --help` for envelope preparation.
For an existing HTTPS-only stand, use `--endpoint` and
`APPTRAVERSE_PUBLISH_TOKEN`.

The receipt identifies the uploaded release. Wait for the operator's deployment
status to show that the room is ready. In Alice's client, type `join ROOM_UID`
and `send hello`, then `stop`. Start Bob with his own profile, join the same room
and reply. Reopen Alice with her original profile to see Bob's reply.

Run `python3 release.py prepare v2` and publish `v2` with the same command to
release the room variant that recognizes reactions. The two room targets have
compatible checkpoint schemas. The managed release includes the client binary.
Activation in the client update catalog is a separate operator step.
Use a new release ID for subsequent builds. By default these package the v2
room target. Use `--room-variant v1` to select the original room target.
