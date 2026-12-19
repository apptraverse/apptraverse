# AppTraverse application canon

Use this canon for new AppTraverse applications. Enable the [distribution canon](DistributionCanon.md) only when the application explicitly requires managed delivery, updates, or rollback.

1. Build a complete object graph with all required links before dependent code runs. During distillation, author the initial graph and prepare the supply prefabs for runtime instances created from templates. Follow the required [Prefab and Clone contract](PrefabAndClone.md) when authoring or instantiating prefabs.
2. Check required operations at their boundary and report failures with their cause. Stop the affected operation immediately. If the failure prevents a valid application session, fail startup or end the session. Continue in an offline or optional mode only when the application explicitly supports that state. Once the object system has established its graph, prefab, and Clone guarantees, rely on them in dependent code. Treat a missing required link as an invariant violation. Avoid repeated validation, silent skips, and fallback objects for required dependencies.
3. Set persistent defaults explicitly in the supply builder, loader, or event producer.
4. Represent real lifecycle states, including lazy, closed, disabled, and waiting for a parent.
5. Keep the model authoritative. After initial construction or load, change model state only by applying Events on the model thread. Route UI commands through a presenter and the model proxy. Publish the result to the UI mirror.
6. Keep presenters thin. They translate platform input, measure content, and apply the published projection. Business decisions belong in the model.
7. Use the common application host, sessions, layout, and controls. Library code stays independent of individual examples.
8. Register the required types at the application entry point.
9. Use a fresh graph for ordinary Debug runs. Produce the distilled supply with a separate build tool target invoked by the build system. Use a dedicated test executable for fixture controls and persistence tests.
10. Build the shipping MinSizeRel executable as a consumer of its embedded distilled supply. Its entry point takes no application arguments and contains no argument parser, distillation mode, or fixture switches. Verify the build composition and artifact size.
11. Use separate ordinary RAM stores for USER, LOCAL, and BACKING according to their ownership.
12. Persist portable business state in **USER**. Persist device-owned UI state in **LOCAL**, including local appearance preferences, window placement, monitor choice, and scroll position, when those values are intended to survive restarts. Resolve their directories automatically through the platform's standard per-user storage locations. Keep transient UI state and native handles in runtime. Apply the platform's standard lifecycle persistence boundary.
13. Use native AppTraverse serialization for the graph, snapshots, and Events. Platform credential stores own credentials such as OAuth refresh tokens.
14. Keep graph and native resource lifetimes explicit.
15. Preserve Domain ownership and reference identities. Use the library's Clone contract for new instance identities.
16. Treat BACKING as the authored supply. Define mutable and constant objects through the library's ownership metadata.
17. Preserve lazy references without forcing unrelated windows or subgraphs to load.
18. Preserve the base, journal, and replay contract. Retention may be zero where the model supports it.
19. Distinguish hiding, unloading, and deleting. Reopening a retained window continues the same instance.
20. Resolve required localized labels for the active language. Keep inactive resources lazy where supported.
21. Use standard window placement, system settings, and layout paths. Native geometry and display observations become model Events where applicable.
22. Build and run a separate headless test target for the application. Exercise business rules, model Events, and applicable state save and restore through the real model and session without starting a native UI. Verify native input and presentation separately with targeted UI tests.
23. Start prototypes with an explicit S0 schema. Define compatibility and migration when the application requires they be supported.
24. Handle real platform, storage, and service failures at their boundaries. Execute side effects in every build configuration.
25. Reuse AppTraverse components and presenters when they meet the application's requirements. Generate missing components and presenters in the project's own component library, following the same model and presentation contracts. Contributors can propose reusable implementations for inclusion in AppTraverse. Add platform or service capabilities when the task calls for them.
26. Follow the library's C++20 build profile and object system. Keep platform types at the native boundary.
27. Build Debug incrementally by default. Build other configurations when requested and verify the actual artifact.
28. Include synchronization and distribution clients only for explicitly enabled features. Direct access to an external API uses that API's own service boundary.
29. Record what was verified and under which conditions. Exercise the affected behavior before claiming it works.
30. Work on the assigned branch and publish according to the repository's integration instructions.

In a build prompt, say: “Build this application using the AppTraverse application canon.” Specify the business behavior and acceptance tests. Standard window and persistence behavior comes from the canon.
