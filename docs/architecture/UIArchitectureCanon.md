# AppTraverse UI architecture canon

This canon extends the [application canon](ApplicationCanon.md) for applications
with an interface.

1. The model owns application state and decisions. Native input becomes a
   command. Changes to domain and UI model state follow the Core Canon's Event
   contract.
2. The UI mirror receives published state and has its own graph and lifecycle.
   Presenters read the mirror and submit commands through the model proxy.
3. Presenters translate between the platform and the model. They translate
   input, report measurements and observations, and apply published state.
   Application decisions remain in the model.
4. Presentation follows the model lifecycle. An ordinary publication updates
   the existing presentation and preserves its identity. The model decides
   when a window is hidden, unloaded, or removed.

See the [UI component canon](UIComponentCanon.md) for authors of controls,
presenters, and platform adapters. See the [UI behavior contracts](UIBehaviorContracts.md)
for localization, UI state restoration, window placement, system appearance,
and accessibility.
