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
4. Stage updates before activation. Keep the active release usable until the
   required supply and executable are ready. Keep BACKING, USER, and LOCAL
   under their normal ownership rules. Define recovery when activation fails.
5. Define rollback as a supported state transition. The previous release
   reopens a compatible saved snapshot or follows the declared compatibility
   procedure. Preserve semantic meaning during migration. Test interruption,
   retry, activation, restart, and rollback, including a user-state change
   between update and rollback.
6. Enable synchronization only when the application replicates state. Direct
   integrations with an external API use that service's adapter.

[UpdateLab](../update_lab.md) is the repository's managed-delivery reference.
