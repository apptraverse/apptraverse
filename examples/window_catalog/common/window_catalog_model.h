#ifndef APPTRAVERSE_WINDOW_CATALOG_MODEL_H_

#define APPTRAVERSE_WINDOW_CATALOG_MODEL_H_

#include <cstdint>

#include <vector>

#include "aether-miscpp/reflect/reflect.h"

#include "apptraverse/event_for.h"

#include "apptraverse/node_for.h"

#include "apptraverse/object_macros.h"

#include "apptraverse/presenter.h"

#include "apptraverse/ui/ui_desktop_window.h"

#include "apptraverse/ui/ui_list_container.h"

#include "apptraverse/ui/ui_locale_settings.h"

#include "apptraverse/ui/ui_localization_string.h"

#include "apptraverse/ui/ui_presented_window.h"

#include "apptraverse/ui/ui_push_button.h"

#include "apptraverse/ui/ui_push_button_presenter.h"
#include "apptraverse/ui/ui_layout_state.h"
#include "apptraverse/ui/ui_device_state.h"
#include "apptraverse/ui/ui_presenters.h"

namespace apptraverse {

namespace example::surfaces {

class CatalogCloseButton;

}  // namespace example::surfaces

class CatalogListContainer;

class WindowCatalog;
class CatalogEventPrefabs;
class CatalogPresentationState;
void BindWindowCatalogEventPrefabs(WindowCatalog& catalog);
void RequireWindowCatalogS0Shape(std::uint32_t shape);
void RequireWindowCatalogS0Links(WindowCatalog const& catalog);
void RequireCatalogPresentationS0Shape(std::uint32_t shape);

class WindowHolder;

class CatalogWindow;
class SetCatalogChildViewportEvent;

class CatalogWindow : public NodeFor<CatalogWindow, ui::UiDesktopWindow> {

  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surfaces::CatalogWindow",

                           CatalogWindow, ui::UiDesktopWindow, 0)

 protected:

  CatalogWindow() = default;

 public:

  explicit CatalogWindow(ae::ObjProp prop) : NodeFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(close_button), AE_MMBR(close_button_presenter))

  template <typename Dnv>

  void Load(ae::Version<0>, Dnv& dnv) {

    dnv(base_, close_button, close_button_presenter);

  }

  template <typename Dnv>

  void Save(ae::Version<0>, Dnv& dnv) const {

    dnv(base_, close_button, close_button_presenter);

  }

  // Close action and content presenter are linked by the portable window prefab.
  ae::ObjPtr<example::surfaces::CatalogCloseButton> close_button;

  ui::UiPushButtonPresenter::ptr close_button_presenter;

};

class SetCatalogChildViewportEvent
    : public EventFor<CatalogPresentationState, SetCatalogChildViewportEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::surfaces::SetCatalogChildViewportEvent",
      SetCatalogChildViewportEvent, Event, 0)

 protected:
  SetCatalogChildViewportEvent() = default;

 public:
  explicit SetCatalogChildViewportEvent(ae::ObjProp prop) : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(window_id), AE_MMBR(width), AE_MMBR(height), AE_MMBR(density_dpi))

  ae::ObjId window_id;
  std::int32_t width;
  std::int32_t height;
  std::int32_t density_dpi;
};

class WindowHolder : public ui::UiListRow {

  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surfaces::WindowHolder",

                           WindowHolder, ui::UiListRow, 0)

 protected:

  WindowHolder() = default;

 public:

  explicit WindowHolder(ae::ObjProp prop) : UiListRow{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(window_number), AE_MMBR(window))

  template <typename Dnv>

  void Load(ae::Version<0>, Dnv& dnv) {

    dnv(base_, window_number, window);

  }

  template <typename Dnv>

  void Save(ae::Version<0>, Dnv& dnv) const {

    auto const scope = detail::DnvSerializationScope<std::decay_t<Dnv>>::Get(dnv);
    if (!scope || (*scope != ae::GraphSerializationScope::LocalPersistent &&
                   *scope != ae::GraphSerializationScope::HistoricalBaseSnapshot)) {
      dnv(base_, window_number, window);
      return;
    }
    auto identity = window;
    identity.SetFlags(identity.flags() | ae::ObjFlags::kUnloadedByDefault | ae::ObjFlags::kUnloaded);
    dnv(base_, window_number, identity);

  }

  std::uint32_t window_number;

  CatalogWindow::ptr window;

};

class AddWindowCatalogEntryEvent;

class RemoveWindowCatalogEntryEvent;

class SetWindowCatalogSelectionEvent;

class SetWindowCatalogOpenEvent;

class SetWindowCatalogOrderEvent;

class SetWindowCatalogMainClientViewportEvent;

struct WindowCatalogTexts {

  ae::ObjPtr<ui::UiLocalizationString> label_add;

  ae::ObjPtr<ui::UiLocalizationString> label_open;

  ae::ObjPtr<ui::UiLocalizationString> label_delete;

  ae::ObjPtr<ui::UiLocalizationString> label_language;

  ae::ObjPtr<ui::UiLocalizationString> window_title_prefix;

  ae::ObjPtr<ui::UiLocalizationString> label_close;

  ae::ObjPtr<ui::UiLocalizationString> list_row_title_format;

  ae::ObjPtr<ui::UiLocalizationString> list_row_title_closed_suffix;

  AE_REFLECT_MEMBERS(label_add, label_open, label_delete, label_language,

                     window_title_prefix, label_close, list_row_title_format,

                     list_row_title_closed_suffix)

};

struct WindowCatalogButtons {

  ae::ObjPtr<ui::UiPushButton> add_button;

  ae::ObjPtr<ui::UiPushButton> open_button;

  ae::ObjPtr<ui::UiPushButton> delete_button;

  ae::ObjPtr<ui::UiPushButton> language_button;

  AE_REFLECT_MEMBERS(add_button, open_button, delete_button, language_button)

};

struct WindowCatalogPresenters {

  Presenter::ptr list_presenter;

  Presenter::ptr add_button_presenter;

  Presenter::ptr open_button_presenter;

  Presenter::ptr delete_button_presenter;

  Presenter::ptr language_button_presenter;

  AE_REFLECT_MEMBERS(list_presenter, add_button_presenter,

                     open_button_presenter, delete_button_presenter,

                     language_button_presenter)

};

struct WindowCatalogMainClientViewport {
  std::int32_t width;
  std::int32_t height;
  // DisplayMetrics.densityDpi on Android (160 = mdpi); 160 on Web/Desktop.
  std::int32_t density_dpi;

  AE_REFLECT_MEMBERS(width, height, density_dpi)
};

// Serialized snapshot of the catalog chrome graph. Kept as one reflected member
// on WindowCatalog so MSVC does not flatten a very wide AE_OBJECT_REFLECT list
// into an initializer nest that hits compiler limits (C1054).
struct WindowCatalogPersisted {
  std::uint32_t next_window_number;


  ae::ObjPtr<CatalogListContainer> list;

  CatalogWindow::ptr main_window;

  ae::ObjPtr<ui::UiLocaleSettings> locale;

  WindowCatalogTexts texts;

  WindowCatalogButtons buttons;

  WindowCatalogPresenters presenters;

  CatalogWindow::ptr window_prefab;

  // Shared child-window policy is owned by the catalog supply graph, even while
  // every child/prefab window is lazy. Cloned child layout states refer to this
  // same ancestor-owned definition instead of retaining a temporary Domain.
  ui::UiLayoutDefinition::ptr child_layout_definition;

  ui::UiDeviceState::ptr device_state;

  ae::ObjPtr<CatalogPresentationState> presentation_state;

  AE_REFLECT_MEMBERS(next_window_number, list, main_window, locale,

                     texts, buttons, presenters, window_prefab,
                     child_layout_definition, device_state, presentation_state)

};

class WindowCatalog : public NodeFor<WindowCatalog> {

  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surfaces::WindowCatalog",

                           WindowCatalog, Node, 0)

 protected:

  WindowCatalog() = default;

 public:

  explicit WindowCatalog(ae::ObjProp prop) : NodeFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(persisted))

  template <typename Dnv>

  void Load(ae::Version<0>, Dnv& dnv) {

    std::uint32_t shape{};
    dnv(base_, shape);
    RequireWindowCatalogS0Shape(shape);
    dnv(persisted);
    RequireWindowCatalogS0Links(*this);
    BindWindowCatalogEventPrefabs(*this);

  }

  template <typename Dnv>

  void Save(ae::Version<0>, Dnv& dnv) const {

    std::uint32_t const shape = 0x57435330u;
    dnv(base_, shape, persisted);

  }

  bool ShouldForceMaterializeLayer(std::uint32_t class_id, std::uint8_t version) const {
    return class_id == kClassId || Node::ShouldForceMaterializeLayer(class_id, version);
  }

  WindowCatalogPersisted persisted;

  // Runtime binding of the immutable BACKING entry point, rebuilt on Load.
  // Deliberately excluded from the portable S0 fields and reflection.
  ae::ObjPtr<CatalogEventPrefabs> event_prefabs;

  void CollectHistoricalCaptureLiveReferenceIds(
      std::set<ae::ObjId>& ids) const override {
    ids.insert(persisted.child_layout_definition.id());
    // A portable historical base retains the identity, never a copy of LOCAL.
    ids.insert(persisted.device_state.id());
    ids.insert(persisted.presentation_state.id());
    ids.insert(persisted.locale.id());
  }

  CatalogPresentationState& PresentationState();
  CatalogPresentationState const& PresentationState() const;
  WindowHolder::ptr SelectedHolder() const;
  std::vector<CatalogWindow::ptr> WindowOrder() const;
  WindowCatalogMainClientViewport const& MainClientViewport() const;
  void SubmitWindowFrameFromUi(std::uint32_t window_obj_id, std::int32_t x,
      std::int32_t y, std::int32_t width, std::int32_t height, bool restore);

  [[nodiscard]] CatalogWindow::ptr ResolveActiveWindow();

  [[nodiscard]] bool CanApply(AddWindowCatalogEntryEvent const& event) const;

  void Apply(AddWindowCatalogEntryEvent const& event);

  void Apply(RemoveWindowCatalogEntryEvent const& event);





  // Presenter -> model: main window client size changed. No-op when unchanged.
  void SubmitMainClientViewportFromUi(std::int32_t width, std::int32_t height,
                                      std::int32_t density_dpi = 160);

  void SubmitHolderChildWindowClientSizeFromUi(std::uint32_t window_obj_id,
                                               std::int32_t width,
                                               std::int32_t height,
                                               std::int32_t density_dpi = 160);

  // Native reports address the surviving catalog. Their child can close or
  // leave the catalog while the UI callback is queued on the model thread.
  void SubmitHolderChildWindowFrameFromUi(std::uint32_t window_obj_id,
      std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height,
      bool updates_restore_geometry);
  void SubmitWindowScreenFromUi(std::uint32_t window_obj_id,
      std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height);

  void SetWindowOrderFromObjIds(std::vector<std::uint32_t> ordered_ids);

  void ActivateWindow(CatalogWindow::ptr window);

  [[nodiscard]] std::vector<CatalogWindow::ptr> BuildWindowNavigationRing() const;

  void SubmitActiveWindowFromUi(ae::ObjId window_obj_id);

  void SubmitWindowNavigationFromUi(int delta);

  void AddWindow();

  void OpenSelected();

  // Indexed adapter retained for other platform ports/model callers.
  void OpenRow(std::size_t row_index);

  // Windows/headless UI commands carry identity, not an index into an older mirror.
  void SubmitSelectionByIdFromUi(ae::ObjId holder_id);
  void SubmitListScrollFromUi(ui::UiListScrollAnchor anchor);
  void OpenHolderByIdFromUi(ae::ObjId holder_id);

  void DeleteSelected();
  // Windows composition opts into reconciling LOCAL against the current USER
  // identities. Other adapters retain their existing lifecycle behavior.
  void EnableLocalWindowLifecycle();

  void NotifyChildCloseButtonFromUi(std::uint32_t window_obj_id);

  void UserCloseWindow(ae::ObjId window_obj_id);

  void SelectHolder(WindowHolder::ptr holder);

  [[nodiscard]] WindowHolder* FindHolderForWindow(ae::ObjId window_id);

  [[nodiscard]] WindowHolder* FindHolderForWindow(CatalogWindow const& window);

  [[nodiscard]] std::size_t RowIndexForHolder(WindowHolder const& holder);

  void OpenHolderWindow(WindowHolder& holder);

  [[nodiscard]] bool IsHolderWindowOpen(WindowHolder const& holder) const;

  void CloseHolderWindow(WindowHolder& holder);

  void MaterializeCatalogStrings(int language_index);

  void SubmitSelectionFromUi(std::size_t row_index);

  void OpenListRowFromUi(std::size_t row_index);

  void ClearPendingFocusWindow();

  void RefreshChromeButtonEnabledState();

  // Model-thread one-shot focus request (runtime-only); copied to UI on publish.

  CatalogWindow::ptr pending_focus_window;
  bool local_window_lifecycle_enabled{false};  // model runtime only

};

void SaveWindowCatalogPersistentSnapshot(WindowCatalog& catalog);

void RestoreLoadedCatalogWindows(WindowCatalog& catalog);

class CatalogListContainer : public ui::UiListContainer {

  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surfaces::CatalogListContainer",

                           CatalogListContainer, ui::UiListContainer, 0)

 protected:

  CatalogListContainer() = default;

 public:

  explicit CatalogListContainer(ae::ObjProp prop) : UiListContainer{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(catalog))

  template <typename Dnv>

  void Load(ae::Version<0>, Dnv& dnv) {

    dnv(base_, catalog);

  }

  template <typename Dnv>

  void Save(ae::Version<0>, Dnv& dnv) const {

    dnv(base_, catalog);

  }

  ae::ObjPtr<WindowCatalog> catalog;

  void HandleListRowActivated(std::size_t row_index) override;
  void HandleListRowSelectionChanged(std::size_t row_index) override;
  std::int32_t PresentationSelectionIndex() const override;

};

class AddWindowCatalogEntryEvent

    : public EventFor<WindowCatalog, AddWindowCatalogEntryEvent> {

  APPTRAVERSE_NAMED_OBJECT(

      "apptraverse::example::surfaces::AddWindowCatalogEntryEvent",

      AddWindowCatalogEntryEvent, Event, 0)

 protected:

  AddWindowCatalogEntryEvent() = default;

 public:

  explicit AddWindowCatalogEntryEvent(ae::ObjProp prop) : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(holder))

  WindowHolder::ptr holder;

};

class RemoveWindowCatalogEntryEvent

    : public EventFor<WindowCatalog, RemoveWindowCatalogEntryEvent> {

  APPTRAVERSE_NAMED_OBJECT(

      "apptraverse::example::surfaces::RemoveWindowCatalogEntryEvent",

      RemoveWindowCatalogEntryEvent, Event, 0)

 protected:

  RemoveWindowCatalogEntryEvent() = default;

 public:

  explicit RemoveWindowCatalogEntryEvent(ae::ObjProp prop) : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(holder))

  WindowHolder::ptr holder;

};

class SetWindowCatalogOpenEvent

    : public EventFor<CatalogPresentationState, SetWindowCatalogOpenEvent> {

  APPTRAVERSE_NAMED_OBJECT(

      "apptraverse::example::surfaces::SetWindowCatalogOpenEvent",

      SetWindowCatalogOpenEvent, Event, 0)

 protected:

  SetWindowCatalogOpenEvent() = default;

 public:

  explicit SetWindowCatalogOpenEvent(ae::ObjProp prop) : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(window_id), AE_MMBR(open), AE_MMBR(forget))

  ae::ObjId window_id;

  bool open;
  bool forget;  // explicit local Delete, never ordinary Close/import

};

class SetWindowCatalogOrderEvent
    : public EventFor<CatalogPresentationState, SetWindowCatalogOrderEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::surfaces::SetWindowCatalogOrderEvent",
      SetWindowCatalogOrderEvent, Event, 0)

 protected:
  SetWindowCatalogOrderEvent() = default;

 public:
  explicit SetWindowCatalogOrderEvent(ae::ObjProp prop)
      : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(ordered))

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, ordered);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, ordered);
  }

  std::vector<CatalogWindow::ptr> ordered;
};

class SetWindowCatalogMainClientViewportEvent
    : public EventFor<CatalogPresentationState, SetWindowCatalogMainClientViewportEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::surfaces::SetWindowCatalogMainClientViewportEvent",
      SetWindowCatalogMainClientViewportEvent, Event, 0)

 protected:
  SetWindowCatalogMainClientViewportEvent() = default;

 public:
  explicit SetWindowCatalogMainClientViewportEvent(ae::ObjProp prop)
      : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(width), AE_MMBR(height), AE_MMBR(density_dpi))

  std::int32_t width;
  std::int32_t height;
  std::int32_t density_dpi;
};

class SetWindowCatalogSelectionEvent

    : public EventFor<CatalogPresentationState, SetWindowCatalogSelectionEvent> {

  APPTRAVERSE_NAMED_OBJECT(

      "apptraverse::example::surfaces::SetWindowCatalogSelectionEvent",

      SetWindowCatalogSelectionEvent, Event, 0)

 protected:

  SetWindowCatalogSelectionEvent() = default;

 public:

  explicit SetWindowCatalogSelectionEvent(ae::ObjProp prop) : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(holder))

  WindowHolder::ptr holder;

};

class SetWindowCatalogListScrollEvent
    : public EventFor<CatalogPresentationState, SetWindowCatalogListScrollEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::surfaces::SetWindowCatalogListScrollEvent",
      SetWindowCatalogListScrollEvent, Event, 0)
 protected:
  SetWindowCatalogListScrollEvent() = default;
 public:
  explicit SetWindowCatalogListScrollEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(anchor))
  ui::UiListScrollAnchor anchor;
};

struct CatalogChildViewport {
  ae::ObjId window_id;
  WindowCatalogMainClientViewport viewport;
  AE_REFLECT_MEMBERS(window_id, viewport)
};

// This authored root owns device presentation state and every persisted Event
// that changes it. Links to portable objects retain identity only.
class CatalogPresentationState : public NodeFor<CatalogPresentationState, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::CatalogPresentationState",
                          CatalogPresentationState, ClientLocalState, 0)
 protected:
  CatalogPresentationState() = default;
 public:
  explicit CatalogPresentationState(ae::ObjProp prop) : NodeFor{prop} {}
  WindowHolder::ptr selected;
  std::vector<CatalogWindow::ptr> window_order;
  WindowCatalogMainClientViewport main_client_viewport;
  std::vector<CatalogChildViewport> child_viewports;
  ui::UiListScrollAnchor list_scroll_anchor;
  AE_OBJECT_REFLECT(AE_MMBR(selected), AE_MMBR(window_order),
                    AE_MMBR(main_client_viewport), AE_MMBR(child_viewports),
                    AE_MMBR(list_scroll_anchor))
  template<class D> void Load(ae::Version<0>, D& d) {
    std::uint32_t shape{};
    d(base_, shape);
    RequireCatalogPresentationS0Shape(shape);
    d(selected, window_order, main_client_viewport, child_viewports, list_scroll_anchor);
  }
  template<class D> void Save(ae::Version<0>, D& d) const {
    std::uint32_t const shape = 0x57434c30u;
    d(base_, shape, selected, window_order, main_client_viewport, child_viewports,
      list_scroll_anchor);
  }
  void CollectHistoricalCaptureLiveReferenceIds(std::set<ae::ObjId>& ids) const override {
    if (selected.id().is_valid()) ids.insert(selected.id());
    if (list_scroll_anchor.row_id.is_valid()) ids.insert(list_scroll_anchor.row_id);
    for (auto const& window : window_order) ids.insert(window.id());
  }
  bool ShouldForceMaterializeLayer(std::uint32_t class_id, std::uint8_t version) const {
    return class_id == kClassId || Node::ShouldForceMaterializeLayer(class_id, version);
  }
  void CommitPresentation(Event::ptr event) { CommitLocal(std::move(event)); }
  void Apply(SetWindowCatalogSelectionEvent const&);
  void Apply(SetWindowCatalogOpenEvent const&);
  void Apply(SetWindowCatalogOrderEvent const&);
  void Apply(SetWindowCatalogMainClientViewportEvent const&);
  void Apply(SetCatalogChildViewportEvent const&);
  void Apply(SetWindowCatalogListScrollEvent const&);
};

// Called before presenter discovery on both the model and the UI mirror.
void PrepareWindowCatalogPresentation(ae::Obj& root);

namespace example::surfaces {

// Child-window Close action. Defined here so CatalogWindow can
// own it as part of the window prefab graph.
class CatalogCloseButton : public ui::UiPushButton {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::surfaces::CatalogCloseButton",
                           CatalogCloseButton, ui::UiPushButton, 0)

 protected:
  CatalogCloseButton() = default;

 public:
  explicit CatalogCloseButton(ae::ObjProp prop) : UiPushButton{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(catalog), AE_MMBR(window))

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, catalog, window);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, catalog, window);
  }

  WindowCatalog::ptr catalog;
  CatalogWindow::ptr window;

  void QueueClickFromUi(ModelObjectProxy& proxy) const override;
  void HandlePushButtonClicked() override;
};

}  // namespace example::surfaces

void AssignInitialCatalogWindowBounds(CatalogWindow& window,

                                      std::uint32_t number);

void EnsureWindowCatalogModelRegistration();
// Common model schema used by all native and paged presentations.
void EnsureWindowCatalogDesktopModelRegistration();
// Native-menu consumers omit the separate in-content language action.
void EnsureWindowCatalogNativeMenuModelRegistration();

}  // namespace apptraverse

#endif  // APPTRAVERSE_WINDOW_CATALOG_MODEL_H_

