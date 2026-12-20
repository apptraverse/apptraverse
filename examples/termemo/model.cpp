#include "model.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <string_view>
#include <utility>

#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/runtime_node.h"

namespace apptraverse::example::termemo {
namespace {

APPTRAVERSE_REGISTER(CatalogState);
APPTRAVERSE_REGISTER(CatalogEvent);

constexpr std::string_view kFolderPrefix = "folder:";

CatalogLocalValue InitialState() {
  return {.workspace = {}, .selected = {}, .top = {}, .filter = {},
          .favorites = false, .maximized = false, .expanded = {}, .draft = DraftKind::None,
          .draft_folder = {}, .draft_path = {}, .draft_revision = {},
          .draft_title = {}, .draft_text = {}, .draft_pinned = false};
}

void ClearDraft(CatalogLocalValue& state) {
  state.draft = DraftKind::None;
  state.draft_folder.clear();
  state.draft_path.clear();
  state.draft_revision.clear();
  state.draft_title.clear();
  state.draft_text.clear();
  state.draft_pinned = false;
}

std::string_view ParentPath(std::string_view relative) {
  auto const separator = relative.rfind('/');
  return separator == std::string_view::npos ? std::string_view{} : relative.substr(0, separator);
}

std::string_view LeafName(std::string_view relative) {
  auto const separator = relative.rfind('/');
  return separator == std::string_view::npos ? relative : relative.substr(separator + 1);
}

std::string FoldAscii(std::string_view value) {
  std::string result{value};
  for (char& ch : result) {
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  }
  return result;
}

bool Matches(CommandFile const& item, std::string const& needle) {
  if (needle.empty()) return true;
  return FoldAscii(item.title).find(needle) != std::string::npos ||
         FoldAscii(item.text).find(needle) != std::string::npos ||
         FoldAscii(item.relative_path).find(needle) != std::string::npos;
}

std::vector<CatalogRow> BuildRows(WorkspaceFiles const& files, CatalogLocalValue const& local) {
  std::vector<CatalogRow> rows;
  auto const needle = FoldAscii(local.filter);
  if (local.favorites || !needle.empty()) {
    for (auto const& item : files.commands) {
      if ((!local.favorites || item.pinned) && Matches(item, needle)) {
        rows.push_back({item.id, item.pinned ? "[*] " + item.title : item.title, false});
      }
    }
    return rows;
  }

  std::map<std::string_view, std::vector<std::string_view>> child_folders;
  std::map<std::string_view, std::vector<CommandFile const*>> child_commands;
  for (auto const& folder : files.folders) {
    if (!folder.empty()) child_folders[ParentPath(folder)].push_back(folder);
  }
  for (auto const& item : files.commands) child_commands[ParentPath(item.relative_path)].push_back(&item);
  auto append = [&](auto const& self, std::string_view path, std::size_t depth) -> void {
    std::string const indent(depth * 3, ' ');
    if (auto const found = child_folders.find(path); found != child_folders.end()) {
      for (auto const folder : found->second) {
        std::string key{kFolderPrefix};
        key.append(folder);
        auto const expanded = std::ranges::find(local.expanded, key) != local.expanded.end();
        rows.push_back({key, indent + (expanded ? "[-] " : "[+] ") + std::string{LeafName(folder)}, true});
        if (expanded) self(self, folder, depth + 1);
      }
    }
    if (auto const found = child_commands.find(path); found != child_commands.end()) {
      for (auto const* item : found->second) {
        rows.push_back({item->id, indent + (item->pinned ? "[*] " : "") + item->title, false});
      }
    }
  };
  append(append, {}, 0);
  return rows;
}

bool ValidDraftLabel(std::string const& title) {
  return title.find_first_not_of(" \r\n\t") != std::string::npos &&
         title.find_first_of("\r\n") == std::string::npos;
}

}  // namespace

void RegisterCatalogTypes() {
  EnsureCoreObjectRegistration();
  EnsureClientLocalStateRegistration();
  (void)&g_apptraverse_registrar_CatalogState;
  (void)&g_apptraverse_registrar_CatalogEvent;
}

CatalogState::ptr CreateCatalogState(ae::Domain& domain) {
  auto state = CatalogState::ptr::Create(ae::CreateWith{domain}.with_id(kCatalogStateId));
  state->value_ = InitialState();
  state->change_prefab_ = CatalogEvent::ptr::Create(ae::CreateWith{domain}.with_id(kCatalogStatePrefabId));
  auto& prefab = state->change_prefab_;
  prefab->state = InitialState();
  auto scope = prefab->object_scope();
  scope.is_constant = true;
  prefab->SetObjectScope(scope);
  prefab.SetFlags(prefab.flags() | ae::ObjFlags::kUnloadedByDefault);
  InitializeRuntimeNode(*state);
  return state;
}

void CatalogState::Change(CatalogLocalValue next) {
  if (value_ == next) return;
  auto prefab = change_prefab_;
  auto source = prefab.Load();
  if (!source) {
    WriteFatalStderr("fatal: Termemo is missing its LOCAL Event prefab\n");
    std::abort();
  }
  auto clone = CloneCanonicalRoot(*domain, *source, *domain,
      {.stable_origin = prefab.id(), .stable_prefab_ids = {prefab.id()}});
  if (!clone) {
    WriteFatalStderr("fatal: Termemo could not clone its LOCAL Event prefab\n");
    std::abort();
  }
  auto event = CatalogEvent::ptr{std::move(clone.root)};
  event->state = std::move(next);
  CommitLocal(std::move(event));
}

void CatalogState::Apply(CatalogEvent const& event) {
  value_ = event.state;
  NoteMaterializedChange();
}

bool CatalogState::ReadFiles(std::string const& path) {
  auto location = WorkspacePathFromUtf8(path);
  if (!location) {
    status_ = std::move(location.error);
    return false;
  }
  auto scanned = ReadWorkspace(*location.value);
  if (!scanned) {
    status_ = std::move(scanned.error);
    return false;
  }
  workspace_root_ = std::move(*location.value);
  files_ = std::move(*scanned.value);
  return true;
}

void CatalogState::Prepare() {
  if (!change_prefab_.is_valid()) {
    WriteFatalStderr("fatal: Termemo loaded a catalog without its LOCAL Event prefab\n");
    std::abort();
  }
  workspace_available_ = !value_.workspace.empty() && ReadFiles(value_.workspace);
  Publish();
}

bool CatalogState::CheckUnsaved() {
  if (value_.draft == DraftKind::None) return true;
  Report("Save or discard the current draft first.");
  return false;
}

void CatalogState::OpenWorkspace(std::string const& path) {
  if (path == value_.workspace) {
    Refresh();
    return;
  }
  if (!CheckUnsaved()) return;
  if (!ReadFiles(path)) {
    Publish();
    return;
  }
  workspace_available_ = true;
  auto next = InitialState();
  next.workspace = path;
  next.maximized = value_.maximized;
  Change(std::move(next));
  Report("Workspace opened.");
}

void CatalogState::Refresh() {
  if (value_.workspace.empty()) {
    Report("Open a workspace folder.");
    return;
  }
  workspace_available_ = ReadFiles(value_.workspace);
  if (workspace_available_) status_ = "Workspace refreshed.";
  Publish();
}

void CatalogState::Filter(std::string const& filter) {
  auto next = value_;
  next.filter = filter;
  Change(std::move(next));
  Publish();
}

void CatalogState::Favorites(bool enabled) {
  auto next = value_;
  next.favorites = enabled;
  Change(std::move(next));
  Publish();
}

void CatalogState::SetMaximized(bool enabled) {
  auto next = value_;
  next.maximized = enabled;
  Change(std::move(next));
}

void CatalogState::Select(std::string const& key) {
  if (key.empty()) return;
  auto const row = std::ranges::find(view_.rows, key, &CatalogRow::key);
  if (row == view_.rows.end()) return;  // A refresh may have removed a queued row.
  if (key != value_.selected && !CheckUnsaved()) return;
  auto next = value_;
  next.selected = key;
  if (row->folder) {
    auto const existing = std::ranges::find(next.expanded, key);
    if (existing == next.expanded.end()) next.expanded.push_back(key);
    else next.expanded.erase(existing);
  }
  Change(std::move(next));
  status_.clear();
  Publish();
}

void CatalogState::Scroll(std::string const& key) {
  if (value_.top == key) return;
  if (std::ranges::find(view_.rows, key, &CatalogRow::key) == view_.rows.end()) return;
  auto next = value_;
  next.top = key;
  Change(std::move(next));
  Publish();
}

CommandFile const* CatalogState::FindCommand(std::string_view id) const {
  auto const found = std::ranges::find(files_.commands, id, &CommandFile::id);
  return found == files_.commands.end() ? nullptr : &*found;
}

CommandFile const* CatalogState::SelectedCommand() const {
  return workspace_available_ ? FindCommand(value_.selected) : nullptr;
}

std::string CatalogState::SelectedFolder() const {
  if (value_.selected.starts_with(kFolderPrefix)) {
    auto const folder = value_.selected.substr(kFolderPrefix.size());
    if (std::ranges::find(files_.folders, folder) != files_.folders.end()) return folder;
  }
  auto const* item = SelectedCommand();
  return item != nullptr ? std::string{ParentPath(item->relative_path)} : std::string{};
}

void CatalogState::BeginDraft(DraftKind kind) {
  if (!workspace_available_ || !CheckUnsaved()) return;
  auto next = value_;
  next.draft = kind;
  next.draft_folder = SelectedFolder();
  Change(std::move(next));
  Report(kind == DraftKind::Folder ? "Enter a folder name, then choose Save."
                                 : "Enter a name and command, then choose Save.");
}

void CatalogState::NewCommand() { BeginDraft(DraftKind::Command); }
void CatalogState::NewFolder() { BeginDraft(DraftKind::Folder); }

void CatalogState::EditTitle(std::string const& title) { Edit(title, true); }
void CatalogState::EditText(std::string const& text) { Edit(text, false); }

void CatalogState::Edit(std::string const& input, bool title) {
  if (!title && value_.draft == DraftKind::Folder) return;
  auto next = value_;
  auto const* item = SelectedCommand();
  if (next.draft == DraftKind::None) {
    if (item == nullptr) return;
    if (input == (title ? item->title : item->text)) return;
    next.draft = DraftKind::Existing;
    next.draft_folder = SelectedFolder();
    next.draft_path = item->relative_path;
    next.draft_revision = item->revision;
    next.draft_title = item->title;
    next.draft_text = item->text;
    next.draft_pinned = item->pinned;
  }
  (title ? next.draft_title : next.draft_text) = input;
  if (next.draft == DraftKind::Existing && item != nullptr &&
      next.draft_revision == item->revision && next.draft_path == item->relative_path &&
      next.draft_title == item->title && next.draft_text == item->text &&
      next.draft_pinned == item->pinned) {
    ClearDraft(next);
  }
  Change(std::move(next));
  status_.clear();
  Publish();
}

void CatalogState::FinishMutation(CatalogLocalValue next, std::string message) {
  // A successful file operation must stay successful even if a concurrent
  // external change makes the following directory scan unavailable.
  Change(std::move(next));
  workspace_available_ = ReadFiles(value_.workspace);
  if (workspace_available_) status_ = std::move(message);
  Publish();
}

void CatalogState::Save() {
  if (!workspace_available_ || value_.draft == DraftKind::None) return;
  if (!ValidDraftLabel(value_.draft_title)) {
    Report("Enter a name on one line.");
    return;
  }
  auto next = value_;
  auto const& location = workspace_root_;
  if (value_.draft == DraftKind::Folder) {
    auto error = CreateFolder(location, value_.draft_folder, value_.draft_title);
    if (!error.empty()) {
      Report(std::move(error));
      return;
    }
    next.selected = std::string{kFolderPrefix} + value_.draft_folder;
    if (!value_.draft_folder.empty()) next.selected += '/';
    next.selected += value_.draft_title;
    if (!value_.draft_folder.empty()) {
      std::string const parent = std::string{kFolderPrefix} + value_.draft_folder;
      if (std::ranges::find(next.expanded, parent) == next.expanded.end()) next.expanded.push_back(parent);
    }
    ClearDraft(next);
    FinishMutation(std::move(next), "Folder created.");
    return;
  }
  auto saved = value_.draft == DraftKind::Command
      ? CreateCommand(location, value_.draft_folder, value_.draft_title, value_.draft_text, value_.draft_pinned)
      : SaveCommand(location,
          {.id = value_.selected, .relative_path = value_.draft_path,
           .title = {}, .text = {}, .pinned = false, .revision = value_.draft_revision},
          value_.draft_title, value_.draft_text, value_.draft_pinned);
  if (!saved) {
    auto error = std::move(saved.error);
    workspace_available_ = ReadFiles(value_.workspace);
    Report(std::move(error));
    return;
  }
  next.selected = saved.value->id;
  if (value_.draft == DraftKind::Command) {
    next.favorites = false;
    next.filter.clear();
    if (!value_.draft_folder.empty()) {
      std::string const parent = std::string{kFolderPrefix} + value_.draft_folder;
      if (std::ranges::find(next.expanded, parent) == next.expanded.end()) next.expanded.push_back(parent);
    }
  }
  ClearDraft(next);
  FinishMutation(std::move(next), "Command saved.");
}

void CatalogState::TogglePin() {
  auto next = value_;
  if (next.draft == DraftKind::Folder) return;
  if (next.draft != DraftKind::None) {
    next.draft_pinned = !next.draft_pinned;
    Change(std::move(next));
    Publish();
    return;
  }
  auto const* item = SelectedCommand();
  if (item == nullptr) return;
  auto saved = SaveCommand(workspace_root_, *item, item->title, item->text, !item->pinned);
  if (!saved) {
    auto error = std::move(saved.error);
    workspace_available_ = ReadFiles(value_.workspace);
    Report(std::move(error));
    return;
  }
  FinishMutation(std::move(next), saved.value->pinned ? "Added to favorites." : "Removed from favorites.");
}

void CatalogState::Delete() {
  if (!CheckUnsaved()) return;
  auto const* item = SelectedCommand();
  if (item == nullptr) return;
  auto error = DeleteCommand(workspace_root_, *item);
  if (!error.empty()) {
    Report(std::move(error));
    return;
  }
  auto next = value_;
  next.selected.clear();
  FinishMutation(std::move(next), "Command deleted.");
}

void CatalogState::Copy() {
  if (view_.can_copy && on_copy) on_copy(view_.draft_text);
}

void CatalogState::Discard() {
  if (value_.draft == DraftKind::None) return;
  auto next = value_;
  ClearDraft(next);
  Change(std::move(next));
  Report("Draft discarded.");
}

void CatalogState::Report(std::string message) {
  status_ = std::move(message);
  Publish();
}

void CatalogState::Publish() {
  auto const* item = SelectedCommand();
  auto const draft = value_.draft != DraftKind::None;
  auto const folder_draft = value_.draft == DraftKind::Folder;
  auto const conflict = value_.draft == DraftKind::Existing &&
        (item == nullptr || item->relative_path != value_.draft_path || item->revision != value_.draft_revision);
  CatalogView view{
      .workspace = value_.workspace, .selected = value_.selected, .top = value_.top, .filter = value_.filter,
      .draft_title = draft ? value_.draft_title : item != nullptr ? item->title : std::string{},
      .draft_text = draft ? value_.draft_text : item != nullptr ? item->text : std::string{},
      .status = status_, .favorites = value_.favorites,
      .dirty = draft, .pinned = draft ? value_.draft_pinned : item != nullptr && item->pinned,
      .can_save = workspace_available_ && draft && !conflict && ValidDraftLabel(value_.draft_title),
      .can_edit = draft || item != nullptr, .can_edit_text = (draft || item != nullptr) && !folder_draft,
      .can_copy = false, .can_delete = item != nullptr && !draft,
      .can_pin = workspace_available_ && !folder_draft && (draft || item != nullptr),
      .can_create = workspace_available_ && !draft, .conflict = conflict,
      .rows = workspace_available_ ? BuildRows(files_, value_) : std::vector<CatalogRow>{}};
  view.can_copy = view.can_edit_text && !view.draft_text.empty();
  if (conflict && workspace_available_) {
    view.status = "The command file changed outside Termemo. The draft is kept. Copy it or discard it and reopen the file.";
  } else if (view.status.empty() && value_.workspace.empty()) {
    view.status = "Open a folder to start.";
  }
  view_ = std::move(view);
  if (on_changed) on_changed();
}

int CatalogState::Finish() {
  on_changed = {};
  on_copy = {};
  SetJournalRetentionPolicy({.max_events = 0});
  CompactJournal(SystemUtcMicros());
  if (!journal.empty()) {
    WriteFatalStderr("fatal: Termemo could not compact LOCAL state\n");
    return 1;
  }
  return 0;
}

}  // namespace apptraverse::example::termemo
