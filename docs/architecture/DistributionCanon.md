# AppTraverse versioning and distribution canon

Apply this extension alongside the [application canon](ApplicationCanon.md)
for an explicitly assigned versioned release, managed delivery, or isolated
lifecycle experiment. Ordinary application prototypes follow the core S0
profile contract. A lifecycle experiment uses its own fixtures, profiles, and
entry points. Its compatibility and rollback scenarios apply only within the
declared experiment.

1. Define compatibility across executable versions, supply releases, object
   schemas, and persistent state. Declare which saved USER and LOCAL profiles
   each release or test fixture can open.
2. Preserve existing instances across supply evolution. A saved instance layer
   takes precedence. If a compatible supply adds a layer that the instance
   lacks, resolve its initial data through stable origin and the compatible
   supply. New prefab defaults apply to new instances. Preserve existing
   user state and history.
3. For managed delivery, identify the Æther client or adapter and the
   distribution service client. Declare the endpoint, delivery scope, and
   supported transitions in composition. Keep transport at the service
   boundary. The application model owns update intent, observable progress,
   and activation.
4. Publish a complete installable image for every supported release and target.
   Managed transitions use forward deltas with an exact base. Pin the target
   release, preset, manifest generation, and component identities for interrupted
   transfers. Use the full component when changing variant without an applicable
   forward delta. Keep transport decoding and prepared values separate from
   activation. Keep the active release usable until its replacement is ready.
5. Allow multiple immutable supply presets within the same release. A preset
   declares the variant and compatibility of each selected component. Preserve
   stable object references and schema compatibility across these variants.
   The distribution client sends the relevant device capabilities, effective
   resource constraints, portable user preference, and exact installed inventory.
   The service resolves a compatible selection and reports the required data,
   including executable replacement and the remaining download size.
6. Keep a portable preference in USER when it should follow the user. Resolve
   effective settings against the actual target capabilities and the installed
   supply. Key derived data on source identity and revision, conversion recipe
   version, and effective parameters that change the output. Installed ready-to-use
   representations belong to supply and are available independently of a disposable
   local cache. A type's recipe can run during staging or on demand. Keep long
   conversion off the model and UI threads and publish the replacement when ready.
7. Record the first installed release as the permanent lower bound for that
   installation. Roll back on the device using retained releases and compatible
   local state. A skipped intermediate release is not a rollback point. Keep
   the pre-trial executable and consistent USER and LOCAL until the candidate
   confirms health. For a deliberate return to a previously confirmed release,
   use the application's declared compatibility procedure and preserve current
   user changes where compatible. Test a failed trial and an intentional return
   after a user-state change, including offline operation and the lower bound.
   Replicated SharedNode history follows its own synchronization contract.
8. Keep publishing authorization separate from component delivery. Remote uploads
   use authenticated HTTPS. Prepare complete images, forward deltas, variants,
   and their metadata before atomically publishing the catalog. An interrupted or
   rejected upload leaves the visible catalog usable.
9. Enable synchronization only when the application replicates state. Direct
   integrations with an external API use that service's adapter.
10. Evolve SharedNode checkpoints by adding native object layers. Keep the
    serializer, class IDs, and existing layer layouts stable. Supply a default
    for an absent layer and keep all state needed by the older executable in
    layers it already knows. Check both directions using actual checkpoints
    and both executables before rollout. Keep the managed checkpoint format
    version when only native layers are added.
11. Test automatic rollback after Ready with an event committed by the
    candidate. The previous executable must open the latest compatible
    checkpoint and retain that event. Check that a client with a stale cache
    sees it exactly once, including after restart. If an executable cannot
    open the checkpoint format, keep the checkpoint and block direct rollback
    to that executable.

[UpdateLab](../update_lab.md) is the repository's managed-delivery reference.
