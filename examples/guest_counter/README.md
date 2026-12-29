# Guest Counter

A single counter starts at zero. Each click commits a local AppTraverse event.
The Windows client runs directly from the executable, using the standard USER
and LOCAL directories. It accepts no runtime configuration. The client uses the
system theme, accessibility settings and standard desktop window placement.

## Windows x64

Build from an x64 Native Tools prompt with Ninja, MSVC 2022 and CMake 3.25+
from this directory. The default profile is local. It includes SharedNode
and excludes the network stack. The project uses the SDK two directories up
or the explicit `APPTRAVERSE_SOURCE` path. All targets use MinSizeRel.
The Sodium profile uses Æther C++ revision `3ae9440fd9fa3fb3cb2b14d7f45cf884d9dffb71`.
The worker needs a WORK server with `setRoomInbox` support. Admission waits for
the single acknowledgment covering the full set of room permissions.
For the service, use apptraverse-distribution with the native proxy, multiplexed IPC, the
workspace service binding and the dedicated `rooms.sock` controller socket.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build --target GuestCounter counter_headless
ctest --test-dir build --output-on-failure
```

Run `build\windows\GuestCounter.exe`. The build creates a separate
`counter_export` target that distills the UI and event prefabs into
`build/windows/counter_supply.h`. The final executable embeds this header.
The separate `counter_native_smoke` target uses a scratch directory.

## Sharing

Edit `apptraverse.profile.cmake` or specify a different profile at configure
time with `-DGUEST_COUNTER_PROFILE=<absolute-path>`. Use a separate build
directory for each profile. The application ID is public. It must match the
Accounts and Cabinet registration. Set `AT_HOSTING ON` and assign the service
UID returned by Hosting status to `AT_APPLICATION_SERVICE_UID`. For Google
sign-in, set `AT_ACCOUNTS ON` and `AT_ACCOUNTS_URL "https://apptraverse.com"`.
The application supports `AT_DISTRIBUTION off` and `download`. Its transport is
TCP through Cloud Relay with Sodium. Telemetry, push, mailbox, Rendezvous,
Snapshots and UpdateLab are excluded. The client rejects unsupported modes.

For a local application service, set `AT_LOCAL_WORKER ON`, `AT_HOSTING OFF`,
`AT_ACCOUNTS OFF` and `AT_APPLICATION_SERVICE_UID` to the public service UID.
Build `counter_local` alongside `GuestCounter`. Place the existing Æther service
profile in the standard local directory for `GuestCounterWorker`, under
`<service-uid>/service`. The service must have delegation for its direct children.
Run `counter_local.exe` and then start the clients. The worker uses the C++ SDK
directly, keeps the state and room profiles beside the service profile and
requires exclusive use of that identity. Neither executable takes arguments.

Each device shows its UID. Enter the UID of any member and press Connect.
Both devices must belong to the application service. The service creates a
room for the first pair and admits later devices to that same room.
Sign-in uses Accounts and a one-use device ticket.
The service assigns a separate SharedNode and UID to each room. On entry the
room's initial state replaces the previous local value. Direct synchronization
continues among available peers if the service stops. With Disconnect, clicks
before the service confirms preparation belong to the shared counter. Later
clicks belong to a fresh local counter. The original journal remains available
until the host has received its last operation and revoked access.

## Linux x64 worker

Use the generated header from the Windows build. On Linux, set `SUPPLY` to
the absolute path of its directory and `RUNTIME` to the checkout of
`apptraverse-distribution`. The worker gets all identities, data and
checkpoints from Managed Hosting over IPC.

```sh
cmake -S service -B worker -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DCOUNTER_SUPPLY_DIR="$SUPPLY"
cmake --build worker --target counter_managed counter_replica_test counter_ipc_probe
worker/counter_replica_test
PYTHONPATH="$RUNTIME/services/managed_shared_node" python3 -B service/test_managed.py worker/counter_managed
python3 -B "$RUNTIME/tools/test_managed_channels.py" worker/counter_managed worker/counter_ipc_probe
python3 -B service/release/dry_run.py ../.. "$RUNTIME" worker/counter_managed
```

The headless tests use synthetic identities. The CLI test uses a local gateway
fixture and a temporary package. For actual deployment, follow the
[operator instructions](service/release/README.md). Use a single placement.
The worker supports up to 64 room bindings per placement and 64 devices per
room. The controller imposes its own memory, traffic and checkpoint budgets.
