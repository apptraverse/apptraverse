#include "window_catalog_model.h"
#include "window_catalog_event_prefabs.h"
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <map>
#include <unordered_set>
#include "window_catalog_chrome_layout.h"
#include "window_catalog_ids.h"
#include "window_catalog_list_row_text.h"
#include "window_catalog_localization.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/ui/ui_localization_string.h"
#include "apptraverse/ui/ui_string.h"

#include <set>
#include "apptraverse/ui/ui_presented_window_lifecycle.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/ui/ui_presenters.h"
#include "apptraverse/ui/ui_window_presenter.h"
namespace apptraverse {
namespace {
ae::ObjFlags SetUnloadedDefault(ae::ObjFlags flags) {
  return static_cast<ae::ObjFlags>(
      flags | ae::ObjFlags::kUnloadedByDefault);
}
ae::ObjFlags const kLazyPrefabLinkFlags{
    ae::ObjFlags::kUnloadedByDefault | ae::ObjFlags::kUnloaded};
ui::UiPresentedWindow& Presented(CatalogWindow& window) {
  return static_cast<ui::UiPresentedWindow&>(window);
}
ui::UiPresentedWindow const& Presented(CatalogWindow const& window) {
  return static_cast<ui::UiPresentedWindow const&>(window);
}
bool LoadWindowCloseButton(CatalogWindow& window) {
  // Desktop prefabs use the native Close control. The optional in-content
  // Close graph, when supplied, always includes both button and presenter.
  if (!window.close_button.is_valid()) { return false; }
  window.close_button.Load();
  window.close_button_presenter.Load();
  return true;
}

void MarkWindowCloseButtonUnloadedByDefault(CatalogWindow& window) {
  window.close_button.SetFlags(SetUnloadedDefault(window.close_button.flags()));
  window.close_button_presenter.SetFlags(
      SetUnloadedDefault(window.close_button_presenter.flags()));
}
ui::UiPresentedWindow& MainPresented(WindowCatalog const& catalog) {
  return static_cast<ui::UiPresentedWindow&>(*catalog.persisted.main_window);
}
void BindLiveWindowNotifiers(WindowCatalog& catalog, CatalogWindow& window) {
  std::vector<Node*> live;
  CollectLiveReachableNodes(window, live);
  for (Node* node : live) {
    node->CopyMaterializedChangeNotifierFrom(catalog);
  }
}

CatalogWindow::ptr WindowIdentity(WindowCatalog& catalog, ae::ObjId id) {
  return CatalogWindow::ptr::Declare(
      ae::CreateWith{*catalog.domain}.with_id(id).with_flags(kLazyPrefabLinkFlags));
}

void CanonicalizeCatalogPresenterReference(CatalogWindow& window) {
  // LOCAL owns visibility, while the portable child retains one intrinsically
  // lazy presenter edge. Keep its cache for live traversal and Clone/rebinding.
  window.presenter.SetFlags(window.presenter.flags() | kLazyPrefabLinkFlags);
}

void LoadCatalogWindow(CatalogWindow::ptr& window) {
  ui::LoadPresentedWindow(window);
  CanonicalizeCatalogPresenterReference(*window);
  LoadWindowCloseButton(*window);
}

void UnloadCatalogWindow(CatalogWindow::ptr& window) {
  // Visibility belongs to LOCAL. Persist the portable graph before detaching
  // runtime references, so native Close does not persist presenter flag changes.
  CanonicalizeCatalogPresenterReference(*window);
  ui::SavePresentedWindow(window);
  window->presenter.Reset();
  window.Reset();
}

void SaveWindowCatalogPersistentSnapshotImpl(WindowCatalog& catalog) {
  for (auto const& row : catalog.persisted.list->rows) {
    auto* holder = static_cast<WindowHolder*>(&*row);
    if (holder->window.is_loaded()) {
      CanonicalizeCatalogPresenterReference(*holder->window);
    }
  }

  // Loaded windows and their controls can lead back to the catalog. Keep a
  // single set of visited layers per owning domain for the entire snapshot.
  std::map<ae::Domain*, ae::DomainGraph> graphs;
  auto const save = [&graphs](auto const& object) {
    auto* domain = object.domain();
    auto& graph = graphs.try_emplace(domain, domain).first->second;
    if (graph.SaveRoot(object.cached(), object.id()).IsErr()) {
      WriteFatalStderr("cannot serialize WindowCatalog persistent snapshot\n");
      std::abort();
    }
  };
  // The catalog saves its historical base before following presentation
  // links. Start there so visiting a live window cannot preempt base writes.
  save(WindowCatalog::ptr::MakeFromThis(&catalog));
  if (catalog.persisted.main_window.is_loaded()) {
    save(catalog.persisted.main_window);
  }
  for (auto const& row : catalog.persisted.list->rows) {
    auto const& holder = static_cast<WindowHolder const&>(*row);
    if (holder.window.is_loaded()) {
      save(holder.window);
    }
  }
}
}  // namespace

void SaveWindowCatalogPersistentSnapshot(WindowCatalog& catalog) {
  SaveWindowCatalogPersistentSnapshotImpl(catalog);
}

void RestoreLoadedCatalogWindows(WindowCatalog& catalog) {
  catalog.PresentationState();
  for (auto const& row : catalog.persisted.list->rows) {
    row.Load();
    auto& holder = static_cast<WindowHolder&>(*row);
    if (!catalog.IsHolderWindowOpen(holder)) {
      if (holder.window.is_loaded()) UnloadCatalogWindow(holder.window);
      continue;
    }
    LoadCatalogWindow(holder.window);
    BindLiveWindowNotifiers(catalog, *holder.window);
  }
}

void PrepareWindowCatalogPresentation(ae::Obj& root) {
  auto& catalog = static_cast<WindowCatalog&>(root);
  catalog.PresentationState();
  catalog.persisted.list.Load();
  for (auto const& row : catalog.persisted.list->rows) {
    row.Load();
    auto& holder = static_cast<WindowHolder&>(*row);
    if (catalog.IsHolderWindowOpen(holder)) {
      LoadCatalogWindow(holder.window);
    } else if (holder.window.is_loaded()) {
      holder.window->presenter.Reset();
      holder.window.Reset();
    }
  }
}

void RequireWindowCatalogS0Shape(std::uint32_t shape) {
  if (shape != 0x57435330u) {
    WriteFatalStderr("fatal: unsupported WindowCatalog prototype profile shape; preserve this profile and use a fresh isolated S0 profile\n");
    std::abort();
  }
}
void RequireCatalogPresentationS0Shape(std::uint32_t shape) {
  if (shape != 0x57434c30u) {
    WriteFatalStderr("fatal: unsupported WindowCatalog LOCAL prototype profile shape; preserve this profile and use a fresh isolated S0 profile\n");
    std::abort();
  }
}
void RequireWindowCatalogS0Links(WindowCatalog const& catalog) {
  // An earlier eager dependency may have failed before DNV reached this field.
  // Preserve that load error; mandatory preparation validates absent LOCAL state.
  auto const id = catalog.persisted.presentation_state.id();
  if (id.is_valid() && id != ae::ObjId{
      window_catalog_demo::ToObjId(window_catalog_demo::ObjId::PresentationState)}) {
    WriteFatalStderr("fatal: WindowCatalog S0 requires its authored LOCAL presentation root\n");
    std::abort();
  }
}
CatalogPresentationState& WindowCatalog::PresentationState() {
  if (persisted.presentation_state.id() != ae::ObjId{window_catalog_demo::ToObjId(
          window_catalog_demo::ObjId::PresentationState)} || !persisted.presentation_state.Load()) {
    WriteFatalStderr("fatal: unsupported WindowCatalog S0 profile: required LOCAL presentation root missing\n");
    std::abort();
  }
  return *persisted.presentation_state;
}
CatalogPresentationState const& WindowCatalog::PresentationState() const {
  return const_cast<WindowCatalog*>(this)->PresentationState();
}
WindowHolder::ptr WindowCatalog::SelectedHolder() const {
  auto const& selected = PresentationState().selected;
  for (auto const& row : persisted.list->rows)
    if (row.id() == selected.id()) return WindowHolder::ptr{row};
  return {};
}
std::vector<CatalogWindow::ptr> WindowCatalog::WindowOrder() const {
  std::vector<CatalogWindow::ptr> order;
  auto append = [&](ae::ObjId id) {
    if (id == persisted.main_window.id() ||
        const_cast<WindowCatalog*>(this)->FindHolderForWindow(id)) {
      order.push_back(WindowIdentity(*const_cast<WindowCatalog*>(this), id));
    }
  };
  for (auto const& window : PresentationState().window_order) append(window.id());
  return order;
}
WindowCatalogMainClientViewport const& WindowCatalog::MainClientViewport() const {
  return PresentationState().main_client_viewport;
}
bool WindowCatalog::CanApply(AddWindowCatalogEntryEvent const& event) const {
  ae::ObjId const incoming_id = event.holder.id();
  for (auto const& row : persisted.list->rows) {
    if (row.id() == incoming_id) {
      return false;
    }
  }
  return true;
}
void WindowCatalog::Apply(AddWindowCatalogEntryEvent const& event) {
  assert(CanApply(event));
  persisted.list->rows.push_back(event.holder);
  ++persisted.next_window_number;
  NoteMaterializedChange();
}
void WindowCatalog::Apply(RemoveWindowCatalogEntryEvent const& event) {
  persisted.list.Load();
  ae::ObjId const target_id = event.holder.id();
  auto& rows = persisted.list->rows;
  auto const it = std::find_if(rows.begin(), rows.end(),
                               [&](WindowHolder::ptr const& row) {
                                 return row.id() == target_id;
                               });
  assert(it != rows.end());
  rows.erase(it);
  RefreshChromeButtonEnabledState();
  NoteMaterializedChange();
}
void CatalogPresentationState::Apply(SetWindowCatalogSelectionEvent const& event) {
  selected = event.holder;
  selected.SetFlags(kLazyPrefabLinkFlags);
  selected.Reset();
  NoteMaterializedChange();
}
void CatalogPresentationState::Apply(SetWindowCatalogListScrollEvent const& event) {
  list_scroll_anchor = event.anchor;
  NoteMaterializedChange();
}
std::int32_t CatalogListContainer::PresentationSelectionIndex() const {
  catalog.Load();
  auto const selected = catalog->SelectedHolder();
  for (std::size_t i = 0; i < rows.size(); ++i)
    if (rows[i].id() == selected.id()) return static_cast<std::int32_t>(i);
  return -1;
}
void CatalogListContainer::HandleListRowSelectionChanged(std::size_t row_index) {
  catalog.Load();
  catalog->SubmitSelectionFromUi(row_index);
}
void CatalogListContainer::HandleListRowActivated(std::size_t row_index) {
  catalog.Load();
  catalog->OpenRow(row_index);
}
namespace {
WindowHolder* AsHolder(ui::UiListRow& row) {
  return static_cast<WindowHolder*>(&row);
}
WindowHolder const* AsHolder(ui::UiListRow const& row) {
  return static_cast<WindowHolder const*>(&row);
}
}  // namespace

void CatalogPresentationState::Apply(SetWindowCatalogOrderEvent const& event) {
  assert(!event.ordered.empty());
  window_order = event.ordered;
  for (auto& window : window_order) {
    window.SetFlags(kLazyPrefabLinkFlags);
    window.Reset();
  }
  NoteMaterializedChange();
}
void CatalogPresentationState::Apply(SetWindowCatalogMainClientViewportEvent const& event) {
  main_client_viewport = {event.width, event.height, event.density_dpi};
  NoteMaterializedChange();
}
void CatalogPresentationState::Apply(SetCatalogChildViewportEvent const& event) {
  auto found = std::find_if(child_viewports.begin(), child_viewports.end(),
      [&](auto const& entry) { return entry.window_id == event.window_id; });
  CatalogChildViewport value{event.window_id, {event.width, event.height, event.density_dpi}};
  if (found == child_viewports.end()) child_viewports.push_back(value);
  else *found = value;
  NoteMaterializedChange();
}
void BindWindowCatalogEventPrefabs(WindowCatalog& catalog) {
  catalog.event_prefabs = CatalogEventPrefabs::ptr::Declare(
      ae::CreateWith{*catalog.domain}
          .with_id(window_catalog_demo::ToObjId(window_catalog_demo::ObjId::EventPrefabs))
          .with_flags(kLazyPrefabLinkFlags));
}

void WindowCatalog::SubmitMainClientViewportFromUi(std::int32_t width,
                                                   std::int32_t height,
                                                   std::int32_t density_dpi) {
  if (width <= 0 || height <= 0) {
    return;
  }
  std::int32_t const dpi = density_dpi > 0 ? density_dpi : 160;
  if (width == MainClientViewport().width &&
      height == MainClientViewport().height &&
      dpi == MainClientViewport().density_dpi) {
    return;
  }
  auto event = CloneCatalogEvent(*this, &CatalogEventPrefabs::main_viewport);
  event->width = width;
  event->height = height;
  event->density_dpi = dpi;
  PresentationState().CommitPresentation(std::move(event));
}

CatalogWindow::ptr WindowCatalog::ResolveActiveWindow() {
  assert(!WindowOrder().empty());
  auto const active_id = WindowOrder().front().id();
  if (active_id == persisted.main_window.id()) {
    return persisted.main_window;
  }
  auto* holder = FindHolderForWindow(active_id);
  assert(holder != nullptr && IsHolderWindowOpen(*holder));
  return holder->window;
}

void WindowCatalog::ActivateWindow(CatalogWindow::ptr window) {
  SubmitActiveWindowFromUi(window.id());
  // An explicit model action (Open/Next) may need to refocus an already active
  // window after another application took native focus. Native echo reports
  // themselves do not request focus or publish an unchanged order.
  if (WindowOrder().front().id() == window.id()) {
    pending_focus_window = WindowIdentity(*this, window.id());
    NoteMaterializedChange();
  }
}

std::vector<CatalogWindow::ptr> WindowCatalog::BuildWindowNavigationRing() const {
  // Stable catalog order, independent of activation recency. Moving the chosen
  // window to front must not make repeated Next alternate between two windows.
  std::vector<CatalogWindow::ptr> ring;
  ring.push_back(persisted.main_window);
  for (auto const& row : persisted.list->rows) {
    auto const* holder = AsHolder(*row);
    if (IsHolderWindowOpen(*holder)) {
      ring.push_back(holder->window);
    }
  }
  return ring;
}

void WindowCatalog::SubmitActiveWindowFromUi(ae::ObjId window_obj_id) {
  if (window_obj_id != persisted.main_window.id()) {
    auto* holder = FindHolderForWindow(window_obj_id);
    if (holder == nullptr || !IsHolderWindowOpen(*holder)) {
      return;  // A queued activation can outlive its open-window membership.
    }
  }
  if (WindowOrder().front().id() == window_obj_id) return;
  std::vector<std::uint32_t> ids{window_obj_id.id()};
  for (auto const& window : WindowOrder()) {
    if (window.id() != window_obj_id) ids.push_back(window.id().id());
  }
  SetWindowOrderFromObjIds(std::move(ids));
  // Native focus already happened. Do not replay it later over a newer native
  // activation while this publication is travelling to the mirror.
  pending_focus_window = {};
}

void WindowCatalog::SubmitWindowNavigationFromUi(int delta) {
  if (delta == 0) return;
  auto const ring = BuildWindowNavigationRing();
  if (ring.size() <= 1) return;
  auto const current = ResolveActiveWindow().id();
  auto const it = std::find_if(ring.begin(), ring.end(),
      [current](auto const& window) { return window.id() == current; });
  assert(it != ring.end());
  auto const index = static_cast<std::size_t>(it - ring.begin());
  auto const next = delta > 0 ? (index + 1) % ring.size()
                             : (index == 0 ? ring.size() - 1 : index - 1);
  ActivateWindow(ring[next]);
}

void WindowCatalog::SetWindowOrderFromObjIds(std::vector<std::uint32_t> ordered_ids) {
  auto& state = PresentationState();
  std::vector<CatalogWindow::ptr> ordered;
  std::unordered_set<ae::ObjId::Type> seen;
  auto append = [&](ae::ObjId id) {
    if (id.is_valid() && seen.insert(id.id()).second)
      ordered.push_back(WindowIdentity(*this, id));
  };
  for (auto id : ordered_ids) {
    ae::ObjId const wid{id};
    auto* holder = FindHolderForWindow(wid);
    if (wid == persisted.main_window.id() || (holder && IsHolderWindowOpen(*holder))) append(wid);
  }
  // Keep dormant device state for a portable identity absent from this USER.
  for (auto const& window : state.window_order) append(window.id());
  append(persisted.main_window.id());
  if (ordered.size() == state.window_order.size() &&
      std::equal(ordered.begin(), ordered.end(), state.window_order.begin(),
          [](auto const& a, auto const& b) { return a.id() == b.id(); })) return;
  auto const previous = WindowOrder().front().id();
  auto event = CloneCatalogEvent(*this, &CatalogEventPrefabs::order);
  event->ordered = std::move(ordered);
  state.CommitPresentation(std::move(event));
  if (previous != WindowOrder().front().id()) pending_focus_window = WindowOrder().front();
}
void CatalogPresentationState::Apply(SetWindowCatalogOpenEvent const& event) {
  if (event.forget)
    std::erase_if(child_viewports, [&](auto const& value) { return value.window_id == event.window_id; });
  std::erase_if(window_order, [&](auto const& window) { return window.id() == event.window_id; });
  if (event.open) {
    auto identity = CatalogWindow::ptr::Declare(ae::CreateWith{*domain}
        .with_id(event.window_id).with_flags(kLazyPrefabLinkFlags));
    window_order.insert(window_order.begin(), std::move(identity));
  }
  NoteMaterializedChange();
}
WindowHolder* WindowCatalog::FindHolderForWindow(ae::ObjId window_id) {
  persisted.list.Load();
  for (auto& row : persisted.list->rows) {
    row.Load();
    WindowHolder* holder = AsHolder(*row);
    if (holder->window.id() == window_id) {
      return holder;
    }
  }
  return nullptr;
}
WindowHolder* WindowCatalog::FindHolderForWindow(CatalogWindow const& window) {
  return FindHolderForWindow(window.obj_id);
}
std::size_t WindowCatalog::RowIndexForHolder(WindowHolder const& holder) {
  persisted.list.Load();
  auto& rows = persisted.list->rows;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    rows[i].Load();
    if (AsHolder(*rows[i]) == &holder) {
      return i;
    }
  }
  return rows.size();
}
void WindowCatalog::MaterializeCatalogStrings(int language_index) {
  persisted.texts.label_add->MaterializeLanguage(language_index);
  persisted.texts.label_open->MaterializeLanguage(language_index);
  persisted.texts.label_delete->MaterializeLanguage(language_index);
  if (persisted.texts.label_language.id().is_valid())
    persisted.texts.label_language->MaterializeLanguage(language_index);
  persisted.texts.window_title_prefix->MaterializeLanguage(language_index);
  persisted.texts.list_row_title_format->MaterializeLanguage(language_index);
  persisted.texts.list_row_title_closed_suffix->MaterializeLanguage(
      language_index);
  persisted.texts.label_close.Load();
  persisted.texts.label_close->MaterializeLanguage(language_index);
  if (persisted.main_window.is_loaded()) {
    MainPresented(*this).presenter->title->MaterializeLanguage(language_index);
  }
}
void WindowCatalog::SelectHolder(WindowHolder::ptr holder) {
  if (holder.id().is_valid()) {
    holder.SetFlags(kLazyPrefabLinkFlags);
    holder.Reset();
  }
  auto event = CloneCatalogEvent(*this, &CatalogEventPrefabs::selection);
  event->holder = std::move(holder);
  PresentationState().CommitPresentation(std::move(event));
}
namespace {
WindowHolder* FindCurrentHolderById(WindowCatalog& catalog, ae::ObjId holder_id) {
  catalog.persisted.list.Load();
  for (auto const& row : catalog.persisted.list->rows) {
    if (row.id() == holder_id) {
      row.Load();
      return AsHolder(*row);
    }
  }
  return nullptr;  // An accepted UI command may outlive the row's membership.
}
}  // namespace

void WindowCatalog::SubmitListScrollFromUi(ui::UiListScrollAnchor anchor) {
  persisted.list.Load();
  if (anchor.offset_dip < 0) return;
  if (anchor.row_id.is_valid()) {
    // The command identifies the displayed row, never an index into an older
    // mirror. A queued scroll cannot resurrect a removed portable identity.
    if (!FindCurrentHolderById(*this, anchor.row_id)) return;
  } else if (anchor.offset_dip != 0 || !persisted.list->rows.empty()) {
    return;
  }
  auto& state = PresentationState();
  if (state.list_scroll_anchor == anchor) return;
  auto event = CloneCatalogEvent(*this, &CatalogEventPrefabs::list_scroll);
  event->anchor = anchor;
  state.CommitPresentation(std::move(event));
}

void WindowCatalog::SubmitSelectionByIdFromUi(ae::ObjId holder_id) {
  if (auto* holder = FindCurrentHolderById(*this, holder_id)) {
    SelectHolder(WindowHolder::ptr::MakeFromThis(holder));
  }
}

void WindowCatalog::OpenHolderByIdFromUi(ae::ObjId holder_id) {
  if (auto* holder = FindCurrentHolderById(*this, holder_id)) {
    OpenHolderWindow(*holder);
  }
}

void WindowCatalog::SubmitSelectionFromUi(std::size_t row_index) {
  persisted.list.Load();
  if (row_index >= persisted.list->rows.size()) {
    SelectHolder({});
    return;
  }
  persisted.list->rows[row_index].Load();
  SelectHolder(WindowHolder::ptr::MakeFromThis(
      AsHolder(*persisted.list->rows[row_index])));
}
void WindowCatalog::OpenListRowFromUi(std::size_t row_index) {
  SubmitSelectionFromUi(row_index);
  OpenRow(row_index);
}
bool WindowCatalog::IsHolderWindowOpen(WindowHolder const& holder) const {
  auto const& order = PresentationState().window_order;
  return std::any_of(order.begin(), order.end(), [&](auto const& window) {
    return window.id() == holder.window.id();
  });
}

void WindowCatalog::OpenHolderWindow(WindowHolder& holder) {
  if (IsHolderWindowOpen(holder)) {
    ActivateWindow(holder.window);
    return;
  }
  LoadCatalogWindow(holder.window);
  auto open_event = CloneCatalogEvent(*this, &CatalogEventPrefabs::open);
  open_event->window_id = holder.window.id();
  open_event->open = true;
  open_event->forget = false;
  PresentationState().CommitPresentation(std::move(open_event));
  pending_focus_window = WindowIdentity(*this, holder.window.id());
  BindLiveWindowNotifiers(*this, *holder.window);
}
void WindowCatalog::CloseHolderWindow(WindowHolder& holder) {
  // One-shot runtime requests must not keep a closing window alive.
  ae::ObjId const closing_id = holder.window.id();
  if (pending_focus_window.is_valid() &&
      pending_focus_window.id() == closing_id) {
    pending_focus_window = {};
  }
  auto close_event = CloneCatalogEvent(*this, &CatalogEventPrefabs::open);
  close_event->window_id = holder.window.id();
  close_event->open = false;
  close_event->forget = false;
  PresentationState().CommitPresentation(std::move(close_event));
  pending_focus_window = WindowOrder().front();
  UnloadCatalogWindow(holder.window);
  WindowHolder::ptr::MakeFromThis(&holder).Save();
}
void WindowCatalog::AddWindow() {
  ae::Domain& domain = *persisted.list->domain;
  std::uint32_t const number = persisted.next_window_number;
  auto holder = WindowHolder::ptr::Create(ae::CreateWith{domain});
  holder->SetObjectScope(object_scope());
  holder->window_number = number;
  holder->primary_text = persisted.texts.list_row_title_format;
  holder->delete_button = {};
  holder->presenter = {};
  auto window = CloneCatalogPrefab(domain, persisted.window_prefab);
  auto window_body = window.Load();
  holder->window = window;
  holder->window.SetFlags(SetUnloadedDefault(holder->window.flags()));
  CanonicalizeCatalogPresenterReference(*window_body);
  // Clone preserves the supplied internal and external Close graph links.
  if (LoadWindowCloseButton(*window_body)) {
    MarkWindowCloseButtonUnloadedByDefault(*window_body);
  }
  // Capture the initial base only after the holder's persistent links exist.
  InitializeRuntimeNode(*holder, *this);
  BindLiveWindowNotifiers(*this, *window_body);
  auto add = CloneCatalogEvent(*this, &CatalogEventPrefabs::add);
  add->holder = holder;
  Commit(std::move(add));
  if (local_window_lifecycle_enabled)
    persisted.device_state->AllowWindowObservation(holder->window.id());
  SelectHolder(holder);
  OpenHolderWindow(*holder);
}
void WindowCatalog::OpenRow(std::size_t row_index) {
  persisted.list.Load();
  if (row_index >= persisted.list->rows.size()) {
    return;
  }
  persisted.list->rows[row_index].Load();
  OpenHolderWindow(*AsHolder(*persisted.list->rows[row_index]));
}
void WindowCatalog::OpenSelected() {
  if (!SelectedHolder().is_valid()) {
    return;
  }
  auto holder = SelectedHolder();
  holder.Load();
  OpenHolderWindow(*holder);
}
void WindowCatalog::DeleteSelected() {
  if (!SelectedHolder().is_valid()) {
    return;
  }
  WindowHolder::ptr target = SelectedHolder();
  target.Load();
  if (IsHolderWindowOpen(*target)) CloseHolderWindow(*target);
  auto forget = CloneCatalogEvent(*this, &CatalogEventPrefabs::open);
  forget->window_id = target->window.id();
  forget->open = false;
  forget->forget = true;
  PresentationState().CommitPresentation(std::move(forget));
  if (PresentationState().list_scroll_anchor.row_id == target.id()) {
    auto const index = RowIndexForHolder(*target);
    auto const& rows = persisted.list->rows;
    ae::ObjId next_row;
    if (index + 1 < rows.size()) next_row = rows[index + 1].id();
    else if (index > 0) next_row = rows[index - 1].id();
    auto scroll = CloneCatalogEvent(*this, &CatalogEventPrefabs::list_scroll);
    scroll->anchor = {next_row, 0};
    PresentationState().CommitPresentation(std::move(scroll));
  }
  SelectHolder({});
  auto remove = CloneCatalogEvent(*this, &CatalogEventPrefabs::remove);
  remove->holder = target;
  Commit(std::move(remove));
  if (local_window_lifecycle_enabled)
    persisted.device_state->ForgetWindow(target->window.id());
  if (target->window.is_loaded()) {
    UnloadCatalogWindow(target->window);
  }
}
void WindowCatalog::EnableLocalWindowLifecycle() {
  local_window_lifecycle_enabled = true;
  std::set<ae::ObjId> live{persisted.main_window.id()};
  for (auto const& row : persisted.list->rows)
    live.insert(static_cast<WindowHolder const&>(*row).window.id());
  // A portable USER import can temporarily omit windows that this device
  // remembers. Keep their LOCAL preferences until an explicit local Delete;
  // only native callbacks are filtered by the current portable membership.
  persisted.device_state->SetWindowObservationTargets(std::move(live));
}
void WindowCatalog::UserCloseWindow(ae::ObjId window_obj_id) {
  WindowHolder* holder = FindHolderForWindow(window_obj_id);
  if (holder == nullptr) {
    return;
  }
  if (!holder->window.is_loaded()) {
    return;
  }
  CloseHolderWindow(*holder);
}
void WindowCatalog::ClearPendingFocusWindow() {
  pending_focus_window = {};
}
void WindowCatalog::RefreshChromeButtonEnabledState() {
  // Open/Delete expose selection-derived enabled state through their presenter
  // getter. Their authored portable button layers remain unchanged.
}
}  // namespace apptraverse
