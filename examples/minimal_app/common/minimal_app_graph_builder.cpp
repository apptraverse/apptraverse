#include "minimal_app_graph_builder.h"

#include "minimal_app_controls.h"
#include "minimal_app_window_events.h"
#include "minimal_app_window_lifecycle.h"

#include "apptraverse/distill.h"
#include "apptraverse/node.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_locale_settings.h"
#include "apptraverse/ui/ui_presented_window_composition.h"

namespace apptraverse::example::minimal {
namespace {

struct MinimalWindowPanelIds {
  ae::ObjId window_id;
  ae::ObjId window_presenter_id;
  ae::ObjId apply_button_id;
  ae::ObjId apply_button_presenter_id;
  ae::ObjId row_list_id;
  ae::ObjId row_list_presenter_id;
  std::uint32_t apply_control_id;
  std::uint32_t list_control_id;
};

struct MinimalWindowPanelPresenters {
  ui::UiPushButtonPresenter::ptr apply_button;
  ui::UiListContainerPresenter::ptr row_list;
};

struct MinimalWindowPanelGraph {
  ui::UiDesktopWindow::ptr window;
  ui::UiDesktopWindowPresenter::ptr window_presenter;
  MinimalApplyButton::ptr apply_button;
  MinimalAppList::ptr row_list;
  MinimalWindowPanelPresenters presenters;
};

template<class T>
void SaveConstant(T& object) {
  auto scope = object.object_scope();
  scope.is_constant = true;
  object.SetObjectScope(scope);
  SaveDistilledRoot(object);
}

template<class T>
void SaveLazyEventPrefab(ae::ObjPtr<T>& prefab) {
  SaveConstant(*prefab);
  prefab.SetFlags(prefab.flags() | ae::ObjFlags::kUnloadedByDefault);
  prefab.Reset();
}

void BuildMinimalEventPrefabs(ae::Domain& domain) {
  using namespace minimal_event_prefab_ids;
  auto create = [&domain](ae::ObjId::Type id) {
    return ae::CreateWith{domain}.with_id(id);
  };
  auto table = MinimalEventPrefabs::ptr::Create(create(kTable));
  table->open_detail =
      MinimalOpenAuxiliaryWindowEvent::ptr::Create(create(kOpenDetail));
  table->close_detail =
      MinimalCloseAuxiliaryWindowEvent::ptr::Create(create(kCloseDetail));
  table->viewport = MinimalViewportEvent::ptr::Create(create(kViewport));
  table->viewport->width = 0;
  table->viewport->height = 0;
  table->viewport->dpi = 160;
  table->viewport->requires_single_page = false;
  table->desktop_environment = MinimalDesktopEnvironmentEvent::ptr::Create(
      create(kDesktopEnvironment));
  table->desktop_environment->dpi = 160;
  table->title = ui::SetUiLocalizationSlotUtf8Event::ptr::Create(create(kTitle));
  table->title->slot_index = 0;
  table->title->utf8.clear();
  table->selection = ui::SetUiListSelectionEvent::ptr::Create(create(kSelection));
  table->selection->selection_index = -1;
  table->button_enabled =
      ui::SetUiPushButtonEnabledEvent::ptr::Create(create(kButtonEnabled));
  table->button_enabled->enabled = false;

  SaveLazyEventPrefab(table->open_detail);
  SaveLazyEventPrefab(table->close_detail);
  SaveLazyEventPrefab(table->viewport);
  SaveLazyEventPrefab(table->desktop_environment);
  SaveLazyEventPrefab(table->title);
  SaveLazyEventPrefab(table->selection);
  SaveLazyEventPrefab(table->button_enabled);
  SaveConstant(*table);
}

MinimalWindowPanelGraph ComposeMinimalWindowPanel(
    ae::Domain& domain, Node& parent,
    ui::UiLocalizationString::ptr title,
    ui::UiLocaleSettings::ptr locale, ui::UiDeviceState::ptr device,
    MinimalPresenterFactories const& factories,
    MinimalWindowPanelIds const& ids, char const* row_a_utf8,
    char const* row_b_utf8, std::int32_t layout_apply_y, std::int32_t x,
    std::int32_t y, std::int32_t width, std::int32_t height) {
  MinimalWindowPanelGraph panel;
  panel.window = ui::UiDesktopWindow::ptr::Create(
      ae::CreateWith{domain}.with_id(ids.window_id));
  panel.window->BootstrapFrame(
      x, y, width, height, ui::UiDesktopWindow::InitialPlacement::Explicit);
  panel.window_presenter = factories.create_window(domain, ids.window_presenter_id);
  auto definition = ui::UiLayoutDefinition::ptr::Create(ae::CreateWith{domain});
  definition->root.flow = ui::UiLayoutFlow::kVertical;
  definition->root.padding = 8;
  definition->root.gap = 8;
  for (auto control : {ids.apply_control_id, ids.list_control_id}) {
    ui::UiLayoutNode leaf;
    leaf.control_id = control;
    leaf.min_width = 100;
    leaf.min_height = control == ids.list_control_id ? 100 : 32;
    leaf.grow = control == ids.list_control_id ? 1 : 0;
    definition->root.children.push_back(leaf);
  }
  ui::UiLayoutNode extra;
  extra.control_id = ids.window_id == MinimalMainWindowId()
      ? kMinimalAuxiliaryOpenerControlId : kMinimalAuxiliaryCloserControlId;
  extra.min_width = 100;
  extra.min_height = 32;
  definition->root.children.push_back(extra);
  auto layout = ui::UiLayoutState::ptr::Create(ae::CreateWith{domain});
  layout->Bootstrap(definition, false, ui::UiLayoutNode{});
  InitializeRuntimeNode(*layout, parent);
  ui::ComposePresentedWindow(panel.window, panel.window_presenter, title, locale, layout, device);
  InitializeRuntimeNode(*panel.window, parent);

  panel.apply_button = MinimalApplyButton::ptr::Create(
      ae::CreateWith{domain}.with_id(ids.apply_button_id));
  panel.apply_button->BootstrapSetEnabled(true);
  auto apply_label = MakeMinimalLabel(domain, "Apply");
  InitializeRuntimeNode(*apply_label, *panel.apply_button);
  panel.apply_button->label = apply_label;
  InitializeRuntimeNode(*panel.apply_button, *panel.window);

  panel.row_list = MinimalAppList::ptr::Create(
      ae::CreateWith{domain}.with_id(ids.row_list_id));
  panel.row_list->selection_index = -1;
  InitializeRuntimeNode(*panel.row_list, *panel.window);
  {
    auto row0 = ui::UiListRow::ptr::Create(ae::CreateWith{domain});
    auto row1 = ui::UiListRow::ptr::Create(ae::CreateWith{domain});
    InitializeRuntimeNode(*row0, *panel.row_list);
    InitializeRuntimeNode(*row1, *panel.row_list);
    row0->primary_text = MakeMinimalLabel(domain, row_a_utf8);
    InitializeRuntimeNode(*row0->primary_text, *row0);
    row1->primary_text = MakeMinimalLabel(domain, row_b_utf8);
    InitializeRuntimeNode(*row1->primary_text, *row1);
    panel.row_list->rows = {row0, row1};
  }

  panel.apply_button->window_title = title;
  panel.apply_button->row_list = panel.row_list;
  panel.row_list->window_title = title;

  auto button_presenter = factories.create_button(
      domain, ids.apply_button_presenter_id);
  button_presenter->button = panel.apply_button;
  button_presenter->window_presenter = panel.window_presenter;
  button_presenter->layout_x = 8;
  button_presenter->layout_y = layout_apply_y;
  button_presenter->layout_width = 100;
  button_presenter->layout_height = 26;
  button_presenter->control_id = ids.apply_control_id;

  auto list_presenter = factories.create_list(domain, ids.row_list_presenter_id);
  list_presenter->container = panel.row_list;
  list_presenter->window_presenter = panel.window_presenter;
  list_presenter->layout_x = 8;
  list_presenter->layout_y = layout_apply_y + 32;
  list_presenter->layout_width = 200;
  list_presenter->layout_height = 120;
  list_presenter->control_id = ids.list_control_id;
  list_presenter->notify_list_selection_change = true;

  panel.presenters.apply_button = button_presenter;
  panel.presenters.row_list = list_presenter;

  return panel;
}

}  // namespace

MinimalApplication::ptr BuildMinimalApplicationGraph(
    ae::Domain& domain, MinimalPresenterFactories const& factories) {
  auto application = MinimalApplication::ptr::Create(
      ae::CreateWith{domain}.with_id(MinimalApplicationRootId()));
  auto device = ui::UiDeviceState::ptr::Create(ae::CreateWith{domain});
  device->Bootstrap({ui::UiThemeMode::kAuto, false}, ui::UiDeviceEnvironment{});
  InitializeRuntimeNode(*device, *application);

  auto locale = ui::UiLocaleSettings::ptr::Create(
      ae::CreateWith{domain}.with_id(MinimalLocaleId()));
  locale->BootstrapLanguageIndex(0);
  InitializeRuntimeNode(*locale, *application);

  auto title_str = ui::UiString::ptr::Create(ae::CreateWith{domain});
  title_str->utf8 = "Minimal App";
  auto title = ui::UiLocalizationString::ptr::Create(
      ae::CreateWith{domain}.with_id(MinimalWindowTitleId()));
  title->strings = {title_str};
  InitializeRuntimeNode(*title, *application);

  MinimalWindowPanelIds main_ids{
      MinimalMainWindowId(),
      MinimalPresenterId(),
      MinimalApplyButtonId(),
      MinimalApplyButtonPresenterId(),
      MinimalRowListId(),
      MinimalRowListPresenterId(),
      kMinimalApplyButtonControlId,
      kMinimalRowListControlId,
  };
  MinimalWindowPanelGraph main_panel = ComposeMinimalWindowPanel(
      domain, *application, title, locale, device, factories, main_ids, "Row A",
      "Row B", 8, 120, 80, 640, 480);
  application->main_window = main_panel.window;
  application->apply_button = main_panel.apply_button;
  application->row_list = main_panel.row_list;
  application->presenters.apply_button = main_panel.presenters.apply_button;
  application->presenters.row_list = main_panel.presenters.row_list;

  application->auxiliary_opener = MinimalAuxiliaryOpenerButton::ptr::Create(
      ae::CreateWith{domain}.with_id(MinimalAuxiliaryOpenerId()));
  application->auxiliary_opener->BootstrapSetEnabled(true);
  auto opener_label = MakeMinimalLabel(domain, "Open Detail");
  InitializeRuntimeNode(*opener_label, *application->auxiliary_opener);
  application->auxiliary_opener->label = opener_label;
  application->auxiliary_opener->window_title = title;
  application->auxiliary_opener->row_list = application->row_list;
  application->auxiliary_opener->application = application;
  InitializeRuntimeNode(*application->auxiliary_opener, *main_panel.window);

  auto opener_presenter = factories.create_button(
      domain, MinimalAuxiliaryOpenerPresenterId());
  opener_presenter->button = application->auxiliary_opener;
  opener_presenter->window_presenter = main_panel.window_presenter;
  opener_presenter->layout_x = 120;
  opener_presenter->layout_y = 8;
  opener_presenter->layout_width = 100;
  opener_presenter->layout_height = 26;
  opener_presenter->control_id = kMinimalAuxiliaryOpenerControlId;
  application->presenters.auxiliary_opener = opener_presenter;

  auto aux_title_str = ui::UiString::ptr::Create(ae::CreateWith{domain});
  aux_title_str->utf8 = "Detail Panel";
  auto aux_title = ui::UiLocalizationString::ptr::Create(
      ae::CreateWith{domain}.with_id(MinimalAuxiliaryWindowTitleId()));
  aux_title->strings = {aux_title_str};
  InitializeRuntimeNode(*aux_title, *application);

  MinimalWindowPanelIds aux_ids{
      MinimalAuxiliaryWindowId(),
      MinimalAuxiliaryPresenterId(),
      MinimalAuxiliaryApplyButtonId(),
      MinimalAuxiliaryApplyButtonPresenterId(),
      MinimalAuxiliaryRowListId(),
      MinimalAuxiliaryRowListPresenterId(),
      kMinimalAuxiliaryApplyButtonControlId,
      kMinimalAuxiliaryRowListControlId,
  };
  MinimalWindowPanelGraph aux_panel = ComposeMinimalWindowPanel(
      domain, *application, aux_title, locale, device, factories, aux_ids, "Detail A",
      "Detail B", 40, 280, 120, 480, 360);
  application->auxiliary.window = aux_panel.window;
  application->auxiliary.apply_button = aux_panel.apply_button;
  application->auxiliary.row_list = aux_panel.row_list;
  application->auxiliary.presenters.apply_button =
      aux_panel.presenters.apply_button;
  application->auxiliary.presenters.row_list = aux_panel.presenters.row_list;

  application->auxiliary.closer = MinimalAuxiliaryCloserButton::ptr::Create(
      ae::CreateWith{domain}.with_id(MinimalAuxiliaryCloserId()));
  application->auxiliary.closer->BootstrapSetEnabled(true);
  auto closer_label = MakeMinimalLabel(domain, "Close Detail");
  InitializeRuntimeNode(*closer_label, *application->auxiliary.closer);
  application->auxiliary.closer->label = closer_label;
  application->auxiliary.closer->window_title = aux_title;
  application->auxiliary.closer->application = application;
  InitializeRuntimeNode(*application->auxiliary.closer, *aux_panel.window);

  auto closer_presenter = factories.create_button(
      domain, MinimalAuxiliaryCloserPresenterId());
  closer_presenter->button = application->auxiliary.closer;
  closer_presenter->window_presenter = aux_panel.window_presenter;
  closer_presenter->layout_x = 8;
  closer_presenter->layout_y = 8;
  closer_presenter->layout_width = 100;
  closer_presenter->layout_height = 26;
  closer_presenter->control_id = kMinimalAuxiliaryCloserControlId;
  application->auxiliary.presenters.closer = closer_presenter;

  auto presentation = MinimalPresentationState::ptr::Create(
      ae::CreateWith{domain}.with_id(MinimalPresentationStateId()));
  presentation->detail_open = false;
  presentation->viewport = {0, 0, 160, false, false};
  InitializeRuntimeNode(*presentation);
  application->presentation_state = presentation;
  SaveDistilledRoot(*presentation);

  InitializeRuntimeNode(*application);
  SealAuxiliaryWindowClosed(*application);
  BuildMinimalEventPrefabs(domain);

  return application;
}

}  // namespace apptraverse::example::minimal
