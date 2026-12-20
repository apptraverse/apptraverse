#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "apptraverse/client_local_state.h"
#include "apptraverse/node_for.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_text_control.h"
#include "model.h"

namespace apptraverse::example::termemo {

inline const ae::ObjId kWindowsCatalogRootId{0x43A71001};
inline constexpr char kCatalogProfileName[] = "TermemoS0";

enum ControlId : std::uint32_t {
  kChooseWorkspace = 6101, kRefresh, kFavorites, kNewFolder, kNewCommand,
  kSave, kPin, kCopy, kDelete, kDiscard, kUseLocalWorkspace, kTheme,
  kStatus = 6120, kSearch, kCatalogList, kTitle, kCommand, kWorkspace,
  kSearchLabel, kTitleLabel, kCommandLabel,
};

enum class CatalogAction : std::uint8_t {
  ChooseWorkspace, UseLocalWorkspace, Refresh, Favorites, NewFolder, NewCommand,
  Save, Pin, Copy, Delete, Discard, Theme,
};

enum class CatalogField : std::uint8_t { Search, Title, Command };

class CatalogButton : public NodeFor<CatalogButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::CatalogButton",
                           CatalogButton, ui::UiPushButton, 0)
 protected:
  CatalogButton() = default;
 public:
  explicit CatalogButton(ae::ObjProp property) : NodeFor{property} {}
  CatalogState::ptr catalog;
  CatalogAction action;
  AE_OBJECT_REFLECT(AE_MMBR(catalog), AE_MMBR(action))
  template <class Archive> void Load(ae::Version<0>, Archive& archive) {
    archive(base_, catalog, action);
  }
  template <class Archive> void Save(ae::Version<0>, Archive& archive) const {
    archive(base_, catalog, action);
  }
  void HandlePushButtonClicked() override;
  std::function<void()> request_workspace;
  std::function<void(std::string const&)> request_delete;
  std::function<void()> open_default;
  std::function<void()> change_theme;
};

class CatalogInput : public NodeFor<CatalogInput, ui::UiTextControl> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::CatalogInput",
                           CatalogInput, ui::UiTextControl, 0)
 protected:
  CatalogInput() = default;
 public:
  explicit CatalogInput(ae::ObjProp property) : NodeFor{property} {}
  CatalogState::ptr catalog;
  CatalogField field;
  AE_OBJECT_REFLECT(AE_MMBR(catalog), AE_MMBR(field))
  template <class Archive> void Load(ae::Version<0>, Archive& archive) {
    archive(base_, catalog, field);
  }
  template <class Archive> void Save(ae::Version<0>, Archive& archive) const {
    archive(base_, catalog, field);
  }
  void HandleTextEdited() override;
};

class CatalogTopRowChanged;

class CatalogList : public NodeFor<CatalogList, ui::UiListContainer> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::CatalogList",
                           CatalogList, ui::UiListContainer, 0)
 protected:
  CatalogList() = default;
 public:
  explicit CatalogList(ae::ObjProp property) : NodeFor{property} {}
  CatalogState::ptr catalog;
  ui::UiListRow::ptr row_prefab;
  ui::ReplaceUiListRowsEvent::ptr replace_prefab;
  ui::SetUiListSelectionEvent::ptr select_prefab;
  ae::ObjPtr<CatalogTopRowChanged> top_prefab;
  ae::ObjId top_row;
  AE_OBJECT_REFLECT(AE_MMBR(catalog), AE_MMBR(row_prefab), AE_MMBR(replace_prefab),
                    AE_MMBR(select_prefab), AE_MMBR(top_prefab), AE_MMBR(top_row))
  template <class Archive> void Load(ae::Version<0>, Archive& archive) {
    archive(base_, catalog, row_prefab, replace_prefab, select_prefab, top_prefab, top_row);
  }
  template <class Archive> void Save(ae::Version<0>, Archive& archive) const {
    archive(base_, catalog, row_prefab, replace_prefab, select_prefab, top_prefab, top_row);
  }
  void HandleListRowSelectionChanged(std::size_t index) override;
  void ObserveTopRow(ae::ObjId row);
  void Project(CatalogView const& view);
  void Apply(CatalogTopRowChanged const& event);
  using ui::UiListContainer::Apply;
 private:
  std::vector<CatalogRow> presented_rows_;
};

class CatalogTopRowChanged : public EventFor<CatalogList, CatalogTopRowChanged> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::CatalogTopRowChanged",
                           CatalogTopRowChanged, Event, 0)
 protected:
  CatalogTopRowChanged() = default;
 public:
  explicit CatalogTopRowChanged(ae::ObjProp property) : EventFor{property} {}
  ae::ObjId row;
  AE_OBJECT_REFLECT(AE_MMBR(row))
};

class WindowsCatalogListPresenter
    : public ui::windows::WinListContainerPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::WindowsCatalogListPresenter",
                           WindowsCatalogListPresenter,
                           ui::windows::WinListContainerPresenter, 0)
 protected:
  WindowsCatalogListPresenter() = default;
 public:
  explicit WindowsCatalogListPresenter(ae::ObjProp property)
      : WinListContainerPresenter{property} {}
  template <class Archive> void Load(ae::Version<0>, Archive& archive) { archive(base_); }
  template <class Archive> void Save(ae::Version<0>, Archive& archive) const { archive(base_); }
  std::optional<ui::UiListScrollAnchor> PresentationScrollAnchor() const override;
  void SubmitListScrollFromUi(ui::UiListScrollAnchor value) override;
 protected:
  std::string ResolveAccessibleName(int) const override;
};

class WindowsCatalogDesktopPresenter
    : public ui::windows::WinDesktopWindowPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::WindowsCatalogDesktopPresenter",
                           WindowsCatalogDesktopPresenter,
                           ui::windows::WinDesktopWindowPresenter, 0)
 protected:
  WindowsCatalogDesktopPresenter() = default;
 public:
  explicit WindowsCatalogDesktopPresenter(ae::ObjProp property)
      : WinDesktopWindowPresenter{property} {}
  CatalogState::ptr catalog;
  AE_OBJECT_REFLECT(AE_MMBR(catalog))
  template <class Archive> void Load(ae::Version<0>, Archive& archive) { archive(base_, catalog); }
  template <class Archive> void Save(ae::Version<0>, Archive& archive) const { archive(base_, catalog); }
  std::optional<bool> SavedMaximization() const override;
  void ObserveMaximized(bool maximized) override;
};

class WindowsCatalog : public NodeFor<WindowsCatalog> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::termemo::WindowsCatalog",
                           WindowsCatalog, Node, 0)
 protected:
  WindowsCatalog() = default;
 public:
  explicit WindowsCatalog(ae::ObjProp property) : NodeFor{property} {}
  CatalogState::ptr catalog;
  ui::UiDesktopWindow::ptr window;
  ui::UiTextControl::ptr status, workspace;
  CatalogInput::ptr search, title, command;
  CatalogList::ptr catalog_list;
  std::vector<CatalogButton::ptr> buttons;
  std::vector<ae::ObjPtr<Presenter>> controls;
  AE_OBJECT_REFLECT(AE_MMBR(catalog), AE_MMBR(window), AE_MMBR(status),
      AE_MMBR(workspace), AE_MMBR(search), AE_MMBR(title), AE_MMBR(command),
      AE_MMBR(catalog_list), AE_MMBR(buttons), AE_MMBR(controls))
  template <class Archive> void Load(ae::Version<0>, Archive& archive) {
    archive(base_, catalog, window, status, workspace, search, title, command,
            catalog_list, buttons, controls);
  }
  template <class Archive> void Save(ae::Version<0>, Archive& archive) const {
    archive(base_, catalog, window, status, workspace, search, title, command,
            catalog_list, buttons, controls);
  }
  void Prepare(ui::UiDeviceEnvironment environment, std::string default_path,
               std::function<void()> choose,
               std::function<void(std::string const&)> copy,
               std::function<void(std::string const&)> remove);
  void Project();
};

void RegisterWindowsCatalogTypes();
void BuildWindowsCatalogSupply(ae::RamDomainStorage& backing);

}  // namespace apptraverse::example::termemo
