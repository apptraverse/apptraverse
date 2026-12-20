# Calendar conformance

Calendar uses the [application canon](../../docs/architecture/ApplicationCanon.md),
the [UI architecture canon](../../docs/architecture/UIArchitectureCanon.md),
the [UI component canon](../../docs/architecture/UIComponentCanon.md), and the
[UI behavior contracts](../../docs/architecture/UIBehaviorContracts.md).

## Application and UI architecture

- The platform supply builders link the windows, layouts, controls, locale, and
  services needed by the initial graph. They author typed references to event
  and row prefabs. Calendar resolves those references on demand and initializes
  each clone before commit or attachment. Registration covers the types needed
  to restore the graph and journal. See the [prefab contract](../../docs/architecture/PrefabAndClone.md).
- Calendar applies business and UI state changes through Events on the model
  thread. The provider submits snapshots to the model. The model selects the
  next event, expires elapsed meetings, and publishes command availability and
  presentation state. Native shells and presenters apply that state and
  translate native input into commands.
- The ordinary and headless sessions use the same model. Provider failures map
  to explicit status while the model can still use a persisted calendar
  snapshot. Losing a required graph or platform resource fails the dependent
  session at its boundary.
- USER contains the calendar snapshot. LOCAL contains settings and window
  placement. The current supply uses the CalendarS0 profile on each desktop.
  Earlier experimental profiles remain outside this application's load path.
  The desktop profile API resolves native directories. OAuth
  credentials use the operating system's credential store. The shipping
  applications load embedded backing produced by separate distillation tools.

## Desktop behavior

- The model projects the active language into the UI. Static labels and choice
  labels materialize the selected translation on demand.
- Windows and GTK use AppTraverse window, text, list, and selection presenters
  with application-owned desktop integration. macOS uses SwiftUI with native
  window and menu integration. The Google transport on macOS uses URLSession.
- The calendar list stores its first visible index and meeting occurrence in
  LOCAL. When earlier rows expire or appear, a view Event keeps the meeting in
  place. The list follows its beginning when the user scrolls to the top.
  Window restoration uses
  device-local geometry and monitor state on platforms that expose them.
  On Wayland, the compositor controls absolute position and stacking.
- Native verification covers the implementation's appearance, placement, and
  restore paths. A live Google session and a physical multi-monitor setup are
  separate from fixture coverage.

## Verification

Run the calendar tests with CTest using the `calendar_headless` and
`calendar_native` labels. The headless tests exercise the production model and
provider boundaries. The desktop model test restores one profile's USER with
another profile's LOCAL, expires an earlier meeting offline, and checks a
second cold restart. Native fixtures use isolated profiles and synthetic
events to test UI and cold restoration. Build and verify the shipping
`MinSizeRel` executable or app bundle separately. See the
[build instructions](README.md).
