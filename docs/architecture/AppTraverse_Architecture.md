# AppTraverse
## Architecture compendium

**Object system · state and history · interface mirror · portable components · applications and deliveries**

Drafting of the agreed principles: **November 10, 2026**. Repository: **apptraverse/apptraverse**. Verified implementation: **`06efdcbc2789df4ee84d53e24291d11c2319a866`**, branch **`feature/domain-hierarchy-cloning`**. Current workload and validation — Windows WindowCatalog, Windows MinimalApp, their shared library and headless tests.

**Clarification November 11:** §8 and Rule 12 take into account the separately ordered Android/Web WindowCatalog saving limit and [maintaining a live iOS session](../validation/window-catalog-ios-live-save-2026-11-11.md). [Platform verification](../validation/window-catalog-mobile-web-lifecycle-2026-11-11.md) does not replace the full audit of the original edition and does not extend the remaining deferred tasks.

**Transfer of USER between platforms:** the actual work and evidence are in
[compatibility](../cross-platform-user-state-plan-progress.md). Compatibility
Windows/Linux/Android/Web refers to the overall current schema and delivery, not to
migration of profiles of old experimental assemblies.

It's a regulatory architectural contract based on agreed upon user decisions. Coincidence with current code is not the basis for declaring random behavior to be the norm [audit of this edition](../validation/canon-conformance-2026-11-10.md). Modification of the document does not in itself confirm new runs.

The initial set of October 27 and the clarifications of November 3 contained observations of the `8c863bc`. [Previous edition saved in the history of Git](https://github.com/apptraverse/apptraverse/blob/06efdcbc2789df4ee84d53e24291d11c2319a866/docs/architecture/AppTraverse_Architecture.md). The historical map §29 remains the map of that slice; it cannot be used as evidence of current limitations or PASS.

> The source of truth is the portable canonical graph and the user story. The interface gets a separate mirror of that graph. The native view and the compiled cache are derivatives; they are not a substitute for the model.

> **All or nothing.** The application works with a complete graph, prepared by distillation and restored normal load. Mandatory objects, values and connections are guaranteed and used directly. Consumers do not check again whether a mandatory window has been created or a mandatory object has been loaded, do not restore connections using a known ID, do not substitute defaults and do not miss parts of the interface. Before the dependent code is executed, the necessary steps have already been completed. Partially working application is not. Warranty violation is corrected in the mechanism that provides it, not by repeated checks with consumers.

## 1. Purpose and boundary of product

AppTraverse is a library framework for applications with stored object state, partial graph load, typed changes, and independent views across platforms. The library does not define a consumer's business model, root class, number of screens, or root identifier. The window directory is an example of use, not a mandatory part of any application.

Consumers describe their logical objects, Events, initial distillable graph, source subgraphs for copying, and composition of library components. Connecting AppTraverse headers and CMake modules should provide one common mechanism for launching, publishing, saving, and restoring. It does not involve copying hundreds of lifecycle lines, individual sidecar images, native message routing, and flow management from an example.

Target platforms – Windows, macOS, Linux, Android, iOS/iPadOS, Web and **Headless** (same object graph and model runtime without a mandatory window system) They retain the meaning of objects, events, identities, versions, user state and resources. Windows view, process start, window cycle, page view and physical backend storage belong to the platform layer; Headless executes the model and storage without native controls.

The current product — **local Functional Prototype and Library Example**. Model network replication, SharedNode, SharedSyncRuntime, ACK protocols, presence, Æther network client and related transport are not included. Æther Objects refers to the object library used, not the requirement to connect the network. Model/UI local queue and thread synchronization are not network replication.

**Prototype assumptions:** it uses the right delivery and the right environment; the right files are available, read and write successfully. Disk errors, corrupted data, retry, recovery and emergency atomicity are not modeled or overgrown with additional checks. This does not exempt from the correct state preservation, cold load, object ownership and stream synchronization. All or nothing does not require a new transactional subsystem.

**The current binding principles are summarized in § 25.** The complete evolution of schemas (§13, §23), the delivery of additional resources (§21) and the compiled caches (§22) describe the directions of development; without a separate task, they remain DEFERRED. The current local rules - embedded BACKING/USER, origin, lazy and loading of the active language - are retained.

Receiving missing resources is a separate way to deliver canonical data. It does not synchronize the user model between devices and does not require Æther transport. Plugins, downloading someone else's executable code, universal EXE installation, security-hardening, recovery, and full emergency matrices do not define the architecture of this prototype.

The completeness of the architecture here means that its basic concepts are interoperable; it does not require all possible sources of resources, controls, migration patterns, or methods of compiling the cache to be implemented in advance; unused abstraction without a working consumer is not considered part of a ready-made library.

## 2. System of concepts and direction of dependencies

The architecture consists of areas of responsibility. Each area can take up several files or targets; the table does not prescribe a separate manager class for each row.

| The Domain | Liability | Not her responsibility |
| --- | --- | --- |
| Object base | Obj, identity, Domain, links, registration, serialization of layers | UI, network, application rules |
| Status and history | Node, Event, Commit/Apply, base, journal, replay | Creating native controls, executing externalities in Apply |
| Warehouse and supplies | USER, built-in base, constant states, layer resolution | Hidden download at Object Load |
| Runtime Model Models | Team queue, ownership of model Domain, agreed publications | Window cycle and direct control of native UI |
| Runtime Presentation | UI mirror, graph update, anchor and lifecycle presenters | Second Source of User Status |
| Components | Portable control models, composition, general actions | Knowledge of classes of a particular example |
| Platform backend | Native presenters, entry point, event loop, storage binding, packaging | New Semantics of Model and Events |
| Obtaining states | Delivery of a set of canonical objects and the moment of its readiness | USER replication and proprietary object format |
| Preparation of submissions | Converting canonical inputs into local data | Storage of a single copy of user history |
| Annex template | Connecting the listed mechanisms for a specific consumer | Fixed WindowCatalog root, ID, or business activities |

Object base does not depend on window APIs. State and history use object base. Model and headless play are independent of platform presenters. View reads model publications, not internal store of business session. Receiving resources returns the result to the model owner through a queue, but does not make UI calls from the workflow.

**Two opposite lines of communication:** user intent goes from native UI to model; published state goes from model to UI. Intent itself is not a confirmed state, and publication is not a command to re-apply Event.

**The boundary of two repositories.** Æther Objects provides `Obj`, `Domain`, object references, graph ownership, factories, layer serialization, and general metadata of the object domain `Node`, windows, presenter or business model AppTraverse `Node`/Events/base/journal/replay, canonical cloning operations on top of these mechanisms, model runtime, mirror, components and application template.

Links between libraries are anchored by an accurate dependency audit. While Æther patches within the AppTraverse are validated, they do not mean that the changes have already been published in the AppTraverse `aether-objects/main` or separately accepted by Æther's own tests.

## 3. Identity of the object and state version

The object is a logical entity, not the address of the C++ instance. The same state can be loaded into another process or Domain without changing the logical ObjId. Renaming a file, moving a class between libraries, and choosing another native backend should also not imperceptibly change the published identity.

| Concept | Exact value |
| --- | --- |
| ObjId | Identity of the instance in the application/Domain data area; not native handle |
| ClassId | Stable identity of a serialized class or hierarchy layer |
| S | A version of a serialized layer of a specific ClassId |
| Keyboard | Combination of ObjId, ClassId and S |
| Generation | Current revision of Node's materialized state for publication; not S or R |
| R | Logical delivery of data and behavior |
| E | Executable build for a specific platform/architecture |
| B | Integrated E number of the original delivery |
| Resource audit | Specific canonical content of a resource/state set |
| Recipe version | Method of obtaining a local derivative representation |

Schema and value differ. Changing the length of an already serialized vector is a new state of the same field, not necessarily increasing S. Adding a new separately readable field/layer is changing the circuit. The new application logic may require a new E/R while retaining all S.

The numerical value of ObjId does not specify the order of creation of the UI, the parental relationship or the place of the object in memory. ClassId is not a substitute for C++ RTTI in all arbitrary types: it is the identity of the registered type of object system.

Inherited parts are serialized by their own layers. An object can simultaneously have Obj/S0, Derived/S0, and Derived/S1. The coincidence of the number S does not make these layers the same: their ClassIds differ. The total system metainformation (including a reference to origin) belongs to the original Obj/S0 scheme and does not require adding a field to all application classes.

Identity is allowed in the context of Domain and the domain of the object. In different child domains, the same local ObjId is allowed. This does not allow independent instances to be glued together when transferring a clone to the target Domain `ObjectScope`Meta-information that must be stored during cold load.

## 4. Domain, links and time of life

`Domain` — It's the local context of instances and their storage. It allows logical identities into living objects. `DomainGraph` this is different levels: Domain lives with the session, and the bypass graph doesn't have to live the entire session.

`ObjPtr` it stores object identity and load semantics, and when it materializes, it stores a link to a living object. A valid link can go unloaded. The absence of a cached object does not prove the absence of stored data. A invalid link, local bytes of an unloaded object, and an as-yet-unreceived set of resources are three different states.

Applied relationships are expressed by typed `ObjPtr`, not numerical IDs with repeated search or restoration of a mandatory object. `ObjId` is used for identity, storage keys, link matching, and command addressing between Domain; it is not a ban on infrastructure IDs `operator bool` requires valid and loaded, so it does not serve as a universal sign of the existence of a link `Load()` and denotation materialize an existing object; the Secure/Declare/retry sequences do not replace them.

Multiple references to one ObjId within Domain denote a single logical instance. Aliases download should not create independent copies of the same entity, and model Domain and UI Domain contain different C++ objects even with the same ObjId: this is an intentional sharing of ownership between threads, not identity violation.

A reference to a historical object can be stored in the Event or base after it has been removed from the current UI graph `Domain::Find` it doesn't equal his participation in the current presentation. UI needs reachability through actual connections, not across the entire story.

Object operations require live Domain and live storage. Being able to securely remove a record from the registry when an object is destroyed does not allow it to be used once Domain is complete. Durable identity does not prolong the life of the C++ context. You cannot return the pointer from a function with a local Domain and then continue downloading / saving through it.

Ownership links are held for the duration of loading the associated graph and changing topology. A raw address from the base sub-entity field should not be used to restore an individual owner with an incorrect layout. An already received canonical ownership link from Domain is preferable to reconstructing the ownership at the base address.


`DomainGraph` contains the status of the current bypass, including the detection of repeat visits. For independent saving after download, a new instance of the graph is used in the current code. Reusing one bypass for unrelated operations is not an application contract. [C10]

**Domain hierarchy.** Searching for a living object first checks the local registry, then the ancestor; it doesn't look for children or neighboring domains. Local identity obscures the parental domain of the same name. Getting layers from the ancestor storage and finding the ancestor's living object are different operations: reading the parental bytes alone does not guarantee a common C++ instance. The reference area and object ownership must retain the necessary semantics of sharing.

Loaded `ObjPtr` receiver `id()`/`domain()` from the object; after `Reset` retains the identity and flags of the unloaded link. `ae::Obj::ptr` — `ObjPtr<Obj>`, eh `ae::Ptr<Obj>` — The Cached link is involved in the existing ownership; replacing it with a raw address is not an accepted optimization. Before the end of the temporary Domain, all transferred objects and connections must belong to the target context. Global and thread_local keepalive are not allowed to retain clones.

## 5. Types of state and the only source of truth

AppTraverse distinguishes data by meaning, not just by location. The same bytes in memory do not automatically become a user state.

| species | Owner and role | Is it possible to recover without losing user data? |
| --- | --- | --- |
| Canonical delivery | Immutable baselines and selected audit resources | from the relevant delivery, if it is retained/available |
| USER | Dynamic layers, settings, historical shots and Events | No, this is the user's own data |
| Live model graph | Materialization of the canonical state and USER in the session | Yes, from a preserved state; unsaved changes still exist only here |
| UI mirror | Consistent state projection for the UI stream | Yes, a new publication of the model |
| Compiled cache | Derivative bytes of a specific recipe and device | Yes, from a canonical source and the same compatible recipe |
| Runtime resources | Windows, View, DOM, GPU objects, subscriptions, mutex, queues | Recreated by means of runtime |

Constance refers to an instance, not a C++ type. One String can be a delivery translation, another a user text. One class of window can have a source template and dynamic instances created from it. All aliases of one object must see the same const/dynamic role.

A new set of constant states is not a custom editing of the old constant; it is published in the context of a specific delivery or component, after which the resolver selects the active bytes. The event must not change the supply constant "in place" for the sake of applying the update.

The UI mirror is not a portable user profile `presentation_loaded` the cache does not store a single copy of a line or image needed for replay. Each of these differences affects which links are bypassed and which data is stored.

Separately different **logic** and **localization**. Changing the selected page is a user action. Creating the native view of this page is a consequence of the presentation. Selecting a new resource can be an Event; downloading the already selected unchanged bytes to RAM is not required to create a new business event.

**One class of RAM storage, several independent instances.** USER, unpacked built-in BACKING and temporary buffers use conventional `ae::RamDomainStorage`. They have different roles and lifespans. One class does not mean one common storage object for model/UI or all sessions. USER in RAM is the accepted session state; mirror remains a separate graph. An intermediate additional USER session-overlay with its own flush algorithm is not needed.

## 6. Staff serialization and circumvention areas

Unified serialization is based on `DomainGraph`, object references, `Load/Save(Version<S>)` and `BinaryArchive`. The composition of the data is described by the object system, not by the parallel protocol of fields, lengths and offsets invented by the application.

This contract doesn't just apply to individual windows. Checkpoint, publications, replay package, delivery metadata, retrieval tasks, and cache metadata must also have a state-of-the-art serialized description `vector<byte>` an opaque payload of an image or an external native resource format is another concept: it is a resource data, not a hidden second serializer of a graph.

One system of serialization can have different **traversal**. For a permanent state, you need history, local connections, and origin. You need current fields and current topology for an interface. You don't want network replication to merge persistent and presentation scopes.

| The Domain | Composition | Which is ruled out |
| --- | --- | --- |
| LocalPersistent | Canonical Dynamics, Base/Journal, Origin and Local Persistent Links | Native handles, callbacks, temporary queues |
| MaterializedPublication | Current values, materialized relationships and data for UI mirror | Business History as Executable UI History, Network Entities |
| Set of delivery conditions | Exact object layers and metadata of their belongings | USER and runtime caches |
| replay package | Initial state, Events and fixed dependencies | Window resources and re-execution of external operations |

The meaning of S is given by a class. Saving a known layer doesn't delete other slots just because the current code doesn't read them. `ShouldSaveVersion` refers to the application policy of a particular class; the origin system link does not participate in the selection of the versioned/reflection path of heirs and should not unexpectedly suppress or replace them with Derived/S.

`CanonicalClone` transfers the current state without the history of the source; `HistoricalBaseSnapshot` it retains the desired materialized layers for independent base/replay `LocalPersistent` and `MaterializedPublication`. Temporary serialization buffer is acceptable for Clone, history and publication.

The USER file contains a regular layer table, tombstones, and scope metadata, written by a regular binary archive. Packing this table into one file does not create a second object format. Save in RAM and the physical record of the file are different boundaries.

The choice of the factory must take into account the actual classes of the layer, including the storage of ancestors. Unknown stored ClassId does not allow you to silently download only a known base class and declare the graph integral. Unknown class and a newer version of the S of a known class are different cases; library preservation of unknown versions does not cancel this contract.

## 7. Distillation and origin of initial values

For a portable WindowCatalog, the initial delivery has the same identity
on all platforms, the deterministic ID range only works internally
the graph is owned by Domain and inherited by a temporary child domain.
It also covers lazy objects and the original historical base
the normal allocation of the ID is resumed. the constants remain in the
BACKING; USER is not converted into a complete copy of the delivery for the sake of transfer.

Native C++ implementations of a single presenter contract record shared saved
identity and the same layers. One executable selects the implementation of the
It's not permission to ignore unknown classes: renouncing partial classes
loading remains mandatory.

In the current directory, the common model chain is `UiWindow → UiPresentedWindow →
UiDesktopWindow → CatalogWindow`The layer `UiDesktopWindow' keeps the opportunity
restore the desktop position of the same logical window, even when it
shown on Android/Web. Current client viewport and saved
desktop geometry differs. Page mode is defined by the event of the environment before the first
the change of platform does not destroy the state of another form of presentation.
Separate stored mobile/web heirs are needed only when there is an excellent
the semantics of the model, not because of the change of the native toolkit.

Distillation creates a complete initial graph: objects, persistent values, references, constants, regions and source subgraphs. Factories and builders set persistent fields explicitly. Load values come from layers, Clone values come from source. Constructor/in-class defaults don't recover missing business data. Useful runtime presenters don't carry business rules into them.

Runtime (handles, host/proxy, queues, locks, lifecycle counters) and conventional STL/RAII objects are initialized before use. The prohibition of hidden business initialization does not prohibit the secure initialization of runtime fields.

In a verified slice from November 10, a regular Windows Debug application built a clean graph each run and prepared delivery in mode `--distill-only`. Debug load-only consumers tested cold recovery. In the current WindowCatalog on Windows and Linux, the delivery author's CLI is singled out as individual exporters, and regular Debug is still building a fresh graph [current canon of application](ApplicationCanon.md) and [windowCatalog assembly targets](../window_catalog_build.md).

**MinSizeRel/release** the distiller, the starter graph builder, and the runtime-bootstrap do not link to the executable. The embedded supply header is the generated build input, not the user file, and not the requirement to create a separate runtime pack format.

For a Web/other cross-compilation, let’s say a host tool that prepares data for embedding, such as Emscripten. Target executable is not a running host tool. This does not confirm a device or platform that has not been received.

The full graph contains bytes of lazy parts. Runtime does not repair mandatory communications through Ensure/Declare/default. `InitializeRuntimeNode` normalization of the original graph is permissible in the construction and creation of a clone; repeated distillation of the user state during shutdown does not replace the usual Save.

## 8. Storage, USER and layer resolution

The object storage addresses the layer by `ObjId / ClassId / S`. The file path is not an object identity. BACKING contains immutable delivery; USER is its own dynamic layers, historical dependencies, deletions, and scope metadata. For an ordinary dynamic object, the USER layer is prioritized over BACKING/origin; the supply constants do not receive a body in USER.

**Current Windows Policy:** with a regular MinSizeRel-run one `user.bin` readable `ae::RamDomainStorage`. During file-saving operations, there is no USER. Close child window serializes the necessary data in RAM before uploading and stores lazy links. Only the completion of the application after the accepted model work saves the current graph in USER RAM and writes it in a single file. There is no background flush, reset from the destructor or write individual files to each layer/resize/move/Close.

Debug begins with an empty USER (§7) Preparing the initial delivery to Debug is another operation, not violating the ban on runtime recording of user status `user.bin` it assumes correct data and a regular I/O; it does not add format checks, migration, recovery, retry and emergency transaction subsystem; the result of a real open/read/write/archive is processed at the appropriate boundary and is not masked by a successful completion.

A conventional application USER can explicitly select numbered generations through
`LoadUserStorageSnapshot` and `SaveUserStorageSnapshot`. `user0.bin` containing
full state of preservation `userN.bin` native
the delta to the previous generation, and when you read, you pick the last generation
or specified by the calling code, the modified layer takes precedence over
`ObjId / ClassId / S`, The missing person is inherited from the previous generation.
Explicit deletion terminates inheritance. Object deletion label retains
the usual USER semantics on top of BACKING
of the last generation, the former `user.bin`.

The profile owner consistently saves generations. The record compares
transmitted RAM with an effective current state
a record of an unchanged generation leaves the file intact
the current or next generation publishes a single file through a regular atomic file
historical generations are available to read. The USER number is unrelated to
delivery version or class version. LOCAL is stored separately on the device.
SharedNode uses its own history and replication mechanism.

A local application without Shared Node can keep a joint history of USER and
LOCAL through `SaveStateSnapshot`, `LoadStateSnapshot` and `ListStateSnapshots`. Every knot
the tree fixes the ID of the parent and two separate native deltas to his condition.
The first node stores the original pair loaded in the usual way.
Both deltas are published by one atomic record
`local/snapshots/snapshot<N>.bin`. Selecting an old node and keeping it in
as a parent, it adds a new branch, and the node numbers determine the order
the path of recovery is determined by references to the parents.

When you open the node, the application restores both RAM batches to the first one
the error of reading any delta saves the current pair as a whole.
Without an explicit ID, the last node saved opens. The tree is stored
only USER exports staff transfers. Managed
Shared Node recovers from the last recorded control point
this includes the progress of SharedSync.

One file uses standard binary threads: object layer table, tombstones, scope metadata. Native resources, UI mirror, and temporary capture/publication buffers are not separate persistent sidecars. Returning the value to BACKING should update the existing USER override; the remote layer differs from the missing one so that Load does not resurrect the remote state.

`force_materialize` it controls the anchoring of the layer, not the forceful activation of the entire graph, and the historical base is maintained regardless of the current defaults. `DirectoryDomainStorage` it remains a standalone backend for library/compatibility tests; its presence does not make it the current USER backend of these Windows applications.

Platform save boundary is different from desktop shutdown: Android saves `Activity.onStop`, Web - when the page is moved to hidden / `pagehide`, iOS when native deactivation, and when the application is explicitly terminated. At these boundaries, an already accepted model work is performed and the same USER is stored through the model queue; normal gestures, Move/resize and child Close do not write files. Save by itself does not complete runtime, does not disassemble the UI mirror, and does not unload the presenters. Back from the background continues the same live model session. The regular life cycle does not equal an emergency termination without notification; verified scenarios are recorded in platform reports separately. The long-term evolution of supply remains delayed.

## 9. Lazy graph, reachability and unloading

Lazy loading keeps the logical graph complete, even when only a portion of it is present in memory; the link contains the identity and boot policy; the local storage contains the body; the optional resource not yet received on the device is a different state and should not be hidden downloaded in a normal Object Load.

Different operations require different achievability. One universal bypass of all fields without understanding scope doesn't work for UI, history preservation, and Clone at the same time.

| Bypass | What connections are important |
| --- | --- |
| Live performance | Current model relationships required by the displayed UI; no objects held only by history |
| Persistent-state | Data, links and history required to restore the session |
| Clone | Copyable closure, taking into account the role of objects and the boundaries of external links |
| Receipt set | Absent states of the selected resource and its dependence |
| Replay | Initial state, Events and historically fixed dependencies |

Having a cached-pointer can speed up the bypass, but it doesn't define its semantics. An unloaded dynamic child doesn't turn into an external shared constant, and an Event-held remote object doesn't become a live presenter. The fact that "object is in Domain" and the fact that "object is reachable from the current composition" cannot be substituted for each other.

A regular Save doesn't have to force a lazy graph to re-write existing bytes. Saving a link and saving her body are different actions. A full portable snapshot can include bytes of unloaded dependencies, but the fact of packing doesn't require them to be active in the application.

**Closing, unloading and removing are not synonymous.** Closing terminates the display. Uploading releases the materialization by storing the addressable data. Deleting changes the logical graph through the Event. The directory record can remain after the window is closed, and the historical link can remain after the entry is removed from the current list.

Having a local copy of a resource is also not equal to having a native view: an image can be retrieved but not decoded; a string can have serialized bytes but not be downloaded; a presenter can exist in a mirror but not yet be activated once the parent has loaded.

**Order unload:** save the still achievable private state of the presenter until the corresponding owner link is released; save the window with the lazy/unloaded link; then release the window. When Close, the record goes to the USER RAM session, not to the disk. Reopening before shutdown should restore geometry, private leaves and identity; shutdown/cold load is checked separately. Just hide/destroy HWND until the model is solved is not a universal Close business semantics.

## 10. Events and model changes

After distillation, loading or creating a prepared instance, the constant logical state changes through Events. The Native action is an intention. The model turns it into a typed transition, logs it and applies it to its state. The UI does not write values directly to the address of the model object.

`Event` — Serialized description of the transition with sufficient input data. `Node` — A logical entity whose history connects the source base, ordered Events, and the materialized state. Not every object is required to be a Node: a regular line or presentation description can change within the event of the owner of the Node without creating their own business journal.

Logical sequence: intention → preparation Event → Commit → entry in order of history → Apply → change of model material → notification runtime → publication. This is a sequence of responsibility, not a requirement of a network protocol or a separate class for each arrow.

Apply is determined by the Event and the anchored data. Current time, random selection, new random identity, the result of an external operation, and device information must enter the input data before application if they affect the reproducible result. Apply repeat must not create another window with another ObjId or re-access the server.

The creation of an object is also a transition. The prepared new subgraph may exist before Commit, but its addition to the live application graph and the corresponding values are described by Event. Replay uses the same identity and the same initial state, not the new generation of IDs. Removal / relinking also changes the topology through Events.

Runtime facts don't have to become business history. Progress downloads, creation of HWND, acceptance of UI publishing, reading from cache, and changing the local cached-pointer don't have to be a change in user-selected content. They may require publication of a submission, but not an Event for every technical action.

Derivative UI properties require explicit meaning. For example, the availability of the Open button can be inferred from having a choice. It should not become an independent second setting that another code changes to bypass the logical rule. The source of truth is the state of choice; the derivative materialization is updated in accordance with it.


## 11. Historical base, journal, persistence and replay

The basic invariant of history: **the historical base plus the ordered journal reproduces the current logical state**. It compares values and relationships, not the addresses of C++ objects. After downloading from storage, runtime should know which Events are already included in the materialized fields, so that the next Commit does not repeat the Apply tail already applied.

`Node::base` — It's not a current prefab, it's not updated with delivery defaults, its identity can be created in the USER and never exist in the original distillation, and if you replace the base with current defaults, the old journal will start calculating a different result.

Generation reflects the current materialization for the UI publication and does not require a separate persistent sidecar. The position of the tail already applied is the service state of replay. These should not be confused with the schema number or the fact that the journal is read from the disk.

A compact folds a valid story prefix into a new base and leaves an equivalent current state. It doesn't have to look like a new user action and enlarge the generation just by repackaging the story. If the current executable doesn't understand the saved layers or the meaning of the desired event, the unread tail isn't destroyed.

Complete compaction requires the new base to be preserved and the owner's connection to it. Partially restores the corresponding point, captures the new base, and replays the remaining tail `journal.clear()` and remodel the base without that semantics.

**Sources (slice 8c863bc, historically).** Separate `SerializePersistentModelSnapshot` sidecar `persistent_model_checkpoint.bin` they packaged layers, generations, and Node→base outside of conventional storage, which is decommissioned `SaveRoot`/`LoadRoot` through `IDomainStorage`: Canonical state, historical base, and journal are stored in serialized Node layers and related objects. [C06]

When properly restored, new Events continue the story, loading only the missing base layer `TryInsertEvent` this is a difference in recovery paths, not a reason to automatically come up with a new base from current values.

**The current application policy is immediate compaction.** After the usual supported Event, including changing the size and position of the window, the result is folded into base; runtime retention is zero Events. Journal, historical base, version guards and replay mechanisms remain in the library and tests for future shared nodes and playback of debug dumps. Unknown versions/events in library scripts are not destroyed for the sake of an empty log.

In capture/replay, time layers do not change the USER; mutable leaves the historical base should not be randomly edited by replay. Common non-conventional algorithms retain the choice of a static serialized layer and a typed time recovery state, particularly for localization.

## 12. Prefab, Clone and the origin of each node

Prefab is a common object, selected as the source of the copied subgraph. A separate fundamental type of Prefab or a specialized pointer for each field is not needed. The source can be a constant root of the delivery or an already created dynamic instance.

Clone copying **canonicality**, A copy of the last persistent snapshot is another operation. The difference is significant: a user could modify an instance and then create a copy of it before Save.

Each dynamic node of the copied circuit receives a new ObjId. The old→new time table is built once per operation. Two references to one source node must lead to one new node; the cycle is saved, not unrolled into an infinite tree. User fields randomly containing the same number are not object references and cannot be changed by binary byte search.

External const-referents remain common. Explicit copying of the constant itself as the chosen root creates a new dynamic root; nested constants are not copied by default. Classification is based on the role of a particular object and the copying boundary, not on the name of a class or a single loaded flag. If several daughter elements are to be independent dynamic instances, this should follow from the description of the original graph, not from random download.

For each cloned node, the **ancestral**. A child object should not have the origin of the root P just because it belongs to the same Clone. In the chain P→A→B→C, a stable original identity is maintained along each line of origin; there is no need to keep the entire chain of A and B forever.

Origin is a system lazy link. It doesn't make an instance a constant, it's not a native address, and it doesn't have to materialize the source in a normal Save or bypass. Body P doesn't copy to the USER along with that meta-information. The remap table remains the temporary structure of the operation, not the second permanent origin-registry.

For loaded nodes, snapshot takes the current state. Unloaded nodes need their addressable layers and the same closure semantics. Lack of cached-pointer is not a reason to leave a link to the old dynamic node. Lazy means that the necessary bytes and new connections can be prepared without having to activate all objects and presenters.

**History at Clone.** Copy starts **own** the log, historical base and source events are not transferred to copy; for each cloned Node, a new consistent base is created with the same stable origin as the owner. Subsequent Commit, Replay and cold LoadRoot rely on this new base.

**Automatic border.** The app doesn't transmit `boundary_ids`. An explicitly chosen root is considered the root of copying; internal connections lead to copies. When an external object of the parent domain/domain or constant object meets, a reference is retained without further copying its subgraph (`ObjectScope::is_constant`), there is no separate C++ `ConstObjPtr` the unloaded link is classified by the same stored metadata as the downloaded link.

Temporary child Domain provides access to external objects, but does not cancel the remap of internal identity, prevent collisions and terminate ownership in the target. Temporary automatically computed boundary table within the algorithm is permissible; manual list of exceptions from the application is not allowed. Runtime Clone does not need to save layers in the file USER for the sake of materializing the copy.

## 13. Evolution of an instance without live inheritance

Clone is a snapshot, not a permanent inheritance of all future defaults. Changing the original prefab does not have the right to silently rewrite the existing original layers of an instance. A new instance can get new initial values, and the old one retains its meaning and history.

Minimal supported evolution is layer-additive. When a new executable understands a new S, the instance first uses its own USER layer. If that new layer is missing, the source of the initial data is determined by origin and compatible delivery. The old S0s are not replaced, the individual fields are not arbitrarily merged, and the current altered state of the random dynamic ancestor is not selected.

Example: the original P has S0 with value=150. The instance A changed Event to 1601. The new delivery adds S1 with tag=252. A gets the missing S1, but its value remains 1601. If the user has already saved his own S1, it is he who has priority. Changing the defaults of the value field in P does not mean that A must return to the new default.

The historical base evolves separately. It only gets the missing layer by its own fixed origin; the old historical values are not replaced by the current values of the owner. Only then does the replay of the old Events remain reproducible. The source of the new base layers may coincide in logical origin with the owner, but the historical inputs differ.

This is a separate mechanism from the storage of the origin link (§12, Obj/S0): the link is part of the original schema of the object, and the appearance of the new S1 at the original prefab is the evolution of its state, which existing instances receive only until they have their own corresponding USER layer.


Read-only Load doesn't have to become a hidden migration record. Materializing a new S and creating a custom override are different actions. Re-update doesn't start initialization anew over an existing USER layer.

When downgrade, the old code reads and changes the layers it knows; new unknown slots remain available to the next new executable. E/R does not roll back user actions by copying the old profile on top of the current one. Nor can you discreetly change the semantics of the old Apply and call it compatibility just because the S0 format has been read.

Dynamic-source without stable origin does not automatically derive its origin from a temporary ObjId that can be removed. For the prototype described, the sources are clearly fixed in origin. A universal policy for an arbitrary dynamic source without it is not output from the API `CloneOptions::stable_origin` it is a limitation of the supported scenario.

## 14. Model runtime: queue, changes and publication

Model runtime owns the execution of operations on the model Domain. UI and work tasks convey intent, rather than being given the right to competitively change its graph. It is a local model of flow ownership; having shared process memory does not make access to objects arbitrarily flow-safe.

`ModelObjectProxy` the team's arguments cross the flow limit with values of sufficient lifetime. On the model thread, the target is resolved through Domain and the application method is invoked, which forms the Event. The captured UI pointer on the model Node or lambda, referring to the already destroyed local buffer, does not correspond to this boundary.

The Proxy command and the Event differ. The command is a runtime request to execute an application intent. The Event is a stored description of the accepted change. In the current local runtime, a method call can be transmitted to C++ callable; it is not a wire story format, nor is it a reason to serialize the member-function address into a replay packet.

Model runtime associates live Node with a notice of materialized changes. After Apply or any other permitted change in the imaginable state, it knows it needs to be published. Historical base shouldn't become a stand-alone source of live notifications: they can be replaced by compaction, and changing them doesn't equal a new user action.

The publishing channel has its own state of employment. Model work should not stop just because the UI still holds the previous image. New changes may accumulate, but the unread image cannot be overwritten. The next agreed publication reflects the actual result of the model. It does not mean the loss of Events: the magazine and the frequency of the frames displayed are different lines.

The "data published" event is called after the recording of the image is completed, not in the middle of the graph change. The UI reads the stable data without observing the individual model assignments. The number of publications does not have to coincide with the number of Events, and the structural publication does not have to be the minimum binary diff.


Primary `RequestStop` the new tasks are no longer accepted; the work already delivered in the current runtime is reworked, after which the management of the lifecycle applications is returned to save. You need to distinguish between the completion of the model loop and the completion of the entire application: persistence and destruction of Domain can still occur after the exit from the loop.

## 15. Interface mirror: a separate graph, not a shared memory

A UI mirror is a separate materialization of the current imaginable state. It has its own Domain, storage, and C++ objects available to the UI stream. Logical identity is saved for comparison with the model, but addresses, owners, and runtime resources vary.

Mirror solves several problems at once. It eliminates the need to block the model graph on each paint or native callback. It allows publication to be used as a consistent change of structure. It separates the native lifecycle from the loading of the business model. Finally, it gives the headless model the ability to work without a platform host at all.

**Mirror is not the second author of USER.** Its fields come from publications. The UI can change its own runtime view details — for example, native handle binding, local measurement cache, or activation counter — but constant tuning and logical value are returned to the model via Proxy/Event.

The same ObjId in the model and the mirror allows you to direct the action to the original object `ObjPtr` from a UI, you can transfer models as a live cross-thread link, identity and values are transmitted between contexts, and an object is resolved inside its Domain.

The mirror contains the current topology, not all objects ever seen in history. After deleting the list string, the Event can hold the old holder for replay; the holder must not automatically return to the UI. Once the window is closed, the model record may remain, but the native presenter ceases to be active. The historical base is not an additional window to be shown.

Initial publication is enough to create a mirror out of empty UI storage without reference to a live model Domain. It doesn't need to include all the lazy graph: you need the data of the current imaginable subgraph and the correct links. When a new site materializes later, the structural publication transfers its states and connection to the existing UI root.

In a UI, you don't replay a log for every frame. It takes on values and generations that have already been calculated. History omission is an essential contract: otherwise, the cost of a presentation would go up with the whole story and there would be a second run of business events.


The key implication is that serialization of a persistent model and publication of a mirror can use the same classes and regular mechanisms, but different scopes. One class does not mean the same content of all its materializations.

## 16. Application of publication and change of topology

Field-update changes the values of existing objects. Structural-update can add an object, replace communication, activate the lazy part, remove the current reachability or change the set of presenters. The same function “recreate everything” would hide these differences and lead to loss of native state, focus and unnecessary subscriptions.

During structural-apply, the objects undergoing the update must save the correct lifespan. Changing root links can temporarily remove the last owners, and the removed presenter still needs to perform native `OnUnload`. So object retention links refer to a normal lifecycle, not a protective "let it work somehow."

The correct boundary of application looks like this: the existing mirror is held; new states become available to its storage; objects and links are consistently updated; a new live graph is determined; the representation of remote nodes is stopped; new ones are activated; surviving presenters are notified of new values. The Native code should not receive an intermediate topology, where the parent has already disappeared, and the child is still used.

The serialization of files, the numerical ObjId and the order of native displays are independent. Parental native resource is needed before the child is activated; when released, the order is reversed. Existing objects can be updated on site so that their runtime bindings do not disappear with each new data.

Re-publishing does not create a second copy of subscriptions and a second window of the same active entity. `OnModelChanged` — Updating an existing submission, not repeating it `OnLoad`. Removing the link from the live graph does not destroy the canonical data still needed by the story or catalog.

If a UI image uses a generation or boundary of changes, this data is not mixed with the number S. Displaying a new revision of one circuit does not require registration of a new class. Full consistent publication can be simpler than the diff protocol and completely sufficient for the prototype.


The current-slice loader also has hydration re-passes and fallback diagnostic paths, which are not an architectural requirement for the publication format, but a fully consistent mirror and a correct lifecycle, rather than keeping a specific number of Load repeats.

## 17. Presenter and native lifecycle

Presenter connects the portable control description and the UI mirror data to the view. It doesn't have to be a Node and run its own business journal. The specific backend is responsible for native resources; the general part is for the meaning of the references and the relationship with the model.

Three levels must be distinguishable: control model; neutral description/logic presenter; native implementation. Application selects composition and action. Library provides native message routing, model proxy, localization and reused lifecycle. Platform presenter does not have to decide how WindowCatalog numbers new windows or which Event stands for Delete.

There is no "uberpresenter" who manually builds the entire UI, duplicates the state of components and executes application actions. One presenter serves its component; host organizes platform session and publication delivery. Window/List/Button remain shared library components with different native presenters.

In WindowCatalog, the desktop presenter excludes the content button from the existing prefab connection; mobile/Web presenter leaves it. The button model does not check the platform mode. This solution does not change the saved graph and does not replace the readiness of the mandatory parent.

| Phase | Data and action |
| --- | --- |
| Object Load | Serialized fields and connections restored; native window not yet created |
| Tethering | Presenter is linked to its mirror, host, and proxy; known dependencies |
| Activation | On the UI stream, native resources are created, the parent before the child |
| Update | The new publication is reflected in an existing native object |
| Deactivation | Subscriptions and resources are withdrawn, children before parents |
| Destruction of the object | Object materialization is released after a completed lifecycle |

Object Load doesn't have to create an HWND, JNI View, or DOM. Otherwise, simply reading a state from a headless test would suddenly become a window operation, and downloading a base for replay would suddenly become a historical interface display. For the same reason, a conventional object destructor doesn't replace explicitly closing a native view on the right stream.

Native handles, callbacks addresses, host links and status `presentation_loaded` portable can be layout description, element role, state binding, and geometry intent. Platform implementation should not change the published ClassId of the portable class just because of the choice of OS.

Parent dependency is a real part of the algorithm. The parent-first-child sequence doesn't equal retry after a window fails. The composition and activation ensure that the mandatory parent is ready before the dependent code is called. The consumer doesn't add the window-wasn't created test: the work path begins after the completed creation. The repeated null-check, fatal affirm in each Sync/handler parentcycle does not replace the lifecycle order. The necessary distinction between the unactivated and the already activated parent remains part of the algorithm.

**Initial position.** WindowCatalog uses OS placement; the stored position of the user instance is another state. Presenter reports the actual initial position and subsequent changes by events; screen workspace dimensions are also transmitted by the event. Location computation, including centering, refers to the model. Coordinates are iconic: negative values are acceptable. Monitor number, full-screen policies, and mobile/web hierarchy remain future tasks, not added to this example automatically.

In the queue, the selection/activation lines are addressed by the identity of the object, not by the obsolescent UI index. Native presenter checks the input index before sending a command. Between setting and execution, the goal can be deleted; membership verification in the current list is the real state of the queue, not the fallback for a broken graph.

## 18. Application template and session ownership

A template library is a ready-made set of mechanisms, not a single mandatory C++ template metafunction or a copy of a file `main`. The idea is that an independent consumer receives a standard lifecycle, specifying only its own content and a few integration points.

The application has a definition of root model, its Node/Event, distillation, prefab graphs, resource dependencies and UI composition. The library has a common way to download this data, restore history, run a model runtime, publish a mirror, connect a backend, and end a session.

| The consumer provides | The library provides |
| --- | --- |
| Root type and its logical identity | Domain/storage-composition and download |
| Registration of own classes | Single registration mechanism and application of layers |
| Primary graph and prefab | Build-time distillation/export and load the built-in database |
| Applied Events and Composition | queue model work, publication and UI mirror |
| Selection of supported backend | Native Lifecycle and Reusable Shell |
| Policy for Normal Ending of the Annex | Stopping Runtime, Preserving and Freeing Up Resources |

Startup release/load-only (normal Debug is described in §7): connect the code and registrations; determine the built-in supply and USER; download the model and its history; prepare the current imaginable subgraph; publish the initial state; build a mirror; activate presenters.

Normal shutdown: stop accepting new intentions; complete an already accepted model work; maintain the desired state; complete the model session; join its stream; remove the native representations of the UI and release the mirror. The specific release order of the model and UI should exclude callbacks in the already completed model; UI does not own its raw pointers.

Mobile saving is associated with a real lifecycle shell, not just the desktop closing event of the main window. The Web has session termination/suspension and browser persistence backend. The general contract of the saved state remains the same, although the call point is different.

The CMake connection should not assume that the AppTraverse is the root project. The paths of the library are allowed with respect to its modules; the consumer can have their own `CMAKE_SOURCE_DIR`. The generation and packaging system supports host-exporter and a separate target-runtime.


**Historical observation of implementation (U5.1, 8c863bc).** With the regular shutdown WindowCatalog and MinimalApp called `DirectoryDomainStorage::BeginSaveSession()` to save windows and objects, check `SaveSessionHadFailure()`; In case of an error, it was written in stderr through `WriteFatalStderr` and return the code `1` lifecycle after `JoinModelThread`. This is a description of existing code, not a requirement to add I/O error processing or such checks to new paths. Under a refined prototype contract, reading and writing are successful. This edition changes the document, does not cancel the U5.1 code, and does not declare a new run.

Both Windows users share the same `ApplicationModelRuntime`, `ApplicationUiSession`, `WinApplicationHost` the app provides root, model, Events, composition, and hooks. Its only class registration point is called once before the launch mode is selected; it allows the necessary dependency modules within it. `EnsureWindowCatalogGraphRegistration` the name of a single dot is not in itself a repair of a graph.

## 19. Common Components and Meaning of WindowCatalog

The UI component includes portable state, presentation description, and application action association. Having a library PushButton means that the consumer does not repeat native command routing, enabled-state display, read localized text, and send a model intention.

Application specialization sets an action, not becomes a second implementation of control. For example, Add causes a model action of creation; Open, selects/opens a logical object `WindowCatalog`, Native presenter also does not contain a relevant business rule.

The composition is stored as an object graph: the container has elements, the window is associated with the presenter, the presenter is associated with the data source, string/resource links and parental representation. One canonical link is not duplicated in several places for the convenience of platform code. The phrase "UiPushButton → presenter → localization" defines the division of responsibility, not the mandatory migration of an existing S0 when transferring a single field.

WindowCatalog shows a catalog of logical visual areas. Holder lives in the list regardless of whether there is an active native window. The window has identity, state, presentation description and user parameters. The selected list line is the model state; the focus of the native window can be a runtime presentation command, not a second copy of the selection.

**Uniform window order.** `window_order` it contains the identity of all open windows, including the main one, exactly once. Index 0 defines the active window; there is no separate active / page field stored. Opening and explicit activation move the window to the beginning, closing / removing it. Close the background window does not change the active one; after closing the active one, the next element is selected. Going forward / back selects the window in a stable order of the directory and activates it with the same mechanism. The model does not store the mobile / desktop mode. Desktop shows all windows, mobile / Web - a window with an index 0. N activation is transmitted through the active one; I can even refocus the model when I apply the Opencate.

Add creates an independent dynamic instance of the original subgraph and adds the Event entry. Open materializes the desired part and activates the display. Close takes the view and, if necessary, unloads the body, saving the record. Delete changes the topology of the directory; historical achievability is accounted for separately.

Geometry also has a number of meanings: the size of the content specifies the available layout area; the position of the free exterior frame is applied by the desktop shell; the order and active window are common to all platforms; the general model does not have to create fictitious desktop coordinates on the phone. If the parameters are intentionally stored, the native change reports them to the Event model, and the updated state is returned via the mirror.


MinimalApp serves as an independent minimum consumer, and its architectural value is the ability to build another application with its root without WindowCatalog files. It should not become a second framework code storage location.

In the current set of applications, the used Window/List/Button and localization remain. Unused Bitmap, EditBox and Label with their separate tests are removed by the user's decision. The library type does not return just because it can be written an isolated test. The clearly optional in-content Close button and the mandatory link inside the existing button are different cases.

The localization and the required slot are guaranteed by the preparation of the graph. The reader of the presenter does not check them for null or substitute empty text `UiString` with empty contents, as well as the template `Window {0}`; formatting is performed by the model/common application code. In the resident state, the active language remains, the other strings retain lazy identity and bytes.

## 20. The contract of seven platforms

Common are model, Events, canonical identity, origin, S layers, history, resource connections, and the meaning of user actions. The platform provides a way to display and link them to the system. "Only presenter platform-dependent" means there is no native logic in the model and components; entry point, event loop, backend storage, and packaging also objectively remain platform-based, but belong to the reusable adapter.

| Platform | Existing support in the repository | The meaning of the library backend |
| --- | --- | --- |
| Windows | `src/platform/windows`, `WinApplicationHost`, Win presenters, WindowCatalog | Native windows and controls; messages are sent to the common model via proxy |
| Linux | `examples/window_catalog/linux`, GTK3 presenters and hosts | Same composition and events via GTK, with no Win32 objects in the overall graph |
| macOS | `examples/window_catalog/macos`, AppKit/ObjC++ and SwiftUI content | Main UI environment and native representations in a common C++ model |
| iOS/iPadOS | `examples/window_catalog/ios`, UIKit/SwiftUI and Mobile Presenter | Pages/areas of the same model and platform lifecycle |
| Android | `examples/window_catalog/android/native`, JNI and native runtime | Native sheath bridge to general model; performances do not serialize JNI handles |
| Web | `examples/window_catalog/web`, DOM bridge, Emscripten and IDBFS | Browser UI, separate model work and local browser state |
| Headless | `tests/application_contract_headless_test.cpp`, `tests/application_model_runtime_test.cpp`, `tests/model_persistence_test.cpp`, `tests/window_catalog_headless_test.cpp` | Same DomainGraph and storage; model, Commit and replay without HWND/GTK/JNI/DOM; WindowCatalog chrome E2E via mirror/proxy (Debug win64, one machine) |

The table describes the available source supports, the unproven availability of one WindowCatalog on all systems, and the incompatibility of the stored native ClassId between the backend. The port of an old Surface example may contain a useful native implementation, but its product-specific graph, commands, and lifecycle do not automatically become a library template.

A Desktop window, a mobile page, and a browser bar can represent a single logical object; preserving identity and behavior is more important than trying to literally play Win32 multi-window on a phone, and the overall composition of controls should not branch out into six different business models.

Data generated on one platform does not require registration of native classes of this platform when read on another. Local implementation is selected after loading the portable description. Native ClassId can exist in a local view, but not be a mandatory foreign layer of the general application state.

Platform-based storage differences do not allow random paths and process handles to be serialized as constant cross-platform values. The path to the profile allows the backend; object keys and USER affiliation remain shared. Similarly, text or image transformation is local preparation, not changing canonical schema.

The assembly policy applies to all C++/ObjC++ translation units that exchange objects. You can't replace the target RTTI/exceptions ban with local flags of the same port or mix incompatible layout Debug/Release. Native-language bridges have their own ABI boundary; they don't turn C++ objects into a common mutable graph of two runtimes.

**The volume of the current inspection (November 10):** Windows and headless. The above platform source/old-slice testimonials do not confirm the performance of the other backends `06efdcb`. The maximum of common logic and a single application template remain the target contract of all platforms; new ports, restoration of their remote components and devices are not part of the current task.

## 21. Resource states and delivery: localization as an example

A resource is a normal canonical state with identity, revision and dependencies. Delivery makes its bytes available. Materialization creates an object. Preparation representation creates a local result. These are different operations; ordinary operations `Object Load` it stays local.

The receive manager works with a set of states that are not yet active in the live graph. Once all the necessary objects are received, the set becomes available resolver, and the selected view is switched by a coordinated operation on the model stream and one UI publication. Obtaining bytes of all dependencies does not mean eagerly activating all objects in the RAM. It is the boundary of a successful algorithm, not requiring transactions, signatures or crash recovery.

**Existing local contract:** the active language strings materialize. When switching, the selected language is loaded, the inactive strings are released by the regular Reset/upload, their links and canonical bytes are stored. All languages are not loaded for safety reasons; presenter does not substitute application strings in the absence of mandatory communication. This local path does not require the implementation of resource delivery.

**Localization is a concrete example of the same mechanism.** The object L has a vector of ordinary `ObjPtr<String>`. The new state of the same L adds a link: `[EN] → [EN, RU]`. With it comes the state of the new string RU. For multiple signatures, the full set of modified Ls and new strings is transmitted. Until it's ready, the old states and language are active. The extension of the vector changes the data, not automatically S. You don't need a second StringId-registry, a special ResourcePtr, or a separate translation format.

The user's choice of language is persistent-intention, variable Event. The language displayed is determined by the finished set. Receiving does not change the USER constants or write the event per chunk. The appearance of local bytes also does not have to increase R: if this exact optional set already refers to the selected delivery, downloading only makes it available.

The liner object is called `String` canonical encoding is UTF-8. For the code in question, existing code is sufficient `std::string utf8`; Native conversion is performed only in the presenter/backend, not in the model, Event or general localization. Renaming the C++ type does not change the published ClassId/S0. Constant wchar/UTF-16-cash strings is not included in the implemented path.

Changing the backing source does not automatically update the already cached object with the same ObjId. Activation of a new set should consistently update the desired materializations and mirror; you can not publish a new vector with links before the readiness of the row bodies. A detailed activation mechanism is not confirmed by the current code and is not replaced by a single change of the storage pointer.


## 22. Compiled cache and derivative representations

Compilation of the canonical state to cache — converting the data to a local optimized format. Examples: the prepared image for the device, the index of the canonical table, the processed font data. This is not a mandatory JIT compilation of executable code and not a snapshot of C++ objects with all addresses.

Chain of responsibility: development source → distillation → canonical states → local transformation → derivatives → runtime resource. USER and history follow a different chain: Event → materialized state → base / journal and saved layers. UI mirror is also not a permanent compiled cache.

| Composition of the cache key | Why should I |
| --- | --- |
| Identity/revision of the canonical source | One ObjId can have different states |
| Dependent inputs | Changing the font or table can change the result without changing the main object |
| Recipe and version | Another algorithm can produce a different output from the same data |
| Transformation parameters | The result depends on the actual configuration chosen |
| Output profile | Format, device and significant capabilities determine the suitability of the result |

Changing R by itself doesn't require destroying the entire cache unless the inputs and recipe have changed. Conversely, the same R doesn't guarantee the same result on a different output profile. Hash can identify the content, but it doesn't require the prototype to build a security infrastructure around each record.

We delete the cache if the original canonical data is available and a compatible converter is available. Deleting it does not delete the selected resource, user language, log or settings. The inaccessibility of the original package cannot be concealed by the statement “everything can be recovered from the cache”: the cache is not the only state archive.

Cheap or unserialized views can only live in runtime. You don't need to save the result of each conversion to a disk. Native handles, callbacks, JNI/Objective-C links, and GPU object identity are recreated when activation occurs and should not experience the process as valid values.

Serialized recipe configuration and cache metadata use an object system. If the output is its own AppTraverse data object, it also uses standard layers. An opaque external codec result is a payload, but not a cover for a self-written model format.

For Windows, a textual representation may have a UTF-16 form instead of a canonical UTF-8; this result belongs to the presentation/backend `String`, enter the "current encoding" field into the model, or incorporate WCHAR into a common format. In this prototype, a permanent string cache is a described contract, not an implemented feature.

Preparation of the resource does not block the model Apply with a hidden long operation. The work task returns the finished data to the owner, after which it uses a presentation. It does not require you to create a universal system of background tasks, a quota-manager or a set of empty cache interfaces.

Canonical data compression and compiled cache also differ. If LZMA is used, the individual layers/resources must remain addressable: reading one line does not require unpacking the entire graph. The codec changes the physical representation, not the meaning of S. The specific implementation of the indexed compression in the section in question is not declared ready.

## 23. Supplies, upgrades and kickbacks

Delivery combines data and behavior, but does not absorb USER. R, E, B, and S are independent. A constant change can produce a new R without a new class scheme; a change in logic requires a suitable E; a new dynamic S requires a read/write code and a specific source of initial values.

Built-in B allows the mandatory graph to run autonomously. Additional constant states are allowed relative to the explicitly selected R. Having a new packet file does not activate it, and the maximum directory number does not replace the delivery choice.

For a compatible chain, the applicable deltas of the selected R over the base B are used. The packet should not overlap the newer built-in base just because it lies next to it. The chain is determined by the release description, not by the mandatory presence of each whole number. The Logic-only release may not have a fictitious data delta.

Delta stores completely altered constant layers relative to the previous effective state. Example A→B→A requires the last record A, otherwise B will remain active. Delta does not contain USER, business journal or local compiled cache. Changing the composition of the optional set must also have a certain revision, and not a secret replacement of the old published bytes.

Changing R and updating an already materialized graph are separate aspects of activation. For logic and circuitry, a simple supported mode is a coordinated transition between sessions with a suitable executable. The resource set of a known schema can become active in a current session at the publishing boundary. There is no promise of arbitrary hot migration of all C++ objects.

Downgrade selects the appropriate code and supply, but saves one USER. Old applications change known fields, leaving unknown layers. Return to new E sees them again. rollback should not repeat already accepted Events or replace historical base with current defaults. If B of new E already contains later constants, it does not have to be able to depict any old R without a corresponding old build.

The minimum meaning of version support is not “all combinations are compatible”, but predefined transitions in which identity, USER priority, history and sources of new S retain the contract. Manifest in this sense is the usual serialized metadata of the composition and selected revisions; signatures, preflight of all incompatibility and recovery are not mandatory infrastructure of the prototype.


## 24. Headless-consumer and playback package

Headless is a mode of using the same model core, not a special copy of business logic. It creates Domain, loads the canonical/user state, executes Events and receives values without creating native windows. Presenter should not be a prerequisite for calculating the logical model.

The original checkpoint or base, the ordered log, the identity of the objects being created and the exact data on which the transitions depended are important for reproduction. Build ID/compatible code and the S used set the meaning of the interpretation. One text list "user clicked Add" is not enough if the repeat needs to get the same ObjId and connections.

A log dump is a functional operation to save a data object. It doesn't require a logger, a tracer, or telemetry. It's formatted by a regular object system; arbitrary text messages don't become a replay source.

Replay does not replay the externalities. If the Event contained the received data result, the result is reproduced with local dependencies. If the event only reflected the choice of language, the choice is reproduced, and not the hidden network. Runtime progress download and cache hit should not change the result of the business story.

A headless view may not create presenters at all, or use a really necessary neutral implementation to validate the overall presentation composition. It does not replace an unsupported native backend with an empty class that produces fictitious success.

Architecturally, two different scenarios are useful: one restores the state from the saved layers and continues with new Events; the other restores the base and loses the journal to get an equivalent graph. They can't be considered the same just because both processes ended with code 0.

For a functional example, a specific reproducible scenario is enough: a complete matrix of damages, different compilers, accidents at each point and all versions is not the content of this contract. The absence of such a matrix does not allow you to violate Apply determinism or hide that a particular replay has not yet been implemented.

## 25. Implementation rules and technical limitations

The following rules apply jointly; refinements to the current prototype do not override common ownership and history contracts.

1. **Holistic count.** Distillation, Load and composition provide mandatory fields/links prior to dependent use.There are no graph repairs, repeat Ensure and silent passes for consumers.
2. **All or nothing.** The error of having to download or create a native resource ends at the providing boundary; a partially activated application is not considered a success.
3. **Persistent defaults are clearly defined.** Model and Events fields are filled in by builders/event creator, Load or Clone; constructors/in-class defaults do not replace data. Runtime state is securely initialized prior to use.
4. **Real states remain conditions.** Lazy, closed, disabled, optional component, parent readiness, busy publication, and missing purpose do not equal a missing binding link.
5. **The model is the sole author of the state.** Native input goes through presenter/proxy/model/Event; model → mirror → presenter is published. There is no model circumvention for the sake of the interface.
6. **Thin presenters.** Native measurement/drawing and coordinate translation remain backend; applied behavior and layout solutions belong to the model.
7. **The general application template.** MinimalApp and WindowCatalog are independent library users; common/backend is independent of example.
8. **Registration one per app.** A single point is called once from an entry point and connects only the desired dependencies.
9. **Debug creates a pure graph.** A regular Debug does not read the old USER and prepares the initial delivery itself. A separate Windows exporter is not needed; explicit load-only test consumers are retained.
10. **The release is the consumer of the supply.** Distillation/builders are non-linking; CRT/STL/runtime are static. Native system DLLs are allowed. Checks for the absence of specific extra classes/modules, not just the size of the EXE.
11. **One RAM storage class.** USER, BACKING and scratch use independent instances of regular RamDomainStorage for their intended purpose; there are no additional session-store/flush managers.
12. **The USER file is on the save platform boundary.** Move/resize/child Close does not write files. Unload saves necessary layers in RAM; desktop shutdown, Android `onStop`, Web hidden / `pagehide` and iOS deactivation records the same thing `user.bin` (§8) Mobile deactivation/save does not require the completion of a live modeling session and review of the presenters.
13. **Unified serialization.** Objects, scopes, events, history and publication envelopes are described by standard object/binary serialization; there is no second manual graph format or mandatory sidecar.
14. **Ownership of the object system.** Domain/storage lives long enough; control links retain subgraphs. There are no global/thread_local keepalives to mask the wrong lifetime.
15. **Domains and Clone.** Local lookup, then ancestors; no sibling/child search. The clone has a new internal identity, saves aliases/cycles and external shared links. The app does not specify boundary_ids.
16. **Constancy of the instance.** Semantic metadata defines const/dynamic; C++-type pointer and loaded-flag do not replace this. Supply is not mutated by Events and is not copied by the body to USER.
17. **A full-fledged lazy count.** Unloaded is a non-missing object.Saving a link does not require activating the window or the entire associated graph.
18. **The story remains.** Runtime retention is zero, supported events are immediately terminated; base/journal/replay and library version guards are saved.
19. **Close/unload/delete is different.** The private presenter state is saved before the link is released, the window is stored with the lazy connection. Cold load and Open continue the same instance.
20. **Active language.** Mandatory localization without null/empty fallback; real empty string and text templates are permissible. After capture/replay, inactive languages are lazy again; temporary materialization within the operation is permissible.
21. **Placement through Events.** The operating system can select the initial position; the actual frame and work area are received by the event models. Signed/negative coordinates are acceptable; the calculation of the placement is not in the presenter.
22. **Headless is the same business model.** You need scenarios of a model without a window system and separate proxy/native route checks, when the subject of the test is this route.
23. **S0 prototype diagram.** Updates to old experimental profiles and application migrations are not supported.Library version mechanisms and their tests remain.
24. **Staff Wednesday.** There are no additional file/schema validation, recovery, retry, crash-atomicity and optional debugging tracing runtime.The results of real I/O/native/archive operations are processed at the boundary; the required fatal error message is not a separate tracer subsystem.
25. **Components used.** Do not hold remote Bitmap/EditBox/Label for the sake of hypothetical future consumers.
26. **Technical policy.** C++20, without compiler RTTI/exceptions. Persistent data is separated from handles, host, subscriptions and streams. Class formats and classification use an object system.
27. **Assembling.** By default, Windows Debug is incremental; MinSizeRel and other platforms are on-demand. Don't clean build/cache or download all dependencies just in case.
28. **The network and future mechanisms.** SharedNode/replication/network client is currently missing.History mechanisms are saved for future shared nodes and debug replay.Resource delivery, compiled caches, updates and advanced platform remain DEFERRED.
29. **Proof with scope.** Source audit, performed test, historical PASS and NOT RUN differ: correct the cause in the responsible layer; check the affected and similar boundaries. Doc-only change does not create runtime PASS.
30. **Publication of changes.** The work is in the feature branch; the main and the force-push require explicit instruction. The direct instruction of the user not to commit takes priority. You can't lose someone else's WIP or pass off a common architectural purpose as a platform acceptance.

For each discrepancy found, the rule, the specific source, the consequences and the test are fixed, and the canon is changed by decision, not to justify the current implementation.

## 26. Limits of actual implementation

The cutoff for this test — `06efdcb`, Windows WindowCatalog/MinimalApp and general/headless paths. [Conformity table and open finds](../validation/canon-conformance-2026-11-10.md) separates the code, the results of past runs and the limitations of the current check.

Previously confirmed acceptance: 82/82 Debug CTest; after the focus wait test correction, a separate Debug PASS; 17/17 MinSizeRel and three more native acceptances [last-minute](../validation/node-history-template-sharing-2026-11-10.md), MinSizeRel dimensions: Catalog 647 168 B, MinimalApp 569 856 B; acceleration from these dimensions does not follow.

For RAM USER, Debug, cloning, history, localization, registration and runtime, there is positive evidence in the scenarios listed.The audit also revealed deviations and the Æther boundary not covered by the test; these are listed separately.The general PASS tests do not prove the absence of any architectural defects.

Object dependence for the time being - pin `79283b6` plus 26 validated patches, self-publishing/accepting them in Æther and translating AppTraverse to a published SHA remain a separate step. Current local assembly uses a verified dependency tree via CMake override; this is not evidence of pure CI without substituting the source path.

New acceptance of other platforms/devices, universal evolution/rollback, resource delivery and compiled cache, SharedNode and production hardening are not announced. The existing supply-ID registry complements the semantic constant metadata for BACKING policy; its replacement remains a separate task, not a reason to return application boundary_ids.

## 27. Reference Scenarios for Understanding the System

### Press of the button

Native control communicates the action to its presenter. Presenter sends intent through `ModelObjectProxy`, Model runtime executes the application method in its Domain; it creates Event. Commit/Apply changes the model and generation. Runtime publishes the agreed current state. UI session applies it to its own graph and causes a native presenter update. There is no direct callback to the model field in this chain and no reapply to the UI.

### 27.2 Creation and closing of the window

Add gets a dynamic copy of the original subgraph with a new identity and node-specific origin. Event adds it to the directory. Publication transfers the new topology; UI materializes mirror objects and activates the native view. Close changes the logical open-state and removes the representation, but the holder and its persistent-data remain. Open again uses the same identity. Delete removes the link in the live directory; history can hold the object separately.

### 27.3 Retention and re-start

Lifecycle finishes the accepted model work, saves the dynamic layers and the desired history in USER RAM, then writes one user.bin; supply does not fall into USER. A normal MinSizeRel process loads embedded BACKING and this file into RAM. A regular Debug instead creates a blank graph (§7). Initial publication builds a fresh mirror. Native handles are created anew. The state does not depend on the addresses of the past process or the presence of compiled cache.

### 27.4 Receiving a Resource and Changing a Presentation (DEFERRED)

The model contains the chosen logical goal. Receiving prepares the missing set of states outside the active graph. Upon completion, the owner of the model is given the readiness of the entire set. The new states become locally solvable, the corresponding edition of the resource is activated, and the publication updates the mirror. Native presenter converts the canonical data into its format. Object Load does not perform the network, and the USER configuration does not turn into a supply object.

### 27.5 New layer and history playback (library contract; DEFERRED app updates)

A already has its own S0 and origin=P. The new code understands S1, which A does not already have. Resolver gets the initial S1 from the corresponding origin without changing S0. The historical base is completed independently of the current A. After a new Event, the original S1 is stored in the USER. Opening the same new code through Load or through base+journal should give an equivalent state. Return to the old code does not destroy the new layer.

These scenarios describe the meaning of the system, rather than a list of mandatory checks before each change, to distinguish the actual use of the architecture from manual bypassing, which visually produces a similar result.

In the 27.2 scenario, Close stores data in RAM; file entry occurs in 27.3. Scenarios 27.4–27.5 describe future/library contracts and do not extend the current acceptance of Windows applications.

## 28. Terms that should not be confused

| terminus | Significance in this document |
| --- | --- |
| Canonical count | Transferable Logical Data and Links Independent of Runtime Addresses and Native Handlers |
| Materialized model | Current computed state of the model in memory; may include unsaved changes |
| Supply | Immutable data of a particular delivery, including initial states and constants |
| USER | Dynamic user data and history, separate from supply and cache |
| Prefab | Selected subgraph source for Clone; not a specific type of each pointer |
| Origin | Stable reference to the source of the initial layers of a particular instance |
| Clone closure | Objects that are actually copied; defined by connections and roles, not just by cached fields |
| Remap | Temporary matching of original and new identities within Clone |
| Historical base | Initial state of a particular history, not current defaults prefab |
| Journal | Ordered Accepted Events and Their Object Dependencies |
| Checkpoint | Status and metadata sufficient for consistent model and history recovery |
| Publication | Consistent Presentation for a Different Local Context, Not a Business Team |
| UI mirror | A separate graph of the UI-flow obtained by the publication of the model |
| Presenter | Linking mirror data to view; not necessarily Node |
| Native backend | Platform presenters and system shell of the library |
| Distillation | Preparation of the reference graph and initial release data |
| Local Load | Materialization of already available canonical / USER-bytes |
| Obtaining states | Delivery of locally missing bytes of a certain set |
| Activation | Choosing a consistent set for real use, not the fact of downloading |
| Compiled cache | Deleted local data, source derivatives and recipes |
| Runtime resource | Resource of ongoing process/session; non-portable identity |
| Application template | Library composition of lifecycle and backend, used by independent applications |
| Headless replay | Reproduction of logical history without native UI and repeated externalities |

**Save vs file record:** object Save writes layers to the selected storage; with RAM USER, it is not a file operation. **One storage class vs. one instance:** a common RAM class allows for individual USER/BACKING/scratch. **Constant object vs const C++ access:** the general semantics of an instance is not determined by the type of C++ pointer.

## 29. Source map and basis of statements

**Historical slice map `8c863bc`.** The following C01–C24 are saved for reading previous design decisions; the wording “current”, old paths, patch numbers and observed limitations refer only to that section [audit `06efdcb`](../validation/canon-conformance-2026-11-10.md).

All of the links in this section are anchored in one SHA. They serve as a navigation to implementation, not a substitute for the rules outlined in the document. Prototype regulatory constraints and target contracts are fixed from the requirements of the project owner; they are not assigned the status of already written code.

**[C01] Runtime models.** `include/apptraverse/application_model_runtime.h`, `src/application_model_runtime.cpp`: queue `Post`, `RequestStop`, cycle `Run`, initial/structural publication, receipt of a copy of the publication. [Open implementation][C01].

**[C02] Addressing actions from UI.** `include/apptraverse/model_object_proxy.h`: ObjId, value arguments, target resolution in model Domain and no compiler RTTI. [Open the headline][C02].

**[C03] UI session.** `include/apptraverse/application_ui_session.h`, `src/application_ui_session.cpp`: separate RAM storage/Domain, initial publication download, structural-apply and presenters upload. [Open implementation][C03].

**[C04] Presenter.** `include/apptraverse/presenter.h`: differentiation of Object Load and presentation hooks, runtime-only communication, activation / unloading order. [Open the headline][C04].

**[C05] Node and history.** `include/apptraverse/node.h`: `Save`, `TryEnsureCurrentGeneration`, `TryRebuildFromBaseAndReplay`, `CaptureBaseStateInto`, `CompactJournalInto`, `CommitInto`. [Open the headline][C05].

**[C06] Serialization, publication and checkpoint.** `include/apptraverse/object_serialization.h`, `src/object_serialization.cpp`: scopes, graph bypasses, envelopes, `FinalizeUiNodeState`, presenter keepalive, persistent layers and base bindings. [Open implementation][C06].

**[C07] Identity and registration of classes.** `include/apptraverse/object_macros.h`: serialization name, ClassId, `base_`, registrar translation units and `EnsureObjectRegistration`. [Open the headline][C07].

**[C08] An initialization of the Node story.** `include/apptraverse/runtime_node.h`: creating a same-class base, owning through Domain, transferring notifier to live nodes only. [Open the headline][C08].

**[C09] System origin and lifetime of the object library.** `cmake/patches/aether-objects-origin-s0.patch`, `aether-objects-obj-layer-factory.patch`, `aether-objects-origin-layer-lookup.patch`, `aether-objects-domain-registered-objects.patch`: lazy origin in Obj/S0, boot Obj/S0 by factory `Obj`, Receiving missing layers by origin in the regular LoadVersion, registration of objects. [Open the origin patch][C09].

**[C10] Implemented by Clone.** `include/apptraverse/object_clone.h`, `src/object_clone.cpp`: single-object snapshot, injection of layers under the new ID, separate load/save rounds. [Open implementation][C10].

**[C11] Publication channel.** `include/apptraverse/publication_channel.h`: producer/published/consumer slots, copying publications, current ByteSink/ByteSource. [Open the headline][C11].

**[C12] Distillation.** `include/apptraverse/distill.h`: `FinalizeDistilledGraph`, `StabilizeDistilledPersistentSnapshot`, `SaveDistilledRoot`, `LoadApplication`. [Open the headline][C12].

**[C13] USER/BACKING.** `include/apptraverse/overlay_domain_storage.h`, `src/overlay_domain_storage.cpp`: supply IDs, writable overlay, compare-on-close and force_materialize. [Open implementation][C13].

**[C14] File storage.** `include/apptraverse/directory_domain_storage.h`, `src/directory_domain_storage.cpp`: key layer, writer commit, save-session, and instrumented paths of current code. [Open implementation][C14].

**[C15] General components and string data.** `include/apptraverse/ui/ui_push_button.h`, `ui_push_button_presenter.h`, `ui_localization_string.h`, `ui_string.h`: Control model, neutral presenter and UTF-8 payload. [Open a component catalogue][C15].

**[C16] Applied window model.** `examples/window_catalog/common/window_catalog_model.h`, `window_catalog_model.cpp`: holder, selection, open-state, Add/Delete Events and current manual assembly of the new window. [Open implementation][C16].

**[C17] Song of WindowCatalog.** `examples/window_catalog/windows/window_catalog_graph.cpp`: Application buttons and the current dependence of the graph on native Windows presenters. [Open implementation][C17].

**[C18] Windows host.** `include/apptraverse/platform/windows/win_application_host.h`, `src/platform/windows/win_application_host.cpp`: model stream, publication delivery, proxy, loading/message host, join and UI session. [Open implementation][C18].

**[C19] Lifecycle applications.** `examples/window_catalog/common/window_catalog_lifecycle.cpp`, `examples/minimal_app/common/minimal_app_lifecycle.cpp`: runtime bootstrap, checkpoint download and regular save. [Open WindowCatalog Lifecycle][C19].

**[C20] Composition of libraries.** `CMakeLists.txt`, `cmake/aether_version.cmake`, `cmake/apptraverse_compile_policy.cmake`: core/UI composition, nine patches, pinned Æther Objects and compilation policy. [Open CMake][C20].

**[C21] Platform source.** `examples/window_catalog/{linux,macos,ios,android,web,mobile}`: native supports of the old Surface example, not automatic proof of the general WindowCatalog. [Open an example catalogue][C21].

**[C22] Web configuration.** `examples/window_catalog/web/CMakeLists.txt`: Emscripten, DOM-bridge exports, IDBFS and present exception flags. [Open CMake][C22].

**[C23] Local materialization and native text.** `src/ui/ui_localization_string.cpp`, `src/platform/windows/win_ui_push_button_presenter.cpp`: local load/upload string and conversion at the Windows boundary. [Open localization][C23].

**[C24] Embedded and delivery composition.** `include/apptraverse/embedded_distilled_domain.h`, `src/embedded_distilled_domain.cpp`, `src/distilled_domain_export.cpp`, `src/distilled_supply_package.cpp`, `cmake/apptraverse_embed_distilled_supply.cmake`: Layer records, root/supply IDs, backing installation and export. [Open an embedded API][C24].

**The outer frontier of knowledge.** The document does not state new results from CTest, launches on other platforms, benchmarks or cache experiments. The meaning of the target architecture is separated from the presence of its specific implementation. When reading another SHA, the observed details of the source may differ; the contracts themselves do not change automatically following an accidental code change.


[C01]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/src/application_model_runtime.cpp
[C02]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/model_object_proxy.h
[C03]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/src/application_ui_session.cpp
[C04]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/presenter.h
[C05]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/node.h
[C06]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/src/object_serialization.cpp
[C07]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/object_macros.h
[C08]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/runtime_node.h
[C09]: https://github.com/apptraverse/apptraverse/blob/integration/unified-application/cmake/patches/aether-objects-origin-s0.patch
[C10]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/src/object_clone.cpp
[C11]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/publication_channel.h
[C12]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/distill.h
[C13]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/src/overlay_domain_storage.cpp
[C14]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/src/directory_domain_storage.cpp
[C15]: https://github.com/apptraverse/apptraverse/tree/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/ui
[C16]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/examples/window_catalog/common/window_catalog_model.cpp
[C17]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/examples/window_catalog/windows/window_catalog_graph.cpp
[C18]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/src/platform/windows/win_application_host.cpp
[C19]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/examples/window_catalog/common/window_catalog_lifecycle.cpp
[C20]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/CMakeLists.txt
[C21]: https://github.com/apptraverse/apptraverse/tree/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/examples/window_catalog
[C22]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/examples/window_catalog/web/CMakeLists.txt
[C23]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/src/ui/ui_localization_string.cpp
[C24]: https://github.com/apptraverse/apptraverse/blob/8c863bcd2904f2d918255b57cdf5d4c8bde1cbbf/include/apptraverse/embedded_distilled_domain.h
