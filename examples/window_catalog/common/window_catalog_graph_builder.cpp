#include "window_catalog_graph_builder.h"

#include <cstdlib>
#include <algorithm>

#include "window_catalog_actions.h"
#include "window_catalog_chrome_layout.h"
#include "window_catalog_ids.h"
#include "window_catalog_localization.h"
#include "window_catalog_model.h"
#include "window_catalog_event_prefabs.h"
#include "window_catalog_prefab_sizes.h"

#include "apptraverse/runtime_node.h"
#include "apptraverse/distill.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_presented_window_composition.h"
#include "apptraverse/ui/ui_presented_window.h"

namespace apptraverse {
namespace {

template<class T>
void SaveEventPrefab(ae::ObjPtr<T>& prefab) {
  auto scope = prefab->object_scope();
  scope.is_constant = true;
  prefab->SetObjectScope(scope);
  SaveDistilledRoot(*prefab);
  prefab.SetFlags(prefab.flags() | ae::ObjFlags::kUnloadedByDefault);
  prefab.Reset();
}

void BuildEventPrefabs(WindowCatalog& catalog) {
  using window_catalog_demo::ObjId;
  using window_catalog_demo::ToObjId;
  auto& domain = *catalog.domain;
  auto create = [&](ObjId id) { return ae::CreateWith{domain}.with_id(ToObjId(id)); };
  auto prefabs = CatalogEventPrefabs::ptr::Create(create(ObjId::EventPrefabs));
  auto& p = *prefabs;
  p.add = AddWindowCatalogEntryEvent::ptr::Create(create(ObjId::AddEventPrefab));
  p.add->holder = {};
  p.remove = RemoveWindowCatalogEntryEvent::ptr::Create(create(ObjId::RemoveEventPrefab));
  p.remove->holder = {};
  p.selection = SetWindowCatalogSelectionEvent::ptr::Create(create(ObjId::SelectionEventPrefab));
  p.selection->holder = {};
  p.open = SetWindowCatalogOpenEvent::ptr::Create(create(ObjId::OpenEventPrefab));
  p.open->window_id = {};
  p.open->open = false;
  p.open->forget = false;
  p.order = SetWindowCatalogOrderEvent::ptr::Create(create(ObjId::OrderEventPrefab));
  p.order->ordered.clear();
  p.main_viewport = SetWindowCatalogMainClientViewportEvent::ptr::Create(create(ObjId::MainViewportEventPrefab));
  p.main_viewport->width = 0;
  p.main_viewport->height = 0;
  p.main_viewport->density_dpi = 160;
  p.child_viewport = SetCatalogChildViewportEvent::ptr::Create(create(ObjId::ChildViewportEventPrefab));
  p.child_viewport->window_id = {};
  p.child_viewport->width = 0;
  p.child_viewport->height = 0;
  p.child_viewport->density_dpi = 160;
  p.fullscreen = SetCatalogWindowFullscreenEvent::ptr::Create(create(ObjId::FullscreenEventPrefab));
  p.fullscreen->window_id = {};
  p.fullscreen->fullscreen = false;
  p.list_scroll = SetWindowCatalogListScrollEvent::ptr::Create(create(ObjId::ListScrollEventPrefab));
  p.list_scroll->anchor = {{}, 0};
  SaveEventPrefab(p.add);
  SaveEventPrefab(p.remove);
  SaveEventPrefab(p.selection);
  SaveEventPrefab(p.open);
  SaveEventPrefab(p.order);
  SaveEventPrefab(p.main_viewport);
  SaveEventPrefab(p.child_viewport);
  SaveEventPrefab(p.fullscreen);
  SaveEventPrefab(p.list_scroll);
  auto scope = p.object_scope();
  scope.is_constant = true;
  p.SetObjectScope(scope);
  SaveDistilledRoot(p);
  BindWindowCatalogEventPrefabs(catalog);
}

constexpr std::int32_t kMainClientWidth = 640;
constexpr std::int32_t kMainClientHeight = 480;
constexpr std::uint32_t kListControlId = 5001;
constexpr std::uint32_t kAddControlId = 5002;
constexpr std::uint32_t kOpenControlId = 5003;
constexpr std::uint32_t kDeleteControlId = 5004;
constexpr std::uint32_t kLanguageControlId = 5005;

void ValidateDistilledLayout(ui::UiLayoutNode const& root) {
  std::string error;
  if (!ui::ValidateUiConstraintLayout(root, &error)) {
    WriteFatalStderr("fatal: invalid distilled layout: ");
    WriteFatalStderr(error.c_str());
    WriteFatalStderr("\n");
    std::abort();
  }
}

ui::UiPushButtonPresenter::ptr MakeButtonPresenter(
    ae::Domain& domain, WindowCatalog& catalog, ui::UiPushButton::ptr button,
    WindowCatalogPresenterFactory const& factory,
    WindowCatalogChromeRect const& rect, std::uint32_t control_id,
    ae::ObjId presenter_id) {
  ui::UiPushButtonPresenter::ptr presenter =
      factory.create_button(domain, presenter_id);
  presenter->button = button;
  presenter->window_presenter =
      static_cast<ui::UiPresentedWindow&>(*catalog.persisted.main_window)
          .presenter;
  presenter->layout_x = rect.x;
  presenter->layout_y = rect.y;
  presenter->layout_width = rect.width;
  presenter->layout_height = rect.height;
  presenter->control_id = control_id;
  return presenter;
}

}  // namespace

ui::UiLayoutNode DefaultWindowCatalogMainLayout() {
  // Every persisted constraint field is authored here; engine convenience
  // defaults remain available to runtime callers.
  ui::UiLayoutNode list{
      .control_id = kListControlId, .flow = ui::UiLayoutFlow::kLeaf,
      .min_width = 120, .min_height = 80,
      .preferred_width = 300, .preferred_height = 240,
      .max_width = -1, .max_height = -1, .grow = 1,
      .padding = 0, .gap = 0, .alignment = ui::UiLayoutAlignment::kStretch,
      .children = {}};
  ui::UiLayoutNode actions{
      .control_id = 0, .flow = ui::UiLayoutFlow::kVertical,
      .min_width = 120, .min_height = 0,
      .preferred_width = 0, .preferred_height = 0,
      .max_width = -1, .max_height = -1, .grow = 0,
      .padding = 0, .gap = 8, .alignment = ui::UiLayoutAlignment::kStretch,
      .children = {}};
  for (auto id : {kAddControlId, kOpenControlId, kDeleteControlId, kLanguageControlId}) {
    ui::UiLayoutNode button{
        .control_id = id, .flow = ui::UiLayoutFlow::kLeaf,
        .min_width = 100, .min_height = 32,
        .preferred_width = 0, .preferred_height = 0,
        .max_width = -1, .max_height = -1, .grow = 0,
        .padding = 0, .gap = 0, .alignment = ui::UiLayoutAlignment::kStretch,
        .children = {}};
    actions.children.push_back(std::move(button));
  }
  return ui::UiLayoutNode{
      .control_id = 0, .flow = ui::UiLayoutFlow::kAdaptive,
      .min_width = 0, .min_height = 0,
      .preferred_width = 0, .preferred_height = 0,
      .max_width = -1, .max_height = -1, .grow = 0,
      .padding = 12, .gap = 12, .alignment = ui::UiLayoutAlignment::kStretch,
      .children = {list, actions}};
}

ui::UiLayoutNode DefaultWindowCatalogChildLayout() {
  ui::UiLayoutNode close{
      .control_id = 5006, .flow = ui::UiLayoutFlow::kLeaf,
      .min_width = 100, .min_height = 32,
      .preferred_width = 0, .preferred_height = 0,
      .max_width = -1, .max_height = -1, .grow = 0,
      .padding = 0, .gap = 0, .alignment = ui::UiLayoutAlignment::kStretch,
      .children = {}};
  // Flexible empty content keeps the child action at the bottom on every
  // content-presenting backend. Native caption policy removes only Close.
  ui::UiLayoutNode content{
      .control_id = 0, .flow = ui::UiLayoutFlow::kVertical,
      .min_width = 0, .min_height = 0,
      .preferred_width = 0, .preferred_height = 0,
      .max_width = -1, .max_height = -1, .grow = 1,
      .padding = 0, .gap = 0, .alignment = ui::UiLayoutAlignment::kStretch,
      .children = {}};
  return ui::UiLayoutNode{
      .control_id = 0, .flow = ui::UiLayoutFlow::kVertical,
      .min_width = 0, .min_height = 0,
      .preferred_width = 0, .preferred_height = 0,
      .max_width = -1, .max_height = -1, .grow = 0,
      .padding = 12, .gap = 0, .alignment = ui::UiLayoutAlignment::kStretch,
      .children = {content, close}};
}

WindowCatalog::ptr BuildWindowCatalogGraph(
    ae::Domain& domain, WindowCatalogPresenterFactory const& factory,
    WindowCatalogGraphOptions options) {
  using example::surfaces::CatalogAddButton;
  using example::surfaces::CatalogDeleteButton;
  using example::surfaces::CatalogLanguageButton;
  using example::surfaces::CatalogOpenButton;
  using window_catalog_demo::ObjId;
  using window_catalog_demo::ToObjId;

  // One supply identity space across independently built platform binaries.
  // Child prefab domains inherit this allocator; runtime clones resume normal
  // IDs after the scope ends. The range is disjoint from fixed IDs and from
  // ObjId::GenerateUnique's runtime range (10000 and above).
  ae::Domain::ObjectIdSequence supply_ids{domain, ae::ObjId{1000},
                                         ae::ObjId{1999}};

  auto catalog = WindowCatalog::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::Catalog)));
  catalog->SetObjectScope({catalog.id(), {}, false});
  domain.SetObjectScope(catalog.id());
  BuildEventPrefabs(*catalog);
  auto presentation = CatalogPresentationState::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::PresentationState)));
  presentation->selected = {};
  presentation->window_order.clear();
  presentation->main_client_viewport = {kMainClientWidth, kMainClientHeight, 160};
  presentation->child_viewports.clear();
  presentation->list_scroll_anchor = {{}, 0};
  catalog->persisted.presentation_state = presentation;

  catalog->persisted.device_state = options.create_device
      ? options.create_device(domain, ae::ObjId{ToObjId(ObjId::DeviceState)})
      : ui::UiDeviceState::ptr::Create(ae::CreateWith{domain}.with_id(ToObjId(ObjId::DeviceState)));
  catalog->persisted.device_state->Bootstrap({ui::UiThemeMode::kAuto, false}, ui::UiDeviceEnvironment{});
  InitializeRuntimeNode(*catalog->persisted.device_state, *catalog);

  catalog->persisted.next_window_number = 1;


  auto list = CatalogListContainer::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::CatalogList)));
  list->selection_index = -1;
  list->catalog = catalog;
  catalog->persisted.list = list;
  InitializeRuntimeNode(*list, *catalog);

  InstallWindowCatalogLocalization(*catalog, domain, options.language_button);
  auto main_title = CreateMainWindowTitle(*catalog, domain);
  auto main_window = CatalogWindow::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::MainWindow)));
  auto main_definition = ui::UiLayoutDefinition::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::MainLayoutDefinition)));
  main_definition->root = options.main_layout.value_or(
      DefaultWindowCatalogMainLayout());
  if (!options.language_button) {
    auto omit_language = [&](auto&& self, ui::UiLayoutNode& node) -> void {
      std::erase_if(node.children, [](auto const& child) { return child.control_id == kLanguageControlId; });
      for (auto& child : node.children) self(self, child);
    };
    omit_language(omit_language, main_definition->root);
  }
  auto child_definition = ui::UiLayoutDefinition::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::ChildLayoutDefinition)));
  child_definition->root = DefaultWindowCatalogChildLayout();
  catalog->persisted.child_layout_definition = child_definition;
  ValidateDistilledLayout(main_definition->root);
  ValidateDistilledLayout(child_definition->root);
  // The prefab's child Domain retains this parent-owned supply reference during
  // historical capture. Make its complete backing layer available before the
  // child graph loads that retained identity; ownership stays in the parent.
  SaveDistilledRoot(*child_definition);
  main_window->layout_state = ui::UiLayoutState::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::MainLayoutState)));
  main_window->layout_state->Bootstrap(main_definition, false, ui::UiLayoutNode{});
  InitializeRuntimeNode(*main_window->layout_state, *catalog);
  main_window->BootstrapFrame(0, 0, kMainClientWidth, kMainClientHeight);
  ui::UiDesktopWindowPresenter::ptr main_presenter = factory.create_window(
      domain, ae::ObjId{ToObjId(ObjId::MainWindowPresenter)}, catalog);
  ui::ComposePresentedWindow(main_window, main_presenter, main_title,
                             catalog->persisted.locale, main_window->layout_state, catalog->persisted.device_state);
  InitializeRuntimeNode(*main_window, *catalog);
  catalog->persisted.main_window = main_window;

  // Bootstrap geometry for adapters not yet migrated to local constraints.
  // Windows uses the distilled layout tree and native measurements instead;
  // native Windows resizing never rewrites these model fields.
  WindowCatalogMainChromeLayout const chrome =
      ComputeWindowCatalogMainChromeLayout(kMainClientWidth, kMainClientHeight,
                                          160);

  ui::UiListContainerPresenter::ptr list_presenter = factory.create_list(
      domain, ae::ObjId{ToObjId(ObjId::CatalogListPresenter)}, catalog);
  list_presenter->container = list;
  list_presenter->window_presenter = main_presenter;
  list_presenter->layout_x = chrome.list.x;
  list_presenter->layout_y = chrome.list.y;
  list_presenter->layout_width = chrome.list.width;
  list_presenter->layout_height = chrome.list.height;
  list_presenter->control_id = kListControlId;
  list_presenter->notify_list_selection_change = true;

  auto add_button = CatalogAddButton::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::AddButton)));
  add_button->BootstrapSetEnabled(true);
  add_button->catalog = catalog;
  add_button->label = catalog->persisted.texts.label_add;

  auto open_button = CatalogOpenButton::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::OpenButton)));
  open_button->BootstrapSetEnabled(true);
  open_button->catalog = catalog;
  open_button->label = catalog->persisted.texts.label_open;

  auto delete_button = CatalogDeleteButton::ptr::Create(
      ae::CreateWith{domain}.with_id(ToObjId(ObjId::DeleteButton)));
  delete_button->BootstrapSetEnabled(true);
  delete_button->catalog = catalog;
  delete_button->label = catalog->persisted.texts.label_delete;

  CatalogLanguageButton::ptr language_button;
  if (options.language_button) {
    language_button = CatalogLanguageButton::ptr::Create(
        ae::CreateWith{domain}.with_id(ToObjId(ObjId::LanguageButton)));
    language_button->BootstrapSetEnabled(true);
    language_button->catalog = catalog;
    language_button->label = catalog->persisted.texts.label_language;
  }

  catalog->persisted.buttons.add_button = add_button;
  catalog->persisted.buttons.open_button = open_button;
  catalog->persisted.buttons.delete_button = delete_button;
  catalog->persisted.buttons.language_button = language_button;
  catalog->persisted.presenters.list_presenter = list_presenter;
  catalog->persisted.presenters.add_button_presenter =
      MakeButtonPresenter(domain, *catalog, add_button, factory, chrome.add,
                          kAddControlId, ae::ObjId{ToObjId(ObjId::AddButtonPresenter)});
  catalog->persisted.presenters.open_button_presenter = MakeButtonPresenter(
      domain, *catalog, open_button, factory, chrome.open, kOpenControlId,
      ae::ObjId{ToObjId(ObjId::OpenButtonPresenter)});
  catalog->persisted.presenters.delete_button_presenter = MakeButtonPresenter(
      domain, *catalog, delete_button, factory, chrome.delete_button,
      kDeleteControlId, ae::ObjId{ToObjId(ObjId::DeleteButtonPresenter)});
  if (options.language_button)
    catalog->persisted.presenters.language_button_presenter = MakeButtonPresenter(
        domain, *catalog, language_button, factory, chrome.language,
        kLanguageControlId, ae::ObjId{ToObjId(ObjId::LanguageButtonPresenter)});

  catalog->RefreshChromeButtonEnabledState();

  constexpr std::int32_t kPrefabClientWidth = kWindowCatalogPrefabClientWidth;
  constexpr std::int32_t kPrefabClientHeight = kWindowCatalogPrefabClientHeight;
  ae::ObjId const window_prefab_id{ToObjId(ObjId::WindowPrefab)};
  ae::ObjId const window_prefab_presenter_id{
      ToObjId(ObjId::WindowPrefabPresenter)};
  ae::ObjFlags const lazy_prefab_flags =
      ae::ObjFlags::kUnloadedByDefault | ae::ObjFlags::kUnloaded;

  ae::Domain prefab_domain{domain.domain_storage()};
  prefab_domain.set_parent_domain(&domain);
  prefab_domain.SetObjectScope(window_prefab_id);
  auto window_prefab = CatalogWindow::ptr::Create(
      ae::CreateWith{prefab_domain}.with_id(window_prefab_id));
  window_prefab->layout_state = ui::UiLayoutState::ptr::Create(
      ae::CreateWith{prefab_domain}.with_id(ToObjId(ObjId::WindowPrefabLayoutState)));
  window_prefab->layout_state->Bootstrap(child_definition, false, ui::UiLayoutNode{});
  InitializeRuntimeNode(*window_prefab->layout_state, *catalog);
  ae::Ptr<CatalogWindow> window_prefab_body = window_prefab.Load();
  window_prefab_body->BootstrapFrame(0, 0, kPrefabClientWidth, kPrefabClientHeight);
  ui::UiDesktopWindowPresenter::ptr window_prefab_presenter =
      factory.create_window(prefab_domain, ae::ObjId{window_prefab_presenter_id},
                            catalog);
  ui::ComposePresentedWindow(window_prefab, window_prefab_presenter,
                             catalog->persisted.texts.window_title_prefix,
                             catalog->persisted.locale, window_prefab->layout_state, catalog->persisted.device_state);
  InitializeRuntimeNode(*window_prefab_body, *catalog);

  if (options.mobile_close_in_prefab) {
    AppendMobileCloseButtonToWindowPrefab(prefab_domain, *catalog, window_prefab,
                                          window_prefab_presenter, factory,
                                          kPrefabClientHeight);
  }

  // Each copied object carries its own stable origin in the authored supply.
  // Runtime callers need only the typed root, independent of prefab topology.
  window_prefab->SetOriginId(window_prefab.id());
  window_prefab_presenter->SetOriginId(window_prefab_presenter.id());
  window_prefab->layout_state->SetOriginId(window_prefab->layout_state.id());
  if (options.mobile_close_in_prefab) {
    window_prefab->close_button->SetOriginId(window_prefab->close_button.id());
    window_prefab->close_button_presenter->SetOriginId(
        window_prefab->close_button_presenter.id());
  }

  ae::DomainGraph distill_save{&prefab_domain};
  ae::Ptr<ui::UiDesktopWindowPresenter> window_prefab_presenter_body =
      window_prefab_presenter.Load();
  if (!distill_save.SaveRoot(window_prefab_body, window_prefab_id).IsOk()) {
    WriteFatalStderr("fatal: cannot save WindowCatalog child window prefab\n");
    std::abort();
  }
  if (!distill_save
           .SaveRoot(window_prefab_presenter_body, window_prefab_presenter_id)
           .IsOk()) {
    WriteFatalStderr("fatal: cannot save WindowCatalog child window presenter prefab\n");
    std::abort();
  }
  catalog->persisted.window_prefab = CatalogWindow::ptr::Declare(
      ae::CreateWith{domain}
          .with_id(window_prefab_id)
          .with_flags(lazy_prefab_flags));
  InitializeRuntimeNode(*add_button, *catalog);
  InitializeRuntimeNode(*open_button, *catalog);
  InitializeRuntimeNode(*delete_button, *catalog);
  if (options.language_button) {
    // Match the optional label's independent identity range; no shared supply
    // cursor depends on whether an in-content language action is composed.
    ae::Domain::ObjectIdSequence language_base_ids{domain, ae::ObjId{1810}, ae::ObjId{1819}};
    InitializeRuntimeNode(*language_button, *catalog);
  }

  list->catalog = catalog;
  catalog->persisted.list = list;
  presentation->window_order.push_back(CatalogWindow::ptr::Declare(
      ae::CreateWith{domain}.with_id(main_window.id()).with_flags(lazy_prefab_flags)));

  presentation->main_client_viewport.width = kMainClientWidth;
  presentation->main_client_viewport.height = kMainClientHeight;
  presentation->main_client_viewport.density_dpi = 160;

  InitializeRuntimeNode(*presentation, *catalog);
  InitializeRuntimeNode(*catalog);
  return catalog;
}

}  // namespace apptraverse
