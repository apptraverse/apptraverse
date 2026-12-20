#pragma once
#include <jni.h>
#include "editor_ui_model.h"
namespace apptraverse::example::shared_editor::gui {
class EditorAndroidPresenter : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeDocumentPresenter", EditorAndroidPresenter, ui::UiTextControlPresenter, 0)
 protected:
  EditorAndroidPresenter() = default;
 public:
  explicit EditorAndroidPresenter(ae::ObjProp p) : UiTextControlPresenter{p} {}
  template<class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_); }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
  void Edited(std::string text);
  void Selection(std::uint64_t start, std::uint64_t end);
  void Command(unsigned action);
 private:
  jobject view_{};
  std::string native_text_;
  std::uint64_t shown_revision_{}, edit_sequence_{};
};
ui::UiTextControlPresenter::ptr CreateAndroidCredentials(ae::Domain& domain);
EditorLogoPresenter::ptr CreateAndroidLogo(ae::Domain& domain);
}
