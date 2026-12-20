#include "windows_controls.h"

#include <initializer_list>
#include <string>
#include <utility>

#include "apptraverse/distill.h"
#include "apptraverse/platform/windows/win_ui_text_control_presenter.h"
#include "apptraverse/ui/ui_locale_settings.h"
#include "apptraverse/ui/ui_presented_window_composition.h"

namespace apptraverse::example::termemo {
namespace {

ui::UiLocalizationString::ptr MakeLabel(ae::Domain& domain, std::string text) {
  auto label = ui::UiLocalizationString::ptr::Create(ae::CreateWith{domain});
  auto value = ui::UiString::ptr::Create(
      ae::CreateWith{domain}.with_flags(ae::ObjFlags::kUnloadedByDefault));
  value->utf8 = std::move(text);
  label->strings = {value};
  return label;
}

template <class T>
void MarkPrefab(ae::ObjPtr<T>& object) {
  auto scope = object->object_scope();
  scope.is_constant = true;
  object->SetObjectScope(scope);
  object.SetFlags(object.flags() | ae::ObjFlags::kUnloadedByDefault);
}

ui::UiLayoutNode Leaf(ControlId id, double width, double height, double grow = 0) {
  ui::UiLayoutNode result{};
  result.control_id = id;
  result.min_width = width;
  result.min_height = height;
  result.grow = grow;
  return result;
}

ui::UiLayoutNode Stack(ui::UiLayoutFlow flow,
                       std::initializer_list<ui::UiLayoutNode> children,
                       double grow = 0, double padding = 0) {
  ui::UiLayoutNode result{};
  result.flow = flow;
  result.gap = 8;
  result.grow = grow;
  result.padding = padding;
  result.children.assign(children);
  return result;
}

ui::UiLayoutNode CatalogLayout() {
  using Flow = ui::UiLayoutFlow;
  auto browser = Stack(Flow::kVertical, {
      Leaf(kSearchLabel, 100, 21), Leaf(kSearch, 180, 30),
      Leaf(kCatalogList, 220, 190, 1)}, 1);
  auto editor = Stack(Flow::kVertical, {
      Leaf(kTitleLabel, 100, 21), Leaf(kTitle, 220, 30),
      Leaf(kCommandLabel, 100, 21), Leaf(kCommand, 220, 132, 1),
      Stack(Flow::kHorizontal, {Leaf(kSave, 65, 30), Leaf(kCopy, 65, 30),
           Leaf(kPin, 60, 30), Leaf(kDelete, 68, 30), Leaf(kDiscard, 72, 30)})}, 1);
  return Stack(Flow::kVertical, {
      Stack(Flow::kHorizontal, {Leaf(kChooseWorkspace, 122, 30),
          Leaf(kUseLocalWorkspace, 132, 30), Leaf(kRefresh, 76, 30),
          Leaf(kFavorites, 76, 30), Leaf(kTheme, 72, 30)}),
      Leaf(kWorkspace, 100, 24),
      Stack(Flow::kHorizontal, {Leaf(kNewFolder, 96, 30), Leaf(kNewCommand, 114, 30)}),
      Stack(Flow::kHorizontal, {std::move(browser), std::move(editor)}, 1),
      Leaf(kStatus, 280, 24),
  }, 0, 16);
}

void AddNativeText(WindowsCatalog& root, ui::UiTextControl::ptr const& control,
                   ControlId id) {
  auto presenter = ui::windows::WinTextControlPresenter::ptr::Create(
      ae::CreateWith{*root.domain});
  presenter->control = control;
  presenter->window_presenter = root.window->presenter;
  presenter->control_id = id;
  root.controls.push_back(presenter);
}

void InitializeText(ui::UiTextControl& control, ui::UiTextControlKind kind,
                    std::string text, std::string accessible, bool enabled) {
  control.kind = kind;
  control.text = std::move(text);
  control.accessible_label = std::move(accessible);
  control.rows = {};
  control.enabled = enabled;
  control.visible = true;
  control.read_only = kind == ui::UiTextControlKind::kLabel;
  control.revision = 0;
}

ui::UiTextControl::ptr MakeStaticText(WindowsCatalog& root, ControlId id,
    char const* text, char const* accessible) {
  auto label = ui::UiTextControl::ptr::Create(ae::CreateWith{*root.domain});
  InitializeText(*label, ui::UiTextControlKind::kLabel, text, accessible, true);
  AddNativeText(root, label, id);
  return label;
}

CatalogInput::ptr MakeInput(WindowsCatalog& root, ControlId id,
    ui::UiTextControlKind kind, CatalogField field, char const* name) {
  auto input = CatalogInput::ptr::Create(ae::CreateWith{*root.domain});
  InitializeText(*input, kind, "", name, false);
  input->catalog = root.catalog;
  input->field = field;
  AddNativeText(root, input, id);
  return input;
}

void AddButton(WindowsCatalog& root, ControlId id, CatalogAction action,
               char const* text, bool enabled) {
  auto button = CatalogButton::ptr::Create(ae::CreateWith{*root.domain});
  button->catalog = root.catalog;
  button->action = action;
  button->label = MakeLabel(*root.domain, text);
  button->BootstrapSetEnabled(enabled);
  auto presenter = ui::windows::WinPushButtonPresenter::ptr::Create(
      ae::CreateWith{*root.domain});
  presenter->button = button;
  presenter->window_presenter = root.window->presenter;
  presenter->control_id = id;
  presenter->layout_x = 0;
  presenter->layout_y = 0;
  presenter->layout_width = 80;
  presenter->layout_height = 30;
  root.buttons.push_back(std::move(button));
  root.controls.push_back(std::move(presenter));
}

void AddCatalogList(WindowsCatalog& root) {
  auto create = ae::CreateWith{*root.domain};
  auto list = CatalogList::ptr::Create(create);
  list->catalog = root.catalog;
  list->selection_index = -1;
  list->rows = {};
  list->top_row = {};

  auto row = ui::UiListRow::ptr::Create(create);
  row->primary_text = MakeLabel(*root.domain, "");
  row->delete_button = {};
  row->presenter = {};
  row->primary_text->SetOriginId(row->primary_text.id());
  row->primary_text->strings.front().Load()->SetOriginId(row->primary_text->strings.front().id());
  MarkPrefab(row);
  list->row_prefab = std::move(row);

  list->replace_prefab = ui::ReplaceUiListRowsEvent::ptr::Create(create);
  list->replace_prefab->selection_index = -1;
  list->replace_prefab->rows = {};
  MarkPrefab(list->replace_prefab);
  list->select_prefab = ui::SetUiListSelectionEvent::ptr::Create(create);
  list->select_prefab->selection_index = -1;
  MarkPrefab(list->select_prefab);
  list->top_prefab = CatalogTopRowChanged::ptr::Create(create);
  list->top_prefab->row = {};
  MarkPrefab(list->top_prefab);

  auto presenter = WindowsCatalogListPresenter::ptr::Create(create);
  presenter->container = list;
  presenter->window_presenter = root.window->presenter;
  presenter->control_id = kCatalogList;
  presenter->layout_x = 0;
  presenter->layout_y = 0;
  presenter->layout_width = 280;
  presenter->layout_height = 280;
  presenter->notify_list_selection_change = true;
  root.catalog_list = std::move(list);
  root.controls.push_back(std::move(presenter));
}

}  // namespace

void BuildWindowsCatalogSupply(ae::RamDomainStorage& backing) {
  ae::Domain domain{backing};
  ae::Domain::ObjectIdSequence sequence{domain, ae::ObjId{21000}, ae::ObjId{21999}};
  auto root = WindowsCatalog::ptr::Create(
      ae::CreateWith{domain}.with_id(kWindowsCatalogRootId));
  root->catalog = CreateCatalogState(domain);
  root->buttons = {};
  root->controls = {};

  auto locale = ui::UiLocaleSettings::ptr::Create(ae::CreateWith{domain});
  locale->BootstrapLanguageIndex(0);
  auto device = ui::UiDeviceState::ptr::Create(ae::CreateWith{domain});
  device->Bootstrap({ui::UiThemeMode::kAuto, false}, {});
  auto layout = ui::UiLayoutState::ptr::Create(ae::CreateWith{domain});
  auto definition = ui::UiLayoutDefinition::ptr::Create(ae::CreateWith{domain});
  definition->root = CatalogLayout();
  auto layout_scope = definition->object_scope();
  layout_scope.is_constant = true;
  definition->SetObjectScope(layout_scope);
  layout->Bootstrap(std::move(definition), false, {});

  root->window = ui::UiDesktopWindow::ptr::Create(ae::CreateWith{domain});
  root->window->BootstrapFrame(0, 0, 860, 570);
  auto window_presenter = WindowsCatalogDesktopPresenter::ptr::Create(
      ae::CreateWith{domain});
  window_presenter->catalog = root->catalog;
  ui::ComposePresentedWindow(root->window, window_presenter,
      MakeLabel(domain, "Command Library"), locale, layout, device);

  AddButton(*root, kChooseWorkspace, CatalogAction::ChooseWorkspace, "Choose workspace", true);
  AddButton(*root, kUseLocalWorkspace, CatalogAction::UseLocalWorkspace, "Use local workspace", true);
  AddButton(*root, kRefresh, CatalogAction::Refresh, "Refresh", false);
  AddButton(*root, kFavorites, CatalogAction::Favorites, "Favorites", false);
  AddButton(*root, kTheme, CatalogAction::Theme, "Theme", true);
  AddButton(*root, kNewFolder, CatalogAction::NewFolder, "New folder", false);
  AddButton(*root, kNewCommand, CatalogAction::NewCommand, "New command", false);
  root->workspace = MakeStaticText(*root, kWorkspace, "No workspace open", "Workspace location");
  MakeStaticText(*root, kSearchLabel, "Find commands", "Find commands");
  root->search = MakeInput(*root, kSearch, ui::UiTextControlKind::kEdit,
                           CatalogField::Search, "Search commands");
  AddCatalogList(*root);
  MakeStaticText(*root, kTitleLabel, "Entry name", "Entry name");
  root->title = MakeInput(*root, kTitle, ui::UiTextControlKind::kEdit,
                          CatalogField::Title, "Entry name");
  MakeStaticText(*root, kCommandLabel, "Command text", "Command text");
  root->command = MakeInput(*root, kCommand, ui::UiTextControlKind::kMultiline,
                            CatalogField::Command, "Command text");
  AddButton(*root, kSave, CatalogAction::Save, "Save", false);
  AddButton(*root, kCopy, CatalogAction::Copy, "Copy", false);
  AddButton(*root, kPin, CatalogAction::Pin, "Pin", false);
  AddButton(*root, kDelete, CatalogAction::Delete, "Delete", false);
  AddButton(*root, kDiscard, CatalogAction::Discard, "Discard", false);
  root->status = MakeStaticText(*root, kStatus, "Choose a workspace to begin", "Status");

  FinalizeDistilledGraph(*root);
  SaveDistilledRoot(*root);
}

}  // namespace apptraverse::example::termemo
