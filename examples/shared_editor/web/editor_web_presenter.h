#pragma once
#include <emscripten/val.h>
#include "editor_ui_model.h"
namespace apptraverse::example::shared_editor::gui {
class EditorWebPresenter : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeDocumentPresenter", EditorWebPresenter, ui::UiTextControlPresenter, 0)
 protected:
  EditorWebPresenter() = default;
 public:
  explicit EditorWebPresenter(ae::ObjProp p) : UiTextControlPresenter{p} {}
  template<class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_); }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
  void Edited(std::string value);
  void Selection(std::uint64_t start, std::uint64_t end);
  void Command(unsigned action);
 private:
  emscripten::EM_VAL element_{nullptr};
  std::uint64_t shown_revision_{}, edit_sequence_{};
};
void ConfigureWebUi();
EditorLogoPresenter::ptr CreateWebLogo(ae::Domain& domain);
}
