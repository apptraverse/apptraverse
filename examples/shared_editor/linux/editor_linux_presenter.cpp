#include "editor_linux_presenter.h"
#include <algorithm>
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/platform/linux/linux_ui_client_mount.h"
#include "apptraverse/platform/linux/linux_ui_push_button_presenter.h"
#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "apptraverse/platform/linux/linux_ui_text_control_presenter.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "apptraverse/platform/linux/linux_ui_list_presenter.h"
namespace apptraverse::example::shared_editor::gui {
APPTRAVERSE_REGISTER(EditorLinuxPresenter);
class EditorLinuxCredentials : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeCredentialsPresenter",EditorLinuxCredentials,ui::UiTextControlPresenter,0)
 protected:EditorLinuxCredentials()=default;
 public:
  explicit EditorLinuxCredentials(ae::ObjProp p):UiTextControlPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
 private:GtkWidget* input_{};std::uint64_t request_{};
};
APPTRAVERSE_REGISTER(EditorLinuxCredentials);
class EditorLinuxChoice:public ui::linux::LinuxListContainerPresenter{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeChoicePresenter",EditorLinuxChoice,ui::linux::LinuxListContainerPresenter,0)
 protected:EditorLinuxChoice()=default;
 public:
  explicit EditorLinuxChoice(ae::ObjProp p):LinuxListContainerPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  bool EnabledForPresentation()const override{return static_cast<EditorChoice const&>(*container).shown;}
  void OnLoad()override{LinuxListContainerPresenter::OnLoad();atk_object_set_name(gtk_widget_get_accessible(ListWidget()),static_cast<EditorChoice const&>(*container).label->Resolve(0).c_str());}
  void OnModelChanged()override{LinuxListContainerPresenter::OnModelChanged();atk_object_set_name(gtk_widget_get_accessible(ListWidget()),static_cast<EditorChoice const&>(*container).label->Resolve(0).c_str());}
};
APPTRAVERSE_REGISTER(EditorLinuxChoice);
void ConfigureLinuxUi() {
  using namespace ui::linux;
  EnsureLinuxUiPresenterRegistration();
  (void)&g_apptraverse_registrar_EditorLinuxPresenter;
  auto baseline = ReadLinuxDeviceEnvironment();
  ConfigureFactories({
      [](ae::Domain& d) { return LinuxDesktopWindowPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return LinuxTextControlPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return EditorLinuxPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return LinuxPushButtonPresenter::ptr::Create(ae::CreateWith{d}); },
      [baseline](ui::UiDeviceState& device) { device.ObserveEnvironment(baseline, ui::UiEnvironmentReason::kStartup); },
      [](ae::Domain& d) { return EditorLinuxCredentials::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return CreateLinuxLogo(d); },
      [](ae::Domain& d) { return EditorLinuxChoice::ptr::Create(ae::CreateWith{d}); }});
}
void EditorLinuxCredentials::OnLoad(){
  input_=gtk_entry_new();gtk_entry_set_visibility(GTK_ENTRY(input_),FALSE);
  gtk_entry_set_input_purpose(GTK_ENTRY(input_),GTK_INPUT_PURPOSE_PASSWORD);
  atk_object_set_name(gtk_widget_get_accessible(input_),"Account password");
  g_signal_connect(input_,"activate",G_CALLBACK(+[](GtkEntry*,gpointer opaque){
    auto& self=*static_cast<EditorLinuxCredentials*>(opaque);
    auto const& model=static_cast<EditorText const&>(*self.control);
    self.model_proxy->Invoke(model.owner.id(),&EditorUi::Action,model.role==kInvite?kJoin:kLogin);
  }),this);
  gtk_fixed_put(GTK_FIXED(window_presenter->NativeChildParentHandle()),input_,0,0);
  static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window_presenter.operator->())->RegisterChildControl(input_,control_id);
  request_=static_cast<EditorText const&>(*control).credential_request;
  OnModelChanged();
}
void EditorLinuxCredentials::OnModelChanged(){
  auto const& model=static_cast<EditorText const&>(*control);
  atk_object_set_name(gtk_widget_get_accessible(input_),model.accessible_label.c_str());
  gtk_widget_set_sensitive(input_,model.role==kInvite?!model.read_only:!model.document.account_busy);gtk_widget_set_visible(input_,model.visible);
  if(model.credential_request!=request_){
    request_=model.credential_request;
    std::string password=gtk_entry_get_text(GTK_ENTRY(input_));
    if(model.role==kInvite)model_proxy->Invoke(model.owner.id(),&EditorUi::SubmitPrivateJoin,std::move(password));
    else model_proxy->Invoke(model.owner.id(),&EditorUi::SubmitCredentials,model.credential_mode,std::move(password));
  }
  if(model.role==kInvite?model.document.in_room:model.document.signed_in)gtk_entry_set_text(GTK_ENTRY(input_),"");
  auto frame=window_presenter->ResolveChildLayout({0,0,1,1,control_id});
  ui::linux::SetClientMountChildFrameIfChanged(input_,frame.x,frame.y,frame.width,frame.height);
}
void EditorLinuxCredentials::OnUnload(){
  static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(input_);
  g_signal_handlers_disconnect_by_data(input_,this);gtk_widget_destroy(input_);input_=nullptr;
}
void EditorLinuxPresenter::OnLoad() {
  widget_ = gtk_scrolled_window_new(nullptr, nullptr);
  input_ = gtk_text_view_new();
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(input_), GTK_WRAP_WORD_CHAR);
  gtk_text_view_set_monospace(GTK_TEXT_VIEW(input_), TRUE);
  gtk_text_view_set_top_margin(GTK_TEXT_VIEW(input_), 12);
  gtk_text_view_set_left_margin(GTK_TEXT_VIEW(input_), 12);
  atk_object_set_name(gtk_widget_get_accessible(input_), "Shared document");
  gtk_container_add(GTK_CONTAINER(widget_), input_);
  gtk_widget_show(input_);
  auto* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(input_));
  g_signal_connect(buffer, "changed", G_CALLBACK(Changed), this);
  g_signal_connect(buffer, "mark-set", G_CALLBACK(Selection), this);
  g_signal_connect(input_, "key-press-event", G_CALLBACK(Key), this);
  g_signal_connect_after(input_, "draw", G_CALLBACK(Draw), this);
  gtk_widget_set_name(widget_, "apptraverse-control-206");
  gtk_fixed_put(GTK_FIXED(window_presenter->NativeChildParentHandle()), widget_, 0, 0);
  static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window_presenter.operator->())->RegisterChildControl(widget_, control_id);
  OnModelChanged();
}
void EditorLinuxPresenter::OnModelChanged() {
  auto const& model = static_cast<EditorText const&>(*control);
  atk_object_set_name(gtk_widget_get_accessible(input_),model.accessible_label.c_str());
  applying_ = true;
  auto* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(input_));
  if (model.document.edit_sequence >= edit_sequence_) {
    GtkTextIter a, b;
    gtk_text_buffer_get_bounds(buffer, &a, &b);
    auto* old = gtk_text_buffer_get_text(buffer, &a, &b, FALSE);
    if (model.text != old) {
      gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_insert(buffer));
      gtk_text_buffer_get_iter_at_mark(buffer, &b, gtk_text_buffer_get_selection_bound(buffer));
      auto start = gtk_text_iter_get_offset(&a), end = gtk_text_iter_get_offset(&b);
      gtk_text_buffer_set_text(buffer, model.text.c_str(), -1);
      auto count = gtk_text_buffer_get_char_count(buffer);
      gtk_text_buffer_get_iter_at_offset(buffer, &a, std::min(start, count));
      gtk_text_buffer_get_iter_at_offset(buffer, &b, std::min(end, count));
      gtk_text_buffer_select_range(buffer, &a, &b);
    }
    g_free(old);
    shown_revision_ = model.document.revision;
    edit_sequence_ = model.document.edit_sequence;
  }
  gtk_widget_set_sensitive(widget_, model.enabled);
  gtk_text_view_set_editable(GTK_TEXT_VIEW(input_), !model.read_only);
  gtk_widget_show(widget_);
  auto frame = window_presenter->ResolveChildLayout({0, 0, 1, 1, control_id});
  ui::linux::SetClientMountChildFrameIfChanged(widget_, frame.x, frame.y, frame.width, frame.height);
  applying_ = false;
  gtk_widget_queue_draw(input_);
  static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window_presenter.operator->())->RefreshLayout();
}
void EditorLinuxPresenter::Changed(GtkTextBuffer* buffer, gpointer opaque) {
  auto& self = *static_cast<EditorLinuxPresenter*>(opaque);
  if (self.applying_) return;
  GtkTextIter a, b; gtk_text_buffer_get_bounds(buffer, &a, &b);
  auto* text = gtk_text_buffer_get_text(buffer, &a, &b, FALSE);
  auto const& model = static_cast<EditorText const&>(*self.control);
  self.model_proxy->Invoke(model.owner.id(), &EditorUi::ReplaceText, self.shown_revision_, std::string{text}, ++self.edit_sequence_);
  g_free(text);
}
void EditorLinuxPresenter::Selection(GtkTextBuffer* buffer, GtkTextIter*, GtkTextMark* mark, gpointer opaque) {
  auto& self = *static_cast<EditorLinuxPresenter*>(opaque);
  if (self.applying_ || (mark != gtk_text_buffer_get_insert(buffer) && mark != gtk_text_buffer_get_selection_bound(buffer))) return;
  GtkTextIter a, b;
  gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_insert(buffer));
  gtk_text_buffer_get_iter_at_mark(buffer, &b, gtk_text_buffer_get_selection_bound(buffer));
  auto const& model = static_cast<EditorText const&>(*self.control);
  self.model_proxy->Invoke(model.owner.id(), &EditorUi::MoveCaret, self.shown_revision_,
      static_cast<std::uint64_t>(gtk_text_iter_get_offset(&b)), static_cast<std::uint64_t>(gtk_text_iter_get_offset(&a)));
}
gboolean EditorLinuxPresenter::Key(GtkWidget*, GdkEventKey* event, gpointer opaque) {
  if (!(event->state & GDK_CONTROL_MASK)) return FALSE;
  auto key = gdk_keyval_to_lower(event->keyval);
  if (key != GDK_KEY_z && key != GDK_KEY_y) return FALSE;
  auto& self = *static_cast<EditorLinuxPresenter*>(opaque);
  auto const& model = static_cast<EditorText const&>(*self.control);
  unsigned command = key == GDK_KEY_y || (event->state & GDK_SHIFT_MASK) ? kRedo : kUndo;
  self.model_proxy->Invoke(model.owner.id(), &EditorUi::Action, command);
  return TRUE;
}
gboolean EditorLinuxPresenter::Draw(GtkWidget*, cairo_t* dc, gpointer opaque) {
  auto& self = *static_cast<EditorLinuxPresenter*>(opaque);
  auto const& model = static_cast<EditorText const&>(*self.control);
  if (model.document.edit_sequence < self.edit_sequence_) return FALSE;
  auto* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(self.input_));
  unsigned collision = 0;
  for (auto const& peer : model.document.carets) {
    if (peer.uid == model.document.local_uid) continue;
    GtkTextIter position;
    gtk_text_buffer_get_iter_at_offset(buffer, &position, static_cast<int>(std::min<std::uint64_t>(peer.end, gtk_text_buffer_get_char_count(buffer))));
    GdkRectangle rectangle{};
    gtk_text_view_get_iter_location(GTK_TEXT_VIEW(self.input_), &position, &rectangle);
    int x{}, y{};
    gtk_text_view_buffer_to_window_coords(GTK_TEXT_VIEW(self.input_), GTK_TEXT_WINDOW_WIDGET, rectangle.x, rectangle.y, &x, &y);
    unsigned hash = 0; for (unsigned char c : peer.uid) hash = hash * 33 + c;
    double colors[][3] = {{.62,.10,.34},{0,.41,.44},{.24,.29,.67},{.60,.28,0}};
    auto const& color = colors[hash % 4];
    cairo_set_source_rgb(dc, color[0], color[1], color[2]);
    cairo_set_line_width(dc, 2);
    cairo_move_to(dc, x, y); cairo_line_to(dc, x, y + rectangle.height); cairo_stroke(dc);
    auto* label = gtk_widget_create_pango_layout(self.input_, peer.name.c_str());
    cairo_move_to(dc, x + 3, y + (collision++ % 2) * rectangle.height);
    pango_cairo_show_layout(dc, label); g_object_unref(label);
  }
  return FALSE;
}
void EditorLinuxPresenter::OnUnload() {
  static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(widget_);
  g_signal_handlers_disconnect_by_data(gtk_text_view_get_buffer(GTK_TEXT_VIEW(input_)), this);
  g_signal_handlers_disconnect_by_data(input_, this);
  gtk_widget_destroy(widget_); widget_ = input_ = nullptr;
}
}
