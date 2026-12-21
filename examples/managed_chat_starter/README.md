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

To build against an existing AppTraverse checkout, pass
`--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_APPTRAVERSE=/absolute/path/to/apptraverse`.

## Connect and publish

Get the Distribution Service HTTPS URL, an application ID and a publication
token from the operator. The operator provides a room UID on a managed host,
registers both client UIDs as allowed peers, and configures release tracking.
Start each client with a private profile to get its own UID. It prints its UID
when the Æthernet connection is ready.

```sh
build/releases/v1/starter-chat .profiles/alice Alice
build/releases/v1/starter-chat .profiles/bob Bob
```

Set `APPTRAVERSE_PUBLISH_TOKEN` in the environment and publish the prepared release.

```sh
python3 release.py publish v1 --endpoint "$APPTRAVERSE_PUBLISH_ENDPOINT" \
  --app "$APPTRAVERSE_APP_ID"
```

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
