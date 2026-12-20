#include "editor_android_presenter.h"
#include "editor_input_audit.h"
#include "android_jni_util.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/platform/android/android_ui_window_presenter.h"
namespace apptraverse::example::shared_editor::gui {
APPTRAVERSE_REGISTER(EditorAndroidPresenter);
class EditorAndroidCredentials : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeCredentialsPresenter",EditorAndroidCredentials,ui::UiTextControlPresenter,0)
 protected:EditorAndroidCredentials()=default;
 public:
  explicit EditorAndroidCredentials(ae::ObjProp p):UiTextControlPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  void OnLoad()override;
  void OnModelChanged()override;
  void OnUnload()override;
  void Login(){auto const& model=static_cast<EditorText const&>(*control);model_proxy->Invoke(model.owner.id(),&EditorUi::Action,model.role==kInvite?kJoin:kLogin);}
 private:jobject view_{};std::uint64_t request_{};
};
APPTRAVERSE_REGISTER(EditorAndroidCredentials);
ui::UiTextControlPresenter::ptr CreateAndroidCredentials(ae::Domain& domain){return EditorAndroidCredentials::ptr::Create(ae::CreateWith{domain});}
namespace {
using namespace ui::android;
AndroidPresentationHost& Host(ui::UiTextControlPresenter& p) {
  return *static_cast<AndroidPresentationHost*>(static_cast<AndroidUiNativeViews*>(p.presentation_host));
}
}
void EditorAndroidCredentials::OnLoad(){
  using namespace ui::android;auto& host=Host(*this);auto* env=RequireUiThreadEnv(host);
  auto cls=env->FindClass("com/apptraverse/sharededitor/PasswordView");
  auto method=env->GetStaticMethodID(cls,"create","(Landroid/view/ViewGroup;IJ)Lcom/apptraverse/sharededitor/PasswordView;");
  auto view=CheckedJni(env,"create runtime credentials",[&]{return env->CallStaticObjectMethod(cls,method,
      AndroidPresentationHost::ClientMount(*static_cast<AndroidDesktopWindowPresenter*>(window_presenter.operator->())),
      static_cast<jint>(control_id),reinterpret_cast<jlong>(this));});
  view_=env->NewGlobalRef(view);env->DeleteLocalRef(view);env->DeleteLocalRef(cls);
  request_=static_cast<EditorText const&>(*control).credential_request;OnModelChanged();
}
void EditorAndroidCredentials::OnModelChanged(){
  using namespace ui::android;auto* env=RequireUiThreadEnv(Host(*this));auto cls=env->GetObjectClass(view_);
  auto const& model=static_cast<EditorText const&>(*control);
  auto accessible=Utf8ToJstring(env,model.accessible_label);auto set_name=env->GetMethodID(cls,"setContentDescription","(Ljava/lang/CharSequence;)V");
  CheckedJni(env,"localize credential field",[&]{env->CallVoidMethod(view_,set_name,accessible);});env->DeleteLocalRef(accessible);
  if(model.credential_request!=request_){
    request_=model.credential_request;
    auto read=env->GetMethodID(cls,"readSecret","()Ljava/lang/String;");
    auto value=static_cast<jstring>(CheckedJni(env,"read runtime credentials",[&]{return env->CallObjectMethod(view_,read);}));
    auto password=JstringToUtf8(env,value);env->DeleteLocalRef(value);
    if(model.role==kInvite)model_proxy->Invoke(model.owner.id(),&EditorUi::SubmitPrivateJoin,std::move(password));
    else model_proxy->Invoke(model.owner.id(),&EditorUi::SubmitCredentials,model.credential_mode,std::move(password));
  }
  auto sync=env->GetMethodID(cls,"sync","(ZZZ)V");
  CheckedJni(env,"sync runtime credentials",[&]{env->CallVoidMethod(view_,sync,
    static_cast<jboolean>(model.role==kInvite?model.read_only:model.document.account_busy),
    static_cast<jboolean>(model.role==kInvite?model.document.in_room:model.document.signed_in),static_cast<jboolean>(model.visible));});
  env->DeleteLocalRef(cls);
}
void EditorAndroidCredentials::OnUnload(){
  auto* env=ui::android::RequireUiThreadEnv(Host(*this));auto cls=env->GetObjectClass(view_);
  auto release=env->GetMethodID(cls,"release","()V");env->CallVoidMethod(view_,release);
  env->DeleteGlobalRef(view_);view_=nullptr;env->DeleteLocalRef(cls);
}
namespace {
jclass NativeClass(JNIEnv* env) {
  return CheckedJni(env, "editor view class", [&] { return env->FindClass("com/apptraverse/sharededitor/DocumentView"); });
}
}
void EditorAndroidPresenter::OnLoad() {
  auto& host = Host(*this);auto* env = ui::android::RequireUiThreadEnv(host);
  auto cls = NativeClass(env);
  auto create = env->GetStaticMethodID(cls,"create","(Landroid/view/ViewGroup;IJ)Lcom/apptraverse/sharededitor/DocumentView;");
  auto view = ui::android::CheckedJni(env,"create editor view",[&] {
    return env->CallStaticObjectMethod(cls,create,ui::android::AndroidPresentationHost::ClientMount(
        *static_cast<ui::android::AndroidDesktopWindowPresenter*>(window_presenter.operator->())),
        static_cast<jint>(control_id),reinterpret_cast<jlong>(this));
  });
  view_=env->NewGlobalRef(view);env->DeleteLocalRef(view);env->DeleteLocalRef(cls);
  OnModelChanged();
}
void EditorAndroidPresenter::OnModelChanged() {
  using namespace ui::android;
  auto* env=RequireUiThreadEnv(Host(*this));auto cls=NativeClass(env);
  auto const& model=static_cast<EditorText const&>(*control);
  auto accessible=Utf8ToJstring(env,model.accessible_label);auto set_name=env->GetMethodID(cls,"setContentDescription","(Ljava/lang/CharSequence;)V");
  CheckedJni(env,"localize document field",[&]{env->CallVoidMethod(view_,set_name,accessible);});env->DeleteLocalRef(accessible);
  bool apply=model.document.edit_sequence>=edit_sequence_;
  if (apply) {
    shown_revision_ = model.document.revision;
    edit_sequence_ = model.document.edit_sequence;
    native_text_ = model.text;
  }
  if (model.document.edit_sequence != 0)
    TraceEditorInput("view-ack", model.document.revision, model.document.edit_sequence, apply);
  auto value=Utf8ToJstring(env,model.text);
  auto method=env->GetMethodID(cls,"sync","(Ljava/lang/String;ZZ)V");
  CheckedJni(env,"sync editor text",[&]{env->CallVoidMethod(view_,method,value,static_cast<jboolean>(apply),static_cast<jboolean>(model.enabled));});
  env->DeleteLocalRef(value);
  auto clear=env->GetMethodID(cls,"clearCarets","()V");env->CallVoidMethod(view_,clear);
  if(apply){
    auto add=env->GetMethodID(cls,"addCaret","(Ljava/lang/String;Ljava/lang/String;J)V");
    for(auto const& peer:model.document.carets){
      if(peer.uid==model.document.local_uid)continue;
      auto uid=Utf8ToJstring(env,peer.uid),name=Utf8ToJstring(env,peer.name);
      CheckedJni(env,"sync remote editor caret",[&]{env->CallVoidMethod(view_,add,uid,name,static_cast<jlong>(peer.end));});
      env->DeleteLocalRef(uid);env->DeleteLocalRef(name);
    }
  }
  auto invalidate=env->GetMethodID(cls,"invalidate","()V");env->CallVoidMethod(view_,invalidate);
  env->DeleteLocalRef(cls);
}
void EditorAndroidPresenter::Edited(std::string text){
  auto const& model=static_cast<EditorText const&>(*control);
  auto const sequence = ++edit_sequence_;
  TraceEditorInput("jni-edit", shown_revision_, sequence);
  // Whole-field replacement can touch several spans of the CRDT. Only a
  // verified append to the previous native value may join a pending batch.
  bool const append = text.size() > native_text_.size() && text.starts_with(native_text_);
  native_text_ = text;
  model_proxy->Invoke(model.owner.id(), append ? &EditorUi::AppendNativeText : &EditorUi::ReplaceText,
                      shown_revision_, std::move(text), sequence);
}
void EditorAndroidPresenter::Selection(std::uint64_t start,std::uint64_t end){
  auto const& model=static_cast<EditorText const&>(*control);
  model_proxy->Invoke(model.owner.id(),&EditorUi::MoveCaret,shown_revision_,start,end);
}
void EditorAndroidPresenter::Command(unsigned action){
  auto const& model=static_cast<EditorText const&>(*control);
  model_proxy->Invoke(model.owner.id(),&EditorUi::Action,action);
}
void EditorAndroidPresenter::OnUnload(){
  auto* env=ui::android::RequireUiThreadEnv(Host(*this));auto cls=NativeClass(env);
  auto method=env->GetMethodID(cls,"release","()V");
  ui::android::CheckedJni(env,"release editor view",[&]{env->CallVoidMethod(view_,method);});
  env->DeleteGlobalRef(view_);view_=nullptr;env->DeleteLocalRef(cls);
}
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_DocumentView_edited(JNIEnv* env,jclass,jlong pointer,jstring text){
  reinterpret_cast<apptraverse::example::shared_editor::gui::EditorAndroidPresenter*>(pointer)->Edited(apptraverse::ui::android::JstringToUtf8(env,text));
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_DocumentView_selection(JNIEnv*,jclass,jlong pointer,jlong start,jlong end){
  reinterpret_cast<apptraverse::example::shared_editor::gui::EditorAndroidPresenter*>(pointer)->Selection(start,end);
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_DocumentView_command(JNIEnv*,jclass,jlong pointer,jint action){
  reinterpret_cast<apptraverse::example::shared_editor::gui::EditorAndroidPresenter*>(pointer)->Command(action);
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_PasswordView_submitted(JNIEnv*,jclass,jlong pointer){
  reinterpret_cast<apptraverse::example::shared_editor::gui::EditorAndroidCredentials*>(pointer)->Login();
}
