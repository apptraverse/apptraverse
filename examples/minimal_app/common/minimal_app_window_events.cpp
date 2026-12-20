#include "minimal_app_window_events.h"

#include "minimal_application.h"

namespace apptraverse::example::minimal {

APPTRAVERSE_REGISTER(MinimalOpenAuxiliaryWindowEvent);
APPTRAVERSE_REGISTER(MinimalCloseAuxiliaryWindowEvent);
APPTRAVERSE_REGISTER(MinimalViewportEvent);
APPTRAVERSE_REGISTER(MinimalDesktopEnvironmentEvent);
APPTRAVERSE_REGISTER(MinimalEventPrefabs);

void EnsureMinimalAppWindowEventsRegistration() {
  (void)&g_apptraverse_registrar_MinimalOpenAuxiliaryWindowEvent;
  (void)&g_apptraverse_registrar_MinimalCloseAuxiliaryWindowEvent;
  (void)&g_apptraverse_registrar_MinimalViewportEvent;
  (void)&g_apptraverse_registrar_MinimalDesktopEnvironmentEvent;
  (void)&g_apptraverse_registrar_MinimalEventPrefabs;
}

MinimalEventPrefabs::ptr DeclareMinimalEventPrefabs(ae::Domain& domain) {
  return MinimalEventPrefabs::ptr::Declare(ae::CreateWith{domain}
      .with_id(minimal_event_prefab_ids::kTable)
      .with_flags(ae::ObjFlags::kUnloadedByDefault | ae::ObjFlags::kUnloaded));
}

std::array<ae::ObjId::Type, 8> const& MinimalEventPrefabIds() {
  using namespace minimal_event_prefab_ids;
  static constexpr std::array ids{kTable, kOpenDetail, kCloseDetail,
      kViewport, kDesktopEnvironment, kTitle, kSelection, kButtonEnabled};
  return ids;
}

std::vector<ae::ObjId> MinimalSupplyConstantIds() {
  auto const& ids = MinimalEventPrefabIds();
  return {ids.begin(), ids.end()};
}

std::set<ae::ObjId> MinimalSupplyConstantIdSet() {
  auto const& ids = MinimalEventPrefabIds();
  return {ids.begin(), ids.end()};
}

}  // namespace apptraverse::example::minimal
