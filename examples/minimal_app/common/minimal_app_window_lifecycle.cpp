#include "minimal_app_window_lifecycle.h"

#include "minimal_app_persistence.h"

#include "minimal_application.h"
#include "minimal_app_window_events.h"

#include "apptraverse/object_serialization.h"
#include "apptraverse/node.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"

namespace apptraverse::example::minimal {
namespace {

void KeepDetailPresenterLinkLazy(ui::UiDesktopWindow& window) {
  auto& presenter = window.presenter;
  presenter.SetFlags(presenter.flags() | ae::ObjFlags::kUnloadedByDefault |
                     ae::ObjFlags::kUnloaded);
}

}  // namespace

void SealAuxiliaryWindowClosed(MinimalApplication& application) {
  if (application.auxiliary.window.is_loaded()) {
    KeepDetailPresenterLinkLazy(*application.auxiliary.window);
    ui::UnloadPresentedWindow(application.auxiliary.window);
    application.auxiliary.closer.Save();
  }
  application.auxiliary.KeepLinksLazy();
  application.auxiliary.apply_button.Reset();
  application.auxiliary.row_list.Reset();
  application.auxiliary.presenters.apply_button.Reset();
  application.auxiliary.presenters.row_list.Reset();
  application.auxiliary.presenters.closer.Reset();
  application.auxiliary.closer.Reset();
}

void MinimalApplication::LoadAuxiliaryPresentation() {
  ui::LoadPresentedWindow(auxiliary.window);
  KeepDetailPresenterLinkLazy(*auxiliary.window);
  auxiliary.apply_button.Load();
  auxiliary.row_list.Load();
  auxiliary.closer.Load();
  auxiliary.presenters.apply_button.Load();
  auxiliary.presenters.row_list.Load();
  auxiliary.presenters.closer.Load();
}

void MinimalPresentationState::Apply(MinimalOpenAuxiliaryWindowEvent const&) {
  detail_open = true;
  NoteMaterializedChange();
}

void MinimalPresentationState::Apply(MinimalCloseAuxiliaryWindowEvent const&) {
  detail_open = false;
  NoteMaterializedChange();
}

void MinimalApplication::OpenAuxiliaryWindow() {
  auto& presentation = PresentationState();
  if (presentation.detail_open) {
    return;
  }
  presentation.CommitPresentation(CloneMinimalEvent(*domain, &MinimalEventPrefabs::open_detail));
  LoadAuxiliaryPresentation();
  // The application holds the Detail controls alongside the window. Include
  // those newly loaded Nodes when attaching them to the model runtime.
  std::vector<Node*> nodes;
  CollectLiveReachableNodes(*this, nodes);
  std::vector<ae::Ptr<ae::Obj>> keepalive;
  keepalive.reserve(nodes.size());
  for (Node* node : nodes) {
    keepalive.push_back(domain->Find(node->obj_id));
  }
  for (Node* node : nodes) {
    if (!node->HasMaterializedChangeNotifier()) {
      node->CopyMaterializedChangeNotifierFrom(*this);
    }
  }
  NoteMaterializedChange();
}

void MinimalApplication::NotifyAuxiliaryCloseFromUi(
    std::uint32_t window_obj_id) {
  auto& presentation = PresentationState();
  if (!presentation.detail_open || auxiliary.window.id().id() != window_obj_id) {
    return;
  }
  presentation.CommitPresentation(CloneMinimalEvent(*domain, &MinimalEventPrefabs::close_detail));
  // The final save can only compact loaded nodes. Checkpoint Detail before
  // dropping its controls so their USER state can be restored on next open.
  FinalizeMinimalApplicationNodesForEmbeddedUserOverlay(*this);
  SealAuxiliaryWindowClosed(*this);
  NoteMaterializedChange();
}

}  // namespace apptraverse::example::minimal
