# AppTraverse UI behavior contracts

These contracts complement the [UI architecture canon](UIArchitectureCanon.md)
and the [UI component canon](UIComponentCanon.md).

## Localization

Resolve required labels through the active language and allow intentionally
empty authored text. Load language resources on demand and release inactive
resources when their consumers finish. Temporary materialization for an
operation can retain the original lazy references afterward. Keep canonical
strings separate from platform text representations.

## UI state and window placement

Author distinct LOCAL model objects for device-owned UI state before
distillation. Their fields and persisted Events follow the
[application canon's storage ownership rule](ApplicationCanon.md). Restore
the full supported device state from LOCAL. This includes appearance
preferences, window visibility and state, size and position, preferred
monitor, and scroll position when the control supports restoration. Persist
the scroll position and its referent when both are needed to restore the
user's place.

Use the standard AppTraverse layout and platform window paths. Where applicable,
let the operating system choose initial placement. Treat actual geometry,
display topology, and work areas as device-local observations. Send them to the
model through Events when they change model state. Support negative coordinates,
display work areas, and DPI changes during monitor transitions. If a preferred
monitor is absent, use an available display for the session and retain the
original preference. Account for platform limitations on positioning.

## System appearance and accessibility

React to live display DPI, system text scale, light and dark appearance, and
high contrast. Apply appearance preferences and environmental observations
through standard model and presenter paths. Preserve readability and usable
controls during changes and after restoration. Verify any supported behavior
whose execution depends on native controls, the display server, or the
compositor.
