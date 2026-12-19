# AppTraverse UI component canon

This canon applies to authors of controls, presenters, and native adapters.
Follow the [UI architecture canon](UIArchitectureCanon.md) and the relevant
[UI behavior contracts](UIBehaviorContracts.md).

1. Use the shared model, presenter, command, publication, and layout
   interfaces. Reuse library components when they meet the application's
   requirements. Native platform APIs provide measurement, rendering, and
   input. Keep platform types in the native adapter.
2. Give native resources explicit owners. Acquire handles and subscriptions at
   defined lifecycle boundaries and release them when their presentation ends.
   Repeated publications update live controls without recreating their windows
   or duplicating subscriptions.
3. Develop missing controls and presenters in the application's component
   library using the same AppTraverse contracts. Cover the platforms that the
   application targets.
4. Propose reusable components through the library's contribution process.
   Components accepted into AppTraverse must support Windows, Linux, macOS,
   Android, iOS, and WebAssembly. Their model and Events must also work in
   Headless without native UI.
5. Verify the component's model, Events, and promised persistence in Headless.
   Verify native input, rendering, and lifecycle on supported backends. Cover
   restoration and environment changes when those are part of the contract.
