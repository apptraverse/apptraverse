# AppTraverse application canon

This core canon applies to every AppTraverse application. Applications with an
interface also follow the [UI architecture canon](UIArchitectureCanon.md).
Authors of controls and native adapters follow the [UI component canon](UIComponentCanon.md).
An explicit assignment for versioned releases, managed delivery, or a lifecycle
experiment may invoke the [versioning and distribution canon](DistributionCanon.md).

The current application prototypes use one S0 schema and the matching authored
supply. Support the current format and exercise cold restart within that format.
Use isolated profiles when validating a changed prototype shape. Prototype
startup has no compatibility readers, schema transitions, or migrations for
earlier experimental builds. Preserve existing profile files when rejecting an
unsupported format.

1. Build a complete object graph. Distillation authors the initial graph and
   prepares the prefabs used at runtime. Construction and loading establish all
   required fields and links before dependent code runs.
2. Check required operations at their boundaries and report the cause of a
   failure. Stop the affected operation. Fail startup or end the session if a
   valid session cannot continue. Continue in a restricted mode only when the
   application explicitly supports that state. Rely on graph and prefab
   guarantees established by the object system. Missing required links are
   invariant violations. Avoid repeated checks, silent skips, and substitute
   objects for required dependencies.
3. Set persistent initial values explicitly. Supply builders, runtime
   producers, and loaders assign the persistent values they own.
   Cloning carries the prefab's state into the new instance. Persistent
   semantics must not depend on in-class member initializers or constructor
   defaults. Initialize transient implementation state safely before use.
4. Represent legitimate lifecycle states explicitly. Lazy references, closed
   windows, disabled commands, optional components, parent readiness, pending
   publications, and queued commands whose target was removed have defined
   handling. Required dependencies still obey the graph contract.
5. Instantiate application prefabs through typed object references. Retain
   those references and keep them unloaded until needed. Use the same path
   for application-produced Events. Clone the event prefab, explicitly set
   occurrence-specific data, and commit the instance. The journal refers to
   committed instances. Follow the required [Prefab and Clone contract](PrefabAndClone.md).
6. Change the authoritative model through Events. After construction or load,
   apply domain and UI model changes on the model thread. Submit external
   commands and observations through the model boundary. Publish the result
   from the model. Applying and replaying Events must yield deterministic
   model state. Keep external operations such as network requests and native
   resource creation outside Event application and replay.
7. Use the common application host, session, command routing, and publication
   infrastructure where applicable. Keep shared infrastructure independent of
   individual examples.
8. Register the required object types before loading the graph. Each executable
   entry point explicitly registers the types it can encounter in its graph,
   prefabs, saved state, and journal. Keep a link-time reference to required
   factories in static builds.
9. Separate supply authoring, test fixtures, and the shipping consumer.
   Ordinary development can construct a fresh graph. A load-only test path
   exercises persistent state with a matching supply. The delivery profile
   defines how the shipped program obtains the supply and which application
   arguments it accepts.
10. Define USER, LOCAL, and BACKING ownership in the authored graph. Give
    portable state and device-owned state separate objects and scoped roots.
    Each mutable persisted object has exactly one writable owner, USER or
    LOCAL. Keep its persistent fields, materialized state, and persisted
    journal in that layer. Record device observations on LOCAL model objects
    through Events. A USER save or transfer excludes LOCAL layers and their
    journal. BACKING holds the authored graph, initial values, and prefabs.
    Use separate instances of ordinary RAM storage for the three layers and
    resolve profile paths from standard platform locations. Native handles,
    callbacks, subscriptions, host bindings, and transient queues stay in
    runtime state.
11. Separate in-memory materialization from disk persistence. Unload can retain
    the necessary layers in session RAM for a later load. Flush USER and LOCAL
    at the application's declared persistence boundaries. Ordinary movement,
    resizing, and child-window closure do not each trigger disk writes.
12. Declare object roles using scope metadata. Constant supply objects remain
    shared where their contract calls for sharing. Mutable instances store
    changes in the appropriate writable layer. Scope describes the instance
    independently of its C++ pointer type and loaded state. Events leave the
    authored supply unchanged.
13. Load on demand and release when finished. Give objects, domains, storage,
    and native resources explicit owners. Resolve only the subgraphs required
    by an active consumer. Release unused objects and resources while
    preserving retained lazy references for future use. Intentional retention
    belongs to an explicit ownership policy. Avoid global or thread-local
    references that mask incorrect lifetime.
14. Preserve native serialization and replay. Use the object system's native
    format for state, scopes, Events, history, and publication. Compaction
    preserves the base and replay contract. Zero retained Events is permitted
    when the model supports it and restores the same canonical state.
15. Exercise the real model and session without native UI. A dedicated
    headless target covers business rules, Events, save and restore, and
    applicable replay. When both writable layers exist, restore a saved USER
    with the LOCAL of a second isolated profile. Verify that USER restores
    the portable values and LOCAL still supplies the second profile's device
    state. Native input and presentation are separate contracts.

The [November architecture compendium](AppTraverse_Architecture_RU.md) records
the earlier architecture and the scope of its historical evidence.
