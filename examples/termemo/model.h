#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "apptraverse/client_local_state.h"
#include "apptraverse/event_for.h"
#include "apptraverse/node_for.h"
#include "files.h"

namespace apptraverse::example::termemo {

inline const ae::ObjId kCatalogStateId{0x544D0002};
inline const ae::ObjId kCatalogStatePrefabId{0x544D0003};

enum class DraftKind { None, Existing, Command, Folder };

struct CatalogLocalValue {
  std::string workspace;
  std::string selected;
  std::string top;
  std::string filter;
  bool favorites;
  bool maximized;
  std::vector<std::string> expanded;
  DraftKind draft;
  std::string draft_folder;
  std::string draft_path;
  std::string draft_revision;
  std::string draft_title;
  std::string draft_text;
  bool draft_pinned;

  AE_REFLECT_MEMBERS(workspace, selected, top, filter, favorites, maximized, expanded, draft,
                     draft_folder, draft_path, draft_revision, draft_title,
                     draft_text, draft_pinned)
  bool operator==(CatalogLocalValue const&) const = default;
};

struct CatalogRow {
  std::string key;
  std::string label;
  bool folder;
  bool operator==(CatalogRow const&) const = default;
};

struct CatalogView {
  std::string workspace;
  std::string selected;
  std::string top;
  std::string filter;
  std::string draft_title;
  std::string draft_text;
  std::string status;
  bool favorites{};
  bool dirty{};
  bool pinned{};
  bool can_save{};
  bool can_edit{};
  bool can_edit_text{};
  bool can_copy{};
  bool can_delete{};
  bool can_pin{};
  bool can_create{};
  bool conflict{};
  std::vector<CatalogRow> rows;
};

class CatalogEvent;

class CatalogState : public NodeFor<CatalogState, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::CatalogState",
                           CatalogState, ClientLocalState, 0)
 protected:
  CatalogState() = default;

 public:
  explicit CatalogState(ae::ObjProp property) : NodeFor{property} {}

  AE_OBJECT_REFLECT(AE_MMBR(value_), AE_MMBR(change_prefab_))
  template <class D> void Load(ae::Version<0>, D& data) {
    data(base_, value_, change_prefab_);
  }
  template <class D> void Save(ae::Version<0>, D& data) const {
    data(base_, value_, change_prefab_);
  }

  CatalogView const& View() const { return view_; }
  CatalogLocalValue const& LocalValue() const { return value_; }
  ae::ObjPtr<CatalogEvent> const& ChangePrefab() const { return change_prefab_; }

  void Prepare();
  void OpenWorkspace(std::string const& path);
  void Refresh();
  void Filter(std::string const& filter);
  void Favorites(bool enabled);
  void SetMaximized(bool enabled);
  void Select(std::string const& key);
  void Scroll(std::string const& key);
  void EditTitle(std::string const& title);
  void EditText(std::string const& text);
  void NewCommand();
  void NewFolder();
  void Save();
  void TogglePin();
  void Delete();
  void Copy();
  void Discard();

  void Apply(CatalogEvent const& event);
  int Finish();

  std::function<void()> on_changed;
  std::function<void(std::string const&)> on_copy;

 private:
  friend CatalogState::ptr CreateCatalogState(ae::Domain&);

  void Change(CatalogLocalValue next);
  void Publish();
  void Report(std::string message);
  bool CheckUnsaved();
  void BeginDraft(DraftKind kind);
  void Edit(std::string const& value, bool title);
  std::string SelectedFolder() const;
  CommandFile const* SelectedCommand() const;
  CommandFile const* FindCommand(std::string_view id) const;
  bool ReadFiles(std::string const& path);
  void FinishMutation(CatalogLocalValue next, std::string status);

  CatalogLocalValue value_;
  ae::ObjPtr<CatalogEvent> change_prefab_;
  std::filesystem::path workspace_root_;
  WorkspaceFiles files_;
  std::string status_;
  CatalogView view_;
  bool workspace_available_{};
};

class CatalogEvent : public EventFor<CatalogState, CatalogEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::CatalogEvent",
                           CatalogEvent, Event, 0)
 protected:
  CatalogEvent() = default;

 public:
  explicit CatalogEvent(ae::ObjProp property) : EventFor{property} {}
  CatalogLocalValue state;
  AE_OBJECT_REFLECT(AE_MMBR(state))
};

void RegisterCatalogTypes();
CatalogState::ptr CreateCatalogState(ae::Domain& domain);

}  // namespace apptraverse::example::termemo
