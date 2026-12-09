#include "editor_android_presenter.h"
#include "android_jni_util.h"
#include "apptraverse/platform/android/android_ui_window_presenter.h"
namespace apptraverse::example::shared_editor::gui {
class EditorAndroidLogo:public EditorLogoPresenter{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeLogoPresenter",EditorAndroidLogo,EditorLogoPresenter,0)
 protected:EditorAndroidLogo()=default;
 public:
  explicit EditorAndroidLogo(ae::ObjProp p):EditorLogoPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  void OnLoad()override;void OnModelChanged()override;void OnUnload()override;
 private:jobject view_{};ae::ObjId image_;unsigned revision_{~0U};
};
APPTRAVERSE_REGISTER(EditorAndroidLogo);
EditorLogoPresenter::ptr CreateAndroidLogo(ae::Domain& domain){return EditorAndroidLogo::ptr::Create(ae::CreateWith{domain});}
namespace {
ui::android::AndroidPresentationHost& Host(EditorAndroidLogo& presenter){return *static_cast<ui::android::AndroidPresentationHost*>(static_cast<ui::android::AndroidUiNativeViews*>(presenter.presentation_host));}
}
void EditorAndroidLogo::OnLoad(){
  using namespace ui::android;auto* env=RequireUiThreadEnv(Host(*this));auto cls=env->FindClass("com/apptraverse/sharededitor/LogoView");
  auto method=env->GetStaticMethodID(cls,"create","(Landroid/view/ViewGroup;I)Lcom/apptraverse/sharededitor/LogoView;");
  auto view=CheckedJni(env,"create editor ImageControl",[&]{return env->CallStaticObjectMethod(cls,method,AndroidPresentationHost::ClientMount(
    *static_cast<AndroidDesktopWindowPresenter*>(window_presenter.operator->())),static_cast<jint>(control_id));});
  view_=env->NewGlobalRef(view);env->DeleteLocalRef(view);env->DeleteLocalRef(cls);OnModelChanged();
}
void EditorAndroidLogo::OnModelChanged(){
  using namespace ui::android;auto const& image=*control->image;
  if(image.obj_id==image_&&image.revision==revision_)return;
  auto* env=RequireUiThreadEnv(Host(*this));auto cls=env->GetObjectClass(view_);auto method=env->GetMethodID(cls,"sync","([B)V");
  auto bytes=env->NewByteArray(static_cast<jsize>(image.png.size()));env->SetByteArrayRegion(bytes,0,static_cast<jsize>(image.png.size()),reinterpret_cast<jbyte const*>(image.png.data()));
  CheckedJni(env,"render editor ImageControl",[&]{env->CallVoidMethod(view_,method,bytes);});env->DeleteLocalRef(bytes);env->DeleteLocalRef(cls);
  image_=image.obj_id;revision_=image.revision;
}
void EditorAndroidLogo::OnUnload(){
  auto* env=ui::android::RequireUiThreadEnv(Host(*this));auto cls=env->GetObjectClass(view_);auto method=env->GetMethodID(cls,"release","()V");
  env->CallVoidMethod(view_,method);env->DeleteGlobalRef(view_);view_=nullptr;env->DeleteLocalRef(cls);
}
}
