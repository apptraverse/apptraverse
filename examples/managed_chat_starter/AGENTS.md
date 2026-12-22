# Managed Chat Starter agent instructions

Implement one requested feature at a time. Start with the file that owns the
change. Reuse the existing AppTraverse model, session, and transport contracts.

| File | Owns |
| --- | --- |
| `client.cpp` | Terminal input and presentation, the client profile, and the Æthernet adapter |
| `shared_node.cpp` | The headless room entry point, host IPC, and room startup and restore |
| `managed-release.json` | Worker resources, checkpoint policy, and state compatibility |
| `release.py` | Build, offline smoke test, immutable release packaging and publisher invocation |

Put new business rules in the model. Keep rules used by both entry points in a
shared application module. Leave the pinned dependency checkout unchanged.

## Apply the relevant AppTraverse canons

After configuring the default build, the canons are in
`build/_deps/apptraverse-src/docs/architecture/`. For a custom build directory,
use its corresponding `_deps` path. With a source override, use that checkout's
`docs/architecture/`. Before configuring, use the
[pinned architecture documents](https://github.com/apptraverse/apptraverse/tree/9553eceb652fbfead1d925698a602628e8fc0430/docs/architecture).

| Change | Read before editing |
| --- | --- |
| Application model, Events, or state | **Application canon** in `ApplicationCanon.md`. Follow `PrefabAndClone.md` when adding or changing a prefab. |
| Shared event delivery, peer membership, or recovery | **SharedNode: native synchronization** in `SharedNode.md`. For receipt and restart work, start at “Recoverable receiver sessions”. |
| Headless startup, stop, or transport | **Managed SharedNode IPC** in `ManagedSharedNodeIpc.md`, especially “Wire protocol v1”. |
| Release, checkpoint compatibility, or update | **Versioning and distribution canon** in `DistributionCanon.md` and “Publish the managed chat example” in `ManagedSharedNodeIpc.md`. |
| Graphical UI or native controls | **UI architecture canon** in `UIArchitectureCanon.md`. Add `UIComponentCanon.md` when changing controls, presenters, or native adapters. |

For Shared Node updates, keep the existing serialization format and object
layers. Add a native layer with a default for older checkpoints. Before
publishing, test both executables against each other's checkpoints and verify
rollback after the candidate commits a change. Follow the SharedNode checkpoint
and rollback rules in `DistributionCanon.md`.

## Invariants

- **Application canon.** Submit commands to the model thread and commit state
  changes as deterministic native Events built from registered prefabs. Keep
  I/O outside Event application and replay. Keep portable USER state, replica
  LOCAL delivery state, and authored BACKING in their native storage layers. Present
  published state and route input back as model commands.
- **SharedNode and managed IPC.** Reuse SharedSync event identity, journal,
  deduplication, and resume. The guest uses `MakeIpcAdapters`; the trusted host
  owns the worker UID, Æthernet credentials, and durable checkpoint file. Use
  native checkpoint bytes in memory. Startup returns `R` after validation and
  restore or bootstrap. Serve one command at a time, reserve stdout for frames,
  and wait for the matching host `A` after each `R` or `C` in state IPC mode.
  A fast ACK records application in memory. `Saved` covers the committed
  snapshot prefix. The host commits the checkpoint before releasing packets.
- **Two active silent nodes.** Keep a distinct Æthernet UID and local
  checkpoint for each replica. Declare the second UID in the founding room and
  have the second join the founding UID. Keep membership in the room state and
  let SharedSync deliver and deduplicate original events. Keep both replicas
  running with `alwaysOn: true`. The hosting service manages placement and gateway
  credentials.
- **Distribution canon.** Keep `stateStorage: "ipc"` and package the Linux x64
  room executable as `shared-node`. The starter uses state version `1` and a
  default checkpoint interval of 60 seconds. `0` saves each new indexed Event,
  a positive value batches, and `"disabled"` preserves the last saved baseline.
  Update compatibility only when the candidate can restore the declared state.
  Use a new release ID for changed contents. Resolve the distribution UID
  through the configured directory and keep the selected writer stable during
  upload retries. Bind a beta check to the exact prepared envelope. Use the
  publication receipt to verify upload, and query hosting for readiness.

## Verify

Run `python3 release.py prepare v1` from the generated project on Linux x64 or
WSL. It builds both room variants and the client, then runs the native smoke
test. Use a new release ID or a separate `--build-dir` for another package.
Model or persistence changes need a headless test covering the changed Event
and a cold reload. Update changes need a candidate restore from previous
state. Report which checks used local IPC and which used a provisioned host.
Keep the publisher profile and private password input outside release artifacts.
Use the founding room UID returned by hosting. For two-replica
changes, restore a returning client with its previous checkpoint and verify
that both independently hosted replicas end with one copy of the event.
