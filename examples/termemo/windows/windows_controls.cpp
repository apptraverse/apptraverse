#include "windows_controls.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <unordered_map>
#include <utility>

#include "apptraverse/model_object_proxy.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"

namespace apptraverse::example::termemo {
namespace {

APPTRAVERSE_REGISTER(CatalogButton);
APPTRAVERSE_REGISTER(CatalogInput);
APPTRAVERSE_REGISTER(CatalogList);
APPTRAVERSE_REGISTER(CatalogTopRowChanged);
APPTRAVERSE_REGISTER(WindowsCatalogListPresenter);
APPTRAVERSE_REGISTER(WindowsCatalogDesktopPresenter);
APPTRAVERSE_REGISTER(WindowsCatalog);

template <class T>
ae::ObjPtr<T> Instantiate(ae::Domain& domain, ae::ObjPtr<T> const& prefab) {
  auto source = prefab;
  source.Load();
  auto copy = CloneCanonicalRoot(domain, *source, domain,
      {.stable_origin = prefab.id(), .stable_prefab_ids = {prefab.id()}});
  if (!copy) {
    WriteFatalStderr("Command Library could not clone an authored list prefab\n");
    std::abort();
  }
  return ae::ObjPtr<T>{copy.root};
}

bool ActionEnabled(CatalogAction action, CatalogView const& view) {
  switch (action) {
    case CatalogAction::ChooseWorkspace:
    case CatalogAction::UseLocalWorkspace:
    case CatalogAction::Theme: return true;
    case CatalogAction::Refresh:
    case CatalogAction::Favorites: return !view.workspace.empty();
    case CatalogAction::NewFolder:
    case CatalogAction::NewCommand: return view.can_create;
    case CatalogAction::Save: return view.can_save;
    case CatalogAction::Pin: return view.can_pin;
    case CatalogAction::Copy: return view.can_copy;
    case CatalogAction::Delete: return view.can_delete;
    case CatalogAction::Discard: return view.dirty;
  }
  std::abort();
}

}  // namespace

void RegisterWindowsCatalogTypes() {
  EnsureCoreObjectRegistration();
  ui::windows::EnsureWinControlPresenterRegistration();
  RegisterCatalogTypes();
  (void)&g_apptraverse_registrar_CatalogButton;
  (void)&g_apptraverse_registrar_CatalogInput;
  (void)&g_apptraverse_registrar_CatalogList;
  (void)&g_apptraverse_registrar_CatalogTopRowChanged;
  (void)&g_apptraverse_registrar_WindowsCatalogListPresenter;
  (void)&g_apptraverse_registrar_WindowsCatalogDesktopPresenter;
  (void)&g_apptraverse_registrar_WindowsCatalog;
}

void CatalogButton::HandlePushButtonClicked() {
  switch (action) {
    case CatalogAction::ChooseWorkspace: request_workspace(); break;
    case CatalogAction::UseLocalWorkspace: open_default(); break;
    case CatalogAction::Refresh: catalog->Refresh(); break;
    case CatalogAction::Favorites: catalog->Favorites(!catalog->View().favorites); break;
    case CatalogAction::NewFolder: catalog->NewFolder(); break;
    case CatalogAction::NewCommand: catalog->NewCommand(); break;
    case CatalogAction::Save: catalog->Save(); break;
    case CatalogAction::Pin: catalog->TogglePin(); break;
    case CatalogAction::Copy: catalog->Copy(); break;
    case CatalogAction::Delete: request_delete(catalog->View().selected); break;
    case CatalogAction::Discard: catalog->Discard(); break;
    case CatalogAction::Theme: change_theme(); break;
  }
}

void CatalogInput::HandleTextEdited() {
  switch (field) {
    case CatalogField::Search: catalog->Filter(text); break;
    case CatalogField::Title: catalog->EditTitle(text); break;
    case CatalogField::Command: catalog->EditText(text); break;
  }
}

void CatalogList::HandleListRowSelectionChanged(std::size_t index) {
  if (index < presented_rows_.size()) {
    auto key = presented_rows_[index].key;
    catalog->Select(key);
  }
}

void CatalogList::ObserveTopRow(ae::ObjId row) {
  auto const hit = std::find_if(rows.begin(), rows.end(),
      [row](auto const& entry) { return entry.id() == row; });
  if (hit != rows.end()) {
    auto key = presented_rows_[static_cast<std::size_t>(hit - rows.begin())].key;
    catalog->Scroll(key);
  }
}

void CatalogList::Project(CatalogView const& view) {
  std::unordered_map<std::string, std::size_t> previous;
  for (std::size_t i = 0; i < presented_rows_.size(); ++i)
    previous.emplace(presented_rows_[i].key, i);

  std::int32_t selected = -1;
  ae::ObjId top{};
  std::vector<ui::UiListRow::ptr> next;
  next.reserve(view.rows.size());
  for (auto const& entry : view.rows) {
    auto const old = previous.find(entry.key);
    if (old != previous.end() && presented_rows_[old->second].label == entry.label) {
      next.push_back(rows[old->second]);
    } else {
      auto row = Instantiate(*domain, row_prefab);
      auto& localized = *row->primary_text.Load();
      auto& label = *localized.strings.front().Load();
      label.utf8 = entry.label;
      row->CopyMaterializedChangeNotifierFrom(*this);
      localized.CopyMaterializedChangeNotifierFrom(*row);
      localized.CaptureBaseState();
      row->CaptureBaseState();
      next.push_back(std::move(row));
    }
    if (entry.key == view.selected) selected = static_cast<std::int32_t>(next.size() - 1);
    if (entry.key == view.top) top = next.back().id();
  }
  bool const replaced = !std::equal(rows.begin(), rows.end(), next.begin(), next.end(),
      [](auto const& a, auto const& b) { return a.id() == b.id(); });
  if (replaced) {
    auto event = Instantiate(*domain, replace_prefab);
    event->rows = std::move(next);
    event->selection_index = selected;
    Commit(std::move(event));
  } else if (selection_index != selected) {
    auto event = Instantiate(*domain, select_prefab);
    event->selection_index = selected;
    Commit(std::move(event));
  }
  presented_rows_ = view.rows;
  if (top != top_row) {
    auto event = Instantiate(*domain, top_prefab);
    event->row = top;
    Commit(std::move(event));
  }
}

void CatalogList::Apply(CatalogTopRowChanged const& event) {
  top_row = event.row;
  NoteMaterializedChange();
}

std::optional<ui::UiListScrollAnchor>
WindowsCatalogListPresenter::PresentationScrollAnchor() const {
  auto const& list = static_cast<CatalogList const&>(*container);
  return ui::UiListScrollAnchor{list.top_row, 0};
}

void WindowsCatalogListPresenter::SubmitListScrollFromUi(ui::UiListScrollAnchor anchor) {
  model_proxy->Invoke(container.id(), &CatalogList::ObserveTopRow, anchor.row_id);
}

std::string WindowsCatalogListPresenter::ResolveAccessibleName(int) const {
  return "Command catalog";
}

std::optional<bool> WindowsCatalogDesktopPresenter::SavedMaximization() const {
  return catalog->LocalValue().maximized;
}

void WindowsCatalogDesktopPresenter::ObserveMaximized(bool maximized) {
  model_proxy->Invoke(catalog.id(), &CatalogState::SetMaximized, maximized);
}

void WindowsCatalog::Prepare(ui::UiDeviceEnvironment environment,
    std::string default_path, std::function<void()> choose,
    std::function<void(std::string const&)> copy,
    std::function<void(std::string const&)> remove) {
  ui::LoadPresentedWindow(window);
  window->presenter->title.Load()->MaterializeLanguage(0);
  window->device_state->SetWindowObservationTargets({window.id()});
  window->device_state->ObserveEnvironment(
      std::move(environment), ui::UiEnvironmentReason::kStartup);
  for (auto& button : buttons) {
    button->label.Load()->MaterializeLanguage(0);
    if (button->action == CatalogAction::ChooseWorkspace) button->request_workspace = choose;
    if (button->action == CatalogAction::Delete) button->request_delete = remove;
    if (button->action == CatalogAction::UseLocalWorkspace) {
      button->open_default = [this, default_path] {
        std::error_code error;
        std::filesystem::create_directories(std::filesystem::u8path(default_path), error);
        if (error) {
          status->Materialize("Could not create the local workspace.", {}, true, true, true);
          return;
        }
        catalog->OpenWorkspace(default_path);
      };
    }
    if (button->action == CatalogAction::Theme) {
      button->change_theme = [this] {
        auto appearance = window->device_state->appearance;
        using Theme = ui::UiThemeMode;
        switch (appearance.theme) {
          case Theme::kAuto: appearance.theme = Theme::kLight; break;
          case Theme::kLight: appearance.theme = Theme::kDark; break;
          case Theme::kDark: appearance.theme = Theme::kAuto; break;
        }
        window->device_state->SetAppearance(appearance);
      };
    }
  }
  catalog->on_changed = [this] { Project(); };
  catalog->on_copy = std::move(copy);
  catalog->Prepare();
}

void WindowsCatalog::Project() {
  auto const& view = catalog->View();
  workspace->Materialize(view.workspace.empty() ? "No workspace open" : view.workspace,
                         {}, true, true, true);
  auto state = view.status;
  if (state.empty() && view.workspace.empty()) state = "Choose a workspace to begin";
  if (state.empty() && view.favorites) state = "Showing favorites";
  status->Materialize(state, {}, true, true, true);
  search->Materialize(view.filter, {}, !view.workspace.empty(), true, false);
  title->Materialize(view.draft_title, {}, view.can_edit, true, false);
  command->Materialize(view.draft_text, {}, view.can_edit_text, true, false);
  for (auto& button : buttons) button->MaterializeEnabled(ActionEnabled(button->action, view));
  catalog_list->Project(view);
}

}  // namespace apptraverse::example::termemo
