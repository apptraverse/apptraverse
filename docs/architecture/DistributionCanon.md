# AppTraverse distribution canon

Apply this canon alongside the [application canon](ApplicationCanon.md) when an application opts into managed distribution. The application must identify the Æther client or adapter and the distribution service client it uses.

1. Declare the distribution endpoint, client, delivery scope, and supported release transitions in the application composition.
2. Keep the transport adapter at the distribution boundary. The service client fetches release metadata and supply or executable artifacts. The application model owns update intent, observable progress, and activation decisions.
3. Stage updates before activation. Keep the running release usable until the new supply and executable are ready, and preserve the previous release for the supported rollback path.
4. Keep release-owned BACKING, portable USER state, and device-owned LOCAL state under their existing ownership rules. Define explicit schema and compatibility rules for upgrades and rollback. A previous version must open a compatible snapshot or follow the release's declared rollback procedure.
5. Preserve semantic meaning during migrations. A successful download or installation does not establish state compatibility.
6. Verify interruption, retry, activation, restart, and rollback on the supported release pair. Exercise a user-state change between upgrade and rollback and check the promised outcome.

[UpdateLab](../update_lab.md) is the repository's opt-in reference for this workflow.
