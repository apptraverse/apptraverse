#ifndef APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APPLICATION_H_
#define APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APPLICATION_H_

#include "minimal_app_controls.h"

#include "apptraverse/client_local_state.h"
#include "apptraverse/node_for.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/publication_serialization_scope.h"
#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_presenters.h"
#include "apptraverse/ui/ui_push_button_presenter.h"

namespace apptraverse::example::minimal {

struct MinimalMainPresenters {
  ui::UiPushButtonPresenter::ptr apply_button;
  ui::UiListContainerPresenter::ptr row_list;
  ui::UiPushButtonPresenter::ptr auxiliary_opener;

  AE_REFLECT_MEMBERS(apply_button, row_list, auxiliary_opener)
};

struct MinimalAuxiliaryPresenters {
  ui::UiPushButtonPresenter::ptr apply_button;
  ui::UiListContainerPresenter::ptr row_list;
  ui::UiPushButtonPresenter::ptr closer;

  AE_REFLECT_MEMBERS(apply_button, row_list, closer)
};

class MinimalApplication;

class MinimalAuxiliaryOpenerButton
    : public NodeFor<MinimalAuxiliaryOpenerButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::minimal::MinimalAuxiliaryOpenerButton",
      MinimalAuxiliaryOpenerButton, ui::UiPushButton, 0)

 protected:
  MinimalAuxiliaryOpenerButton() = default;

 public:
  explicit MinimalAuxiliaryOpenerButton(ae::ObjProp prop) : NodeFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(window_title), AE_MMBR(row_list), AE_MMBR(application))

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, window_title, row_list, application);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, window_title, row_list, application);
  }

  ui::UiLocalizationString::ptr window_title;
  MinimalAppList::ptr row_list;
  ae::ObjPtr<MinimalApplication> application;

  void HandlePushButtonClicked() override;
};

class MinimalAuxiliaryCloserButton
    : public NodeFor<MinimalAuxiliaryCloserButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::minimal::MinimalAuxiliaryCloserButton",
      MinimalAuxiliaryCloserButton, ui::UiPushButton, 0)

 protected:
  MinimalAuxiliaryCloserButton() = default;

 public:
  explicit MinimalAuxiliaryCloserButton(ae::ObjProp prop) : NodeFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(window_title), AE_MMBR(application))

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, window_title, application);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, window_title, application);
  }

  ui::UiLocalizationString::ptr window_title;
  ae::ObjPtr<MinimalApplication> application;

  void HandlePushButtonClicked() override;
  void QueueClickFromUi(ModelObjectProxy& proxy) const override;
};

struct MinimalAuxiliaryWindowState {
  ui::UiDesktopWindow::ptr window;
  MinimalApplyButton::ptr apply_button;
  MinimalAppList::ptr row_list;
  MinimalAuxiliaryPresenters presenters;
  MinimalAuxiliaryCloserButton::ptr closer;

  AE_REFLECT_MEMBERS(window, apply_button, row_list, presenters, closer)

  void KeepLinksLazy() {
    auto mark_lazy = [](auto& link) {
      link.SetFlags(link.flags() | ae::ObjFlags::kUnloadedByDefault |
                    ae::ObjFlags::kUnloaded);
    };
    mark_lazy(window);
    mark_lazy(apply_button);
    mark_lazy(row_list);
    mark_lazy(presenters.apply_button);
    mark_lazy(presenters.row_list);
    mark_lazy(presenters.closer);
    mark_lazy(closer);
  }
};

class MinimalOpenAuxiliaryWindowEvent;
class MinimalCloseAuxiliaryWindowEvent;
class MinimalViewportEvent;
class MinimalDesktopEnvironmentEvent;

ae::ObjId MinimalApplicationRootId();
ae::ObjId MinimalMainWindowId();
ae::ObjId MinimalPresenterId();
ae::ObjId MinimalPresentationStateId();
void RequireMinimalAppS0Shape(std::uint32_t shape);

void EnsureMinimalApplicationRegistration();

struct MinimalViewportState {
  std::int32_t width;
  std::int32_t height;
  std::int32_t density_dpi;
  bool hosted;
  bool single_page;
  AE_REFLECT_MEMBERS(width, height, density_dpi, hosted, single_page)
};

class MinimalPresentationState
    : public NodeFor<MinimalPresentationState, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::minimal::MinimalPresentationState",
      MinimalPresentationState, ClientLocalState, 0)

 protected:
  MinimalPresentationState() = default;

 public:
  explicit MinimalPresentationState(ae::ObjProp prop) : NodeFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(detail_open), AE_MMBR(viewport))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, detail_open, viewport);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, detail_open, viewport);
  }
  bool ShouldForceMaterializeLayer(std::uint32_t class_id, std::uint8_t version) const {
    return class_id == kClassId || Node::ShouldForceMaterializeLayer(class_id, version);
  }
  void CommitPresentation(Event::ptr event) { CommitLocal(std::move(event)); }
  void Apply(MinimalOpenAuxiliaryWindowEvent const& event);
  void Apply(MinimalCloseAuxiliaryWindowEvent const& event);
  void Apply(MinimalViewportEvent const& event);
  void Apply(MinimalDesktopEnvironmentEvent const& event);

  bool detail_open;
  MinimalViewportState viewport;
};

class MinimalApplication : public NodeFor<MinimalApplication> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::minimal::MinimalApplication",
                           MinimalApplication, Node, 0)

 protected:
  MinimalApplication() = default;

 public:
  explicit MinimalApplication(ae::ObjProp prop) : NodeFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(main_window), AE_MMBR(apply_button),
                    AE_MMBR(row_list), AE_MMBR(presenters),
                    AE_MMBR(auxiliary_opener), AE_MMBR(auxiliary),
                    AE_MMBR(presentation_state))

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    std::uint32_t shape = 0;
    dnv(shape);
    RequireMinimalAppS0Shape(shape);
    dnv(base_, main_window, apply_button, row_list, presenters,
        auxiliary_opener, auxiliary, presentation_state);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    auto auxiliary_links = auxiliary;
    auto const scope = detail::DnvSerializationScope<std::decay_t<Dnv>>::Get(dnv);
    if (scope && (*scope == ae::GraphSerializationScope::LocalPersistent ||
                  *scope == ae::GraphSerializationScope::HistoricalBaseSnapshot)) {
      auxiliary_links.KeepLinksLazy();
    }
    dnv(kS0Shape, base_, main_window, apply_button, row_list, presenters,
        auxiliary_opener, auxiliary_links, presentation_state);
  }

  ui::UiDesktopWindow::ptr main_window;
  MinimalApplyButton::ptr apply_button;
  MinimalAppList::ptr row_list;
  MinimalMainPresenters presenters;
  MinimalAuxiliaryOpenerButton::ptr auxiliary_opener;
  MinimalAuxiliaryWindowState auxiliary;
  MinimalPresentationState::ptr presentation_state;

  static constexpr std::uint32_t kS0Shape = 0x4D415330u;
  bool ShouldForceMaterializeLayer(std::uint32_t class_id, std::uint8_t version) const {
    return class_id == kClassId || Node::ShouldForceMaterializeLayer(class_id, version);
  }
  MinimalPresentationState& PresentationState();
  MinimalPresentationState const& PresentationState() const;
  bool AuxiliaryIsOpen() const { return PresentationState().detail_open; }
  void CollectHistoricalCaptureLiveReferenceIds(std::set<ae::ObjId>& ids) const override {
    if (presentation_state.id().is_valid()) ids.insert(presentation_state.id());
  }
  void SubmitDesktopEnvironment(std::int32_t dpi);
  void SubmitViewport(std::int32_t width, std::int32_t height,
                      std::int32_t dpi, bool requires_single_page);
  ae::ObjId ActivePageId() const {
    return AuxiliaryIsOpen() ? auxiliary.window.id() : main_window.id();
  }

  void LoadAuxiliaryPresentation();
  void OpenAuxiliaryWindow();
  void NotifyAuxiliaryCloseFromUi(std::uint32_t window_obj_id);

};

}  // namespace apptraverse::example::minimal

#endif  // APPTRAVERSE_EXAMPLE_MINIMAL_MINIMAL_APPLICATION_H_
