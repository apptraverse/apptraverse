#pragma once
#include <gtk/gtk.h>
#include "editor_ui_model.h"
namespace apptraverse::example::shared_editor::gui {
class EditorLinuxPresenter : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeDocumentPresenter", EditorLinuxPresenter, ui::UiTextControlPresenter, 0)
 protected:
  EditorLinuxPresenter() = default;
 public:
  explicit EditorLinuxPresenter(ae::ObjProp p) : UiTextControlPresenter{p} {}
  template<class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_); }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
 private:
  static void Changed(GtkTextBuffer*, gpointer);
  static void Selection(GtkTextBuffer*, GtkTextIter*, GtkTextMark*, gpointer);
  static gboolean Key(GtkWidget*, GdkEventKey*, gpointer);
  static gboolean Draw(GtkWidget*, cairo_t*, gpointer);
  GtkWidget* widget_{};
  GtkWidget* input_{};
  bool applying_{};
  std::uint64_t shown_revision_{}, edit_sequence_{};
};
void ConfigureLinuxUi();
EditorLogoPresenter::ptr CreateLinuxLogo(ae::Domain& domain);
}
