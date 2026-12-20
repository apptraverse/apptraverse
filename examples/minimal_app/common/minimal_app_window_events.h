#ifndef APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APP_WINDOW_EVENTS_H_
#define APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APP_WINDOW_EVENTS_H_

#include <array>
#include <cstdlib>
#include <set>
#include <vector>

#include "apptraverse/event_for.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_localization_string.h"
#include "apptraverse/ui/ui_push_button.h"

namespace apptraverse::example::minimal {

namespace minimal_event_prefab_ids {
inline constexpr ae::ObjId::Type kTable = 0x07A10016u;
inline constexpr ae::ObjId::Type kOpenDetail = 0x07A10017u;
inline constexpr ae::ObjId::Type kCloseDetail = 0x07A10018u;
inline constexpr ae::ObjId::Type kViewport = 0x07A10019u;
inline constexpr ae::ObjId::Type kDesktopEnvironment = 0x07A1001Au;
inline constexpr ae::ObjId::Type kTitle = 0x07A1001Bu;
inline constexpr ae::ObjId::Type kSelection = 0x07A1001Cu;
inline constexpr ae::ObjId::Type kButtonEnabled = 0x07A1001Du;
}  // namespace minimal_event_prefab_ids

class MinimalPresentationState;

class MinimalOpenAuxiliaryWindowEvent
    : public EventFor<MinimalPresentationState, MinimalOpenAuxiliaryWindowEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::minimal::MinimalOpenAuxiliaryWindowEvent",
      MinimalOpenAuxiliaryWindowEvent, Event, 0)

 protected:
  MinimalOpenAuxiliaryWindowEvent() = default;

 public:
  explicit MinimalOpenAuxiliaryWindowEvent(ae::ObjProp prop) : EventFor{prop} {}
};

class MinimalCloseAuxiliaryWindowEvent
    : public EventFor<MinimalPresentationState, MinimalCloseAuxiliaryWindowEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::minimal::MinimalCloseAuxiliaryWindowEvent",
      MinimalCloseAuxiliaryWindowEvent, Event, 0)

 protected:
  MinimalCloseAuxiliaryWindowEvent() = default;

 public:
  explicit MinimalCloseAuxiliaryWindowEvent(ae::ObjProp prop)
      : EventFor{prop} {}
};

class MinimalViewportEvent
    : public EventFor<MinimalPresentationState, MinimalViewportEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::minimal::MinimalViewportEvent",
      MinimalViewportEvent, Event, 0)
 protected:
  MinimalViewportEvent() = default;
 public:
  explicit MinimalViewportEvent(ae::ObjProp prop) : EventFor{prop} {}
  std::int32_t width;
  std::int32_t height;
  std::int32_t dpi;
  bool requires_single_page;
  AE_OBJECT_REFLECT(AE_MMBR(width), AE_MMBR(height), AE_MMBR(dpi), AE_MMBR(requires_single_page))
};
class MinimalDesktopEnvironmentEvent
    : public EventFor<MinimalPresentationState, MinimalDesktopEnvironmentEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::minimal::MinimalDesktopEnvironmentEvent",
      MinimalDesktopEnvironmentEvent, Event, 0)
 protected:
  MinimalDesktopEnvironmentEvent() = default;
 public:
  explicit MinimalDesktopEnvironmentEvent(ae::ObjProp prop) : EventFor{prop} {}
  std::int32_t dpi;
  AE_OBJECT_REFLECT(AE_MMBR(dpi))
};

class MinimalEventPrefabs : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::minimal::MinimalEventPrefabs", MinimalEventPrefabs,
      ae::Obj, 0)

 protected:
  MinimalEventPrefabs() = default;

 public:
  explicit MinimalEventPrefabs(ae::ObjProp prop) : Obj{prop} {}

  MinimalOpenAuxiliaryWindowEvent::ptr open_detail;
  MinimalCloseAuxiliaryWindowEvent::ptr close_detail;
  MinimalViewportEvent::ptr viewport;
  MinimalDesktopEnvironmentEvent::ptr desktop_environment;
  ui::SetUiLocalizationSlotUtf8Event::ptr title;
  ui::SetUiListSelectionEvent::ptr selection;
  ui::SetUiPushButtonEnabledEvent::ptr button_enabled;

  AE_OBJECT_REFLECT(AE_MMBR(open_detail), AE_MMBR(close_detail),
                   AE_MMBR(viewport), AE_MMBR(desktop_environment),
                   AE_MMBR(title), AE_MMBR(selection), AE_MMBR(button_enabled))

  template<class D> void Load(ae::Version<0>, D& d) {
    d(base_, open_detail, close_detail, viewport, desktop_environment, title,
      selection, button_enabled);
  }

  template<class D> void Save(ae::Version<0>, D& d) const {
    d(base_, open_detail, close_detail, viewport, desktop_environment, title,
      selection, button_enabled);
  }
};

void EnsureMinimalAppWindowEventsRegistration();
MinimalEventPrefabs::ptr DeclareMinimalEventPrefabs(ae::Domain& domain);
std::array<ae::ObjId::Type, 8> const& MinimalEventPrefabIds();
std::vector<ae::ObjId> MinimalSupplyConstantIds();
std::set<ae::ObjId> MinimalSupplyConstantIdSet();

template<class T>
ae::ObjPtr<T> CloneMinimalEvent(ae::Domain& domain,
                               ae::ObjPtr<T> MinimalEventPrefabs::* member) {
  auto table = DeclareMinimalEventPrefabs(domain).Load();
  if (!table) {
    WriteFatalStderr("fatal: MinimalApp event prefab table load failed\n");
    std::abort();
  }
  auto prefab = (*table).*member;
  auto loaded = prefab.Load();
  if (!loaded) {
    WriteFatalStderr("fatal: MinimalApp typed event prefab load failed\n");
    std::abort();
  }
  auto result = CloneCanonicalRoot(*loaded->domain, *loaded, domain,
                                   {.stable_origin = prefab.id()});
  if (!result) {
    WriteFatalStderr("fatal: MinimalApp typed event prefab Clone failed\n");
    std::abort();
  }
  return ae::ObjPtr<T>{result.root};
}

}  // namespace apptraverse::example::minimal

#endif  // APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APP_WINDOW_EVENTS_H_
