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

## Evolving a prefab

Existing instances retain their state and history when a later supply changes
the prefab defaults. When a compatible supply adds a new layer, an existing
instance's own saved layer takes precedence. If it has no such layer, resolve
the initial data through its origin and the compatible supply.
