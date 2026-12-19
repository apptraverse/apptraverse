#pragma once

#include "window_catalog_menu.h"

namespace apptraverse {

class SetIosCatalogSettingsPresentedEvent;

// The iOS-only reserve follows the common menu and platform chrome ranges.
inline constexpr ae::ObjId kIosCatalogSettingsPrefabsId{9900};
inline constexpr ae::ObjId kIosCatalogSettingsPresentedPrefabId{9901};

class IosCatalogUiState : public NodeFor<IosCatalogUiState, CatalogUiState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::IosCatalogUiState", IosCatalogUiState,
                          CatalogUiState, 0)
 protected:
  IosCatalogUiState() = default;
 public:
  explicit IosCatalogUiState(ae::ObjProp prop) : NodeFor{prop} {}

  bool settings_presented;
  AE_OBJECT_REFLECT(AE_MMBR(settings_presented))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, settings_presented); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, settings_presented); }

  using CatalogUiState::Apply;
  void Apply(SetIosCatalogSettingsPresentedEvent const& event);
  void BindSettingsEventPrefab();
  void SetSettingsPresentedFromUi(bool presented);

 private:
  // Rebound from the immutable iOS supply after every load. Keep S0 LOCAL unchanged.
  ae::ObjPtr<SetIosCatalogSettingsPresentedEvent> settings_event_prefab_;
};

class SetIosCatalogSettingsPresentedEvent
    : public EventFor<IosCatalogUiState, SetIosCatalogSettingsPresentedEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::SetIosCatalogSettingsPresentedEvent",
                          SetIosCatalogSettingsPresentedEvent, Event, 0)
 protected:
  SetIosCatalogSettingsPresentedEvent() = default;
 public:
  explicit SetIosCatalogSettingsPresentedEvent(ae::ObjProp prop) : EventFor{prop} {}
  bool presented;
  AE_OBJECT_REFLECT(AE_MMBR(presented))
};

class IosCatalogSettingsPrefabs : public ae::Obj {
  APPTRAVERSE_OBJECT(IosCatalogSettingsPrefabs, ae::Obj, 0)
 protected:
  IosCatalogSettingsPrefabs() = default;
 public:
  explicit IosCatalogSettingsPrefabs(ae::ObjProp prop) : Obj{prop} {}

  SetIosCatalogSettingsPresentedEvent::ptr set_presented;
  AE_OBJECT_REFLECT(AE_MMBR(set_presented))
};

}  // namespace apptraverse
