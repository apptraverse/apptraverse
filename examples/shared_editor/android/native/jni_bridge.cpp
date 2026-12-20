#include <jni.h>
#include <condition_variable>
#include <mutex>
#include <map>
#include "android_jni_util.h"
#include "apptraverse/platform/android/android_presentation_host.h"
#include "apptraverse/platform/android/android_ui_bridge.h"
#include "apptraverse/platform/android/android_ui_registration.h"
#include "apptraverse/platform/android/android_ui_push_button_presenter.h"
#include "apptraverse/platform/android/android_ui_text_control_presenter.h"
#include "apptraverse/platform/android/android_ui_window_presenter.h"
#include "apptraverse/platform/android/android_ui_list_presenter.h"
#include "editor_android_presenter.h"
#include "editor_input_audit.h"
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
using GoogleCompletion=apptraverse::example::shared_editor::GoogleInteractiveCompletion;
std::mutex google_mutex;
std::map<jlong,GoogleCompletion> google_callbacks;
jlong google_request{};
void WithJava(std::function<void(JNIEnv*)> work){
  JNIEnv* env{};bool attached=false;
  if(vm->GetEnv(reinterpret_cast<void**>(&env),JNI_VERSION_1_6)!=JNI_OK){
    if(vm->AttachCurrentThread(&env,nullptr)!=JNI_OK)std::abort();attached=true;
  }
  work(env);if(attached)vm->DetachCurrentThread();
}
void StartGoogle(std::string client,std::string nonce,GoogleCompletion complete){
  jlong request;
  {std::lock_guard guard{google_mutex};request=++google_request;google_callbacks.emplace(request,std::move(complete));}
  WithJava([&](JNIEnv* env){
    auto method=env->GetStaticMethodID(activity_class,"beginGoogle","(JLjava/lang/String;Ljava/lang/String;)V");
    auto id=Utf8ToJstring(env,client),challenge=Utf8ToJstring(env,nonce);
    CheckedJni(env,"start Google provider",[&]{env->CallStaticVoidMethod(activity_class,method,request,id,challenge);});
    env->DeleteLocalRef(id);env->DeleteLocalRef(challenge);
  });
}
void CancelGoogle(){
  {std::lock_guard guard{google_mutex};google_callbacks.clear();}
  WithJava([](JNIEnv* env){
    auto method=env->GetStaticMethodID(activity_class,"cancelGoogle","()V");
    CheckedJni(env,"cancel Google provider",[&]{env->CallStaticVoidMethod(activity_class,method);});
  });
}
AndroidPresentationHost host;std::unique_ptr<gui::Session> session;
std::uint64_t copied{};
bool google_signed_in{};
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
    JNIEnv* env,jobject activity,jstring path,jstring name,jboolean is_host,jstring invite,jstring mailbox,jstring accounts,jstring update_provider,jstring update_store,jboolean offline_audit){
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
  session->EnableNativeInputBatching();
  apptraverse::example::shared_editor::editor_input_audit.store(offline_audit,
                                                               std::memory_order_relaxed);
  if (offline_audit) {
    session->EnableOfflineAudit();
    session->Start();
    return;
  }
  apptraverse::example::shared_editor::GoogleBrowserOptions google;
  // Credential Manager requests an ID token for the authority's server/web
  // audience, with the exact one-use authority nonce. No mobile secret exists.
  google.type="web";google.interactive=StartGoogle;google.cancel_interactive=CancelGoogle;
  session->ConfigureGoogle(std::move(google));
  session->SetExecutableRevision(APPTRAVERSE_EDITOR_EXECUTABLE_VERSION);
  if(mailbox&&env->GetStringLength(mailbox))session->ConfigureMailbox(JstringToUtf8(env,mailbox));
  if(accounts&&env->GetStringLength(accounts))session->ConfigureAccounts(JstringToUtf8(env,accounts));
  auto provider=JstringToUtf8(env,update_provider),components=JstringToUtf8(env,update_store);
  if(!provider.empty()||!components.empty())session->ConfigureUpdates({JstringToUtf8(env,path),{},components,provider,APPTRAVERSE_EDITOR_EXECUTABLE_VERSION});
  session->Start();
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_googleCompleteNative(
    JNIEnv* env,jclass,jlong request,jbyteArray proof,jint result){
  GoogleCompletion complete;
  {std::lock_guard guard{google_mutex};auto found=google_callbacks.find(request);if(found==google_callbacks.end())return;
    complete=std::move(found->second);google_callbacks.erase(found);}
  std::string token;
  if(result==0&&proof){auto size=env->GetArrayLength(proof);if(size>0&&size<=32768){token.resize(size);
    CheckedJni(env,"read private Google result",[&]{env->GetByteArrayRegion(proof,0,size,reinterpret_cast<jbyte*>(token.data()));});}}
  if(token.empty())complete({{},result==1?"Google sign-in cancelled":"Google sign-in unavailable; check Android package and signing-certificate registration"});
  else complete({std::move(token),{}});
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_renderNative(JNIEnv*,jobject){
  if(session&&session->ApplyPublication(host.presenter_host())){
    auto* root=session->Mirror();
    if(google_signed_in&&!root->view.signed_in){auto* env=RequireUiThreadEnv(host);
      auto method=env->GetStaticMethodID(activity_class,"clearGoogleState","()V");
      CheckedJni(env,"clear Google provider state",[&]{env->CallStaticVoidMethod(activity_class,method);});}
    google_signed_in=root->view.signed_in;
    if(root->copy_request!=copied){copied=root->copy_request;auto value=session->PrivateInvitation();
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
  apptraverse::example::shared_editor::TraceEditorInput("checkpoint-start");
  std::mutex mutex;std::condition_variable ready;bool done=false,ok=false;
  session->Checkpoint([&](bool result){std::lock_guard lock(mutex);ok=result;done=true;ready.notify_one();});
  std::unique_lock lock(mutex);ready.wait(lock,[&]{return done;});
  apptraverse::example::shared_editor::TraceEditorInput("checkpoint-complete",0,0,ok);
  return ok;
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_stopNative(JNIEnv* env,jobject){
  session.reset();if(host.content_root)env->DeleteGlobalRef(host.content_root);if(host.activity)env->DeleteGlobalRef(host.activity);
  copied=0;google_signed_in=false;
  host.content_root=nullptr;host.activity=nullptr;
}
