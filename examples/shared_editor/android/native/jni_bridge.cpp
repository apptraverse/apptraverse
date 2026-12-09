#include <jni.h>
#include <condition_variable>
#include <mutex>
#include "android_jni_util.h"
#include "apptraverse/platform/android/android_presentation_host.h"
#include "apptraverse/platform/android/android_ui_bridge.h"
#include "apptraverse/platform/android/android_ui_registration.h"
#include "apptraverse/platform/android/android_ui_push_button_presenter.h"
#include "apptraverse/platform/android/android_ui_text_control_presenter.h"
#include "apptraverse/platform/android/android_ui_window_presenter.h"
#include "apptraverse/platform/android/android_ui_list_presenter.h"
#include "editor_android_presenter.h"
#include "editor_ui_session.h"
namespace gui=apptraverse::example::shared_editor::gui;
using namespace apptraverse::ui::android;
namespace apptraverse::example::shared_editor::gui{
class EditorAndroidChoice:public ui::android::AndroidListContainerPresenter{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeChoicePresenter",EditorAndroidChoice,ui::android::AndroidListContainerPresenter,0)
 protected:EditorAndroidChoice()=default;
 public:
  explicit EditorAndroidChoice(ae::ObjProp p):AndroidListContainerPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  bool EnabledForPresentation()const override{return static_cast<EditorChoice const&>(*container).shown;}
};
APPTRAVERSE_REGISTER(EditorAndroidChoice);
}
namespace {
JavaVM* vm{};jclass activity_class{};jmethodID enqueue{};
AndroidPresentationHost host;std::unique_ptr<gui::Session> session;
std::uint64_t copied{};
void Changed(){
  JNIEnv* env{};bool attached=false;
  if(vm->GetEnv(reinterpret_cast<void**>(&env),JNI_VERSION_1_6)!=JNI_OK){
    if(vm->AttachCurrentThread(&env,nullptr)!=JNI_OK)std::abort();attached=true;
  }
  CheckedJni(env,"queue editor publication",[&]{env->CallStaticVoidMethod(activity_class,enqueue);});
  if(attached)vm->DetachCurrentThread();
}
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_startNative(
    JNIEnv* env,jobject activity,jstring path,jstring name,jboolean is_host,jstring invite,jstring mailbox,jstring accounts,jstring update_provider,jstring update_store){
  if(!activity_class){
    env->GetJavaVM(&vm);auto cls=env->GetObjectClass(activity);activity_class=static_cast<jclass>(env->NewGlobalRef(cls));
    enqueue=env->GetStaticMethodID(cls,"enqueuePublication","()V");env->DeleteLocalRef(cls);
    if(!apptraverse::android::RegisterAndroidUiNativeMethods(env))std::abort();
    EnsureAndroidUiPresenterRegistration();gui::EnsureUiRegistration();
  }
  if(session)std::abort();
  host.vm=vm;host.activity=env->NewGlobalRef(activity);
  auto cls=env->GetObjectClass(activity);auto get_root=env->GetMethodID(cls,"contentRoot","()Landroid/view/ViewGroup;");
  auto root=env->CallObjectMethod(activity,get_root);host.content_root=env->NewGlobalRef(root);
  env->DeleteLocalRef(root);env->DeleteLocalRef(cls);
  auto environment=CaptureAndroidDeviceEnvironment(env,activity);
  gui::ConfigureFactories({
      [](ae::Domain& d){return AndroidDesktopWindowPresenter::ptr::Create(ae::CreateWith{d});},
      [](ae::Domain& d){return AndroidTextControlPresenter::ptr::Create(ae::CreateWith{d});},
      [](ae::Domain& d){return gui::EditorAndroidPresenter::ptr::Create(ae::CreateWith{d});},
      [](ae::Domain& d){return AndroidPushButtonPresenter::ptr::Create(ae::CreateWith{d});},
      [environment](apptraverse::ui::UiDeviceState& device){device.ObserveEnvironment(environment,apptraverse::ui::UiEnvironmentReason::kStartup);},
      [](ae::Domain& d){return gui::CreateAndroidCredentials(d);},
      [](ae::Domain& d){return gui::CreateAndroidLogo(d);},
      [](ae::Domain& d){return gui::EditorAndroidChoice::ptr::Create(ae::CreateWith{d});}});
  session=std::make_unique<gui::Session>(JstringToUtf8(env,path),JstringToUtf8(env,name),is_host,JstringToUtf8(env,invite),Changed);
  session->SetExecutableRevision(APPTRAVERSE_EDITOR_EXECUTABLE_VERSION);
  if(mailbox&&env->GetStringLength(mailbox))session->ConfigureMailbox(JstringToUtf8(env,mailbox));
  if(accounts&&env->GetStringLength(accounts))session->ConfigureAccounts(JstringToUtf8(env,accounts));
  auto provider=JstringToUtf8(env,update_provider),components=JstringToUtf8(env,update_store);
  if(!provider.empty()||!components.empty())session->ConfigureUpdates({JstringToUtf8(env,path),{},components,provider,APPTRAVERSE_EDITOR_EXECUTABLE_VERSION});
  session->Start();
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_renderNative(JNIEnv*,jobject){
  if(session&&session->ApplyPublication(host.presenter_host())){
    auto* root=session->Mirror();if(root->copy_request!=copied){copied=root->copy_request;auto value=session->PrivateInvitation();
      auto* env=RequireUiThreadEnv(host);auto method=env->GetMethodID(activity_class,"copyInvitation","(Ljava/lang/String;)V");
      auto text=Utf8ToJstring(env,value);bool ok=!value.empty();
      if(ok)CheckedJni(env,"copy private invitation",[&]{env->CallVoidMethod(host.activity,method,text);});env->DeleteLocalRef(text);
      session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::ClipboardResult,ok);
    }
  }
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_updatePushTokenNative(JNIEnv* env,jobject,jstring token){
  if(session&&token)session->UpdatePushToken("fcm",JstringToUtf8(env,token));
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_removePushTokenNative(JNIEnv*,jobject){
  if(session)session->RemovePushToken();
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_apptraverse_sharededitor_MainActivity_checkpointNative(JNIEnv*,jobject){
  if(!session)return true;
  std::mutex mutex;std::condition_variable ready;bool done=false,ok=false;
  session->Checkpoint([&](bool result){std::lock_guard lock(mutex);ok=result;done=true;ready.notify_one();});
  std::unique_lock lock(mutex);ready.wait(lock,[&]{return done;});return ok;
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_stopNative(JNIEnv* env,jobject){
  session.reset();if(host.content_root)env->DeleteGlobalRef(host.content_root);if(host.activity)env->DeleteGlobalRef(host.activity);
  copied=0;
  host.content_root=nullptr;host.activity=nullptr;
}
