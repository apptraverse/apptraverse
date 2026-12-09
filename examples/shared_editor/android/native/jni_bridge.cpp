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
#include "editor_android_presenter.h"
#include "editor_ui_session.h"
namespace gui=apptraverse::example::shared_editor::gui;
using namespace apptraverse::ui::android;
namespace {
JavaVM* vm{};jclass activity_class{};jmethodID enqueue{};
AndroidPresentationHost host;std::unique_ptr<gui::Session> session;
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
    JNIEnv* env,jobject activity,jstring path,jstring name,jboolean is_host,jstring invite,jstring mailbox,jstring accounts){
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
      [](ae::Domain& d){return gui::CreateAndroidCredentials(d);}});
  session=std::make_unique<gui::Session>(JstringToUtf8(env,path),JstringToUtf8(env,name),is_host,JstringToUtf8(env,invite),Changed);
  if(mailbox&&env->GetStringLength(mailbox))session->ConfigureMailbox(JstringToUtf8(env,mailbox));
  if(accounts&&env->GetStringLength(accounts))session->ConfigureAccounts(JstringToUtf8(env,accounts));
  session->Start();
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_renderNative(JNIEnv*,jobject){
  if(session)session->ApplyPublication(host.presenter_host());
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_apptraverse_sharededitor_MainActivity_checkpointNative(JNIEnv*,jobject){
  if(!session)return true;
  std::mutex mutex;std::condition_variable ready;bool done=false,ok=false;
  session->Checkpoint([&](bool result){std::lock_guard lock(mutex);ok=result;done=true;ready.notify_one();});
  std::unique_lock lock(mutex);ready.wait(lock,[&]{return done;});return ok;
}
extern "C" JNIEXPORT void JNICALL Java_com_apptraverse_sharededitor_MainActivity_stopNative(JNIEnv* env,jobject){
  session.reset();if(host.content_root)env->DeleteGlobalRef(host.content_root);if(host.activity)env->DeleteGlobalRef(host.activity);
  host.content_root=nullptr;host.activity=nullptr;
}
