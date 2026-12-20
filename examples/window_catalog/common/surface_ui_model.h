#ifndef APPTRAVERSE_EXAMPLES_SURFACE_UI_MODEL_H_
#define APPTRAVERSE_EXAMPLES_SURFACE_UI_MODEL_H_
#include <functional>
#include <vector>
#include "apptraverse/client_local_state.h"
#include "apptraverse/node_for.h"
#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_presenters.h"

// The historical Surface library remains an independent versioning fixture.
// This S0 application composes the ordinary UI components and generic hosts.
namespace apptraverse::example::surface_ui {
class SurfaceApplication;
class SurfaceEventPrefabs;
void BindSurfaceEventPrefabs(SurfaceApplication&);
class SurfaceWindow;
class SurfaceAction : public NodeFor<SurfaceAction, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::Action", SurfaceAction, ui::UiPushButton, 0)
 protected:
  SurfaceAction() = default;
 public:
  explicit SurfaceAction(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(window_id), AE_MMBR(role), AE_MMBR(presenter))
  template <class D> void Load(ae::Version<0>, D& d) { d(base_, application, window_id, role, presenter); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, application, window_id, role, presenter); }
  ae::ObjPtr<SurfaceApplication> application;
  ae::ObjId window_id;
  std::uint32_t role; // 1001 Add, 1002 Remove this window, 1003 Language.
  ui::UiPushButtonPresenter::ptr presenter;
  void HandlePushButtonClicked() override;
  void QueueClickFromUi(ModelObjectProxy& proxy) const override;
  void CollectHistoricalCaptureLiveReferenceIds(std::set<ae::ObjId>& ids) const override { ids.insert(application.id()); }
};
class SurfaceWindow : public NodeFor<SurfaceWindow, ui::UiDesktopWindow> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::Window", SurfaceWindow, ui::UiDesktopWindow, 0)
 protected:
  SurfaceWindow() = default;
 public:
  explicit SurfaceWindow(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(number), AE_MMBR(actions))
  template <class D> void Load(ae::Version<0>, D& d) { d(base_, number, actions); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, number, actions); }
  std::uint32_t number;
  std::vector<SurfaceAction::ptr> actions;
};
struct SurfaceFactories {
  std::function<ui::UiDesktopWindowPresenter::ptr(ae::Domain&)> window;
  std::function<ui::UiPushButtonPresenter::ptr(ae::Domain&)> button;
};
class AddSurfaceUiEvent;
class RemoveSurfaceUiEvent;
class SelectSurfaceUiEvent;
class OrderSurfaceUiEvent;
class SurfacePresentationState : public NodeFor<SurfacePresentationState, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::PresentationState",
                           SurfacePresentationState, ClientLocalState, 0)
 protected:
  SurfacePresentationState() = default;
 public:
  explicit SurfacePresentationState(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(current), AE_MMBR(order))
  template <class D> void Load(ae::Version<0>, D& d) { d(base_, current, order); }
  template <class D> void Save(ae::Version<0>, D& d) const { d(base_, current, order); }
  ae::ObjId current;
  std::vector<ae::ObjId> order;
  void Apply(SelectSurfaceUiEvent const&);
  void Apply(OrderSurfaceUiEvent const&);
};

void RequireSurfaceS0Shape(std::uint32_t shape);
struct SurfaceResources {
  ui::UiLocaleSettings::ptr locale;
  ui::UiDeviceState::ptr device;
  ui::UiLayoutDefinition::ptr definition;
  ui::UiLocalizationString::ptr add_label, close_label, language_label;
  AE_REFLECT_MEMBERS(locale, device, definition, add_label, close_label, language_label)
};
class SurfaceApplication : public NodeFor<SurfaceApplication> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::Application", SurfaceApplication, Node, 0)
 protected:
  SurfaceApplication() = default;
 public:
  explicit SurfaceApplication(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(windows), AE_MMBR(presentation), AE_MMBR(next_number), AE_MMBR(v1), AE_MMBR(resources))
  template <class D> void Load(ae::Version<0>, D& d) {
    std::uint32_t shape{};
    d(base_, shape);
    RequireSurfaceS0Shape(shape);
    d(windows, presentation, next_number, v1, resources);
    BindSurfaceEventPrefabs(*this);
  }
  template <class D> void Save(ae::Version<0>, D& d) const {
    std::uint32_t const shape = kS0Shape;
    d(base_, shape, windows, presentation, next_number, v1, resources);
  }
  std::vector<SurfaceWindow::ptr> windows;
  SurfacePresentationState::ptr presentation;
  std::uint32_t next_number;
  bool v1;
  SurfaceResources resources;
  void CollectHistoricalCaptureLiveReferenceIds(std::set<ae::ObjId>& ids) const override {
    ids.insert(presentation.id());
    ids.insert(resources.device.id());
    ids.insert(resources.definition.id());
  }
  SurfaceFactories factories; // Runtime capabilities, never serialized.
  ae::ObjPtr<SurfaceEventPrefabs> event_prefabs; // Runtime BACKING binding, never serialized.
  std::function<void()> stop_when_empty;
  ae::ObjId focus_request; // One-shot model command intent, never replayed.
  void Add();
  void PerformAction(ae::ObjId window_id, std::uint32_t role);
  void Remove(ae::ObjId id);
  void Select(ae::ObjId id);
  ae::ObjId ActiveWindow() const;
  std::vector<ae::ObjId> WindowOrder() const;
  void SetOrder(std::vector<std::uint32_t> ids);
  void SwitchLanguage();
  void Apply(AddSurfaceUiEvent const&);
  void Apply(RemoveSurfaceUiEvent const&);
  static constexpr std::uint32_t kS0Shape = 0x53555330u;
 private:
  void CommitSelection(ae::ObjId id);
  void CommitOrder(std::vector<ae::ObjId> order);
};
class AddSurfaceUiEvent : public EventFor<SurfaceApplication, AddSurfaceUiEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::Add", AddSurfaceUiEvent, Event, 0)
 protected: AddSurfaceUiEvent() = default;
 public:
  explicit AddSurfaceUiEvent(ae::ObjProp p) : EventFor{p} {}
  AE_OBJECT_REFLECT(AE_MMBR(window))
  SurfaceWindow::ptr window;
};
class RemoveSurfaceUiEvent : public EventFor<SurfaceApplication, RemoveSurfaceUiEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::Remove", RemoveSurfaceUiEvent, Event, 0)
 protected: RemoveSurfaceUiEvent() = default;
 public:
  explicit RemoveSurfaceUiEvent(ae::ObjProp p) : EventFor{p} {}
  AE_OBJECT_REFLECT(AE_MMBR(window_id))
  ae::ObjId window_id;
};
class SelectSurfaceUiEvent : public EventFor<SurfacePresentationState, SelectSurfaceUiEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::Select", SelectSurfaceUiEvent, Event, 0)
 protected: SelectSurfaceUiEvent() = default;
 public:
  explicit SelectSurfaceUiEvent(ae::ObjProp p) : EventFor{p} {}
  AE_OBJECT_REFLECT(AE_MMBR(window_id))
  ae::ObjId window_id;
};
class OrderSurfaceUiEvent : public EventFor<SurfacePresentationState, OrderSurfaceUiEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::Order", OrderSurfaceUiEvent, Event, 0)
 protected: OrderSurfaceUiEvent() = default;
 public:
  explicit OrderSurfaceUiEvent(ae::ObjProp p) : EventFor{p} {}
  AE_OBJECT_REFLECT(AE_MMBR(ids))
  std::vector<ae::ObjId> ids;
};
class SurfaceEventPrefabs : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surface_ui::EventPrefabs", SurfaceEventPrefabs, ae::Obj, 0)
 protected:
  SurfaceEventPrefabs() = default;
 public:
  explicit SurfaceEventPrefabs(ae::ObjProp prop) : Obj{prop} {}
  AddSurfaceUiEvent::ptr add;
  RemoveSurfaceUiEvent::ptr remove;
  SelectSurfaceUiEvent::ptr select;
  OrderSurfaceUiEvent::ptr order;
  AE_OBJECT_REFLECT(AE_MMBR(add), AE_MMBR(remove), AE_MMBR(select), AE_MMBR(order))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, add, remove, select, order); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, add, remove, select, order); }
};
// Outside the established authored 1000..9999 sequence: adding these roots
// does not move any existing application/window/resource identity.
inline constexpr std::uint32_t kSurfaceEventPrefabsId = 0x793002;
inline constexpr std::uint32_t kSurfaceAddEventPrefabId = 0x793003;
inline constexpr std::uint32_t kSurfaceRemoveEventPrefabId = 0x793004;
inline constexpr std::uint32_t kSurfaceSelectEventPrefabId = 0x793005;
inline constexpr std::uint32_t kSurfaceOrderEventPrefabId = 0x793006;
inline constexpr std::uint32_t kSurfacePresentationId = 0x793007;
ui::UiLocalizationString::ptr MakeSurfaceLabel(ae::Domain&, Node&, std::string, std::string, int);
SurfaceWindow::ptr MakeSurfaceWindow(SurfaceApplication&, std::uint32_t);
ae::ObjId ApplicationId();
SurfaceApplication::ptr BuildSurfaceUi(ae::Domain&, SurfaceFactories, bool v1);
void PrepareSurfaceUi(SurfaceApplication&, SurfaceFactories);
int SaveSurfaceUi(SurfaceApplication&);
void EnsureSurfaceUiRegistration();
} // namespace apptraverse::example::surface_ui
#endif
