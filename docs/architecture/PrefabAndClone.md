# Prefab and Clone

This contract is part of the [AppTraverse application canon](ApplicationCanon.md).

## Authoring the supply

Distillation prepares the initial object graph and the prefab roots needed by
runtime creation paths that instantiate templates. A prefab is an ordinary
object selected as the root of a subgraph to clone. A source can also be an
existing runtime instance. Author the required internal links in the template
and declare ownership and constant scopes using the library's metadata.
Keep lazy references lazy. Attach the new instance to its required application
dependencies before dependent logic or presenters run.

Store typed references to prefab roots in the graph. Runtime code clones through
those references. The object system resolves an unloaded prefab when the
operation requires it. Explicit registration makes its type available to the
loader and retains the corresponding factory in the executable.

## Creating an instance

Use the library's Clone operation. Clone takes current canonical state,
including changes that remain in memory. Each copied dynamic object gets a
new identity. The operation remaps internal references so shared references
and cycles keep their structure. External references and nested constants
remain shared by default. A constant explicitly chosen as the clone root can
produce a new dynamic root. The library computes the boundary from ownership
and scope metadata, including for unloaded references.

Each cloned node retains its own stable origin as a lazy reference and starts
its own history from the copied state. The source journal stays with the
source. Runtime cloning does not require a write to the file-backed USER
profile.

## Event prefabs

Author application event prefabs in the supply. The event producer clones the
typed prefab reference, fills the fields for that occurrence, and commits the
new instance. The model applies that instance through its Event contract. A
journal records committed instances. It uses registration to restore the
instance type during load and replay.

## Evolving a prefab

This section applies to supply transitions explicitly covered by the
[versioning and distribution canon](DistributionCanon.md).

Existing instances retain their state and history when a later supply changes
the prefab defaults. When a compatible supply adds a new layer, an existing
instance's own saved layer takes precedence. If it has no such layer, resolve
the initial data through its origin and the compatible supply.
