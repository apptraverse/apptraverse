#pragma once
#include "apptraverse/platform/windows/win_ui_text_control_presenter.h"
#include "editor_ui_model.h"
namespace apptraverse::example::shared_editor::gui {
class EditorWindowsPresenter : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeDocumentPresenter", EditorWindowsPresenter, ui::UiTextControlPresenter, 0)
 protected:
  EditorWindowsPresenter() = default;
 public:
  explicit EditorWindowsPresenter(ae::ObjProp p) : UiTextControlPresenter{p} {}
  template<class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_); }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
  bool OnCommand(std::uint32_t, std::uint16_t) override;
 private:
  static LRESULT CALLBACK Subclass(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
  void SelectionChanged();
  void PaintCarets(HDC dc);
  HWND hwnd_{};
  bool applying_{};
  std::string shown_;
  std::uint64_t shown_revision_{};
  std::uint64_t edit_sequence_{};
  DWORD last_start_{MAXDWORD}, last_end_{MAXDWORD};
  ui::windows::WinAccessibleName accessible_;
};
void ConfigureWindowsUi();
EditorLogoPresenter::ptr CreateWindowsLogo(ae::Domain& domain);
}
