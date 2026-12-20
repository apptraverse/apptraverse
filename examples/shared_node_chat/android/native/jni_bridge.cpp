#include <jni.h>
#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <mutex>
#include "android_jni_util.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/android/android_presentation_host.h"
#include "apptraverse/platform/android/android_ui_bridge.h"
#include "apptraverse/platform/android/android_ui_list_presenter.h"
#include "apptraverse/platform/android/android_ui_push_button_presenter.h"
#include "apptraverse/platform/android/android_ui_registration.h"
#include "apptraverse/platform/android/android_ui_text_control_presenter.h"
#include "apptraverse/platform/android/android_ui_window_presenter.h"
#include "chat_ui_session.h"
#ifdef APPTRAVERSE_ANDROID_CHAT_LOCAL_FIXTURE
#  include "local_chat_fixture.h"
#endif
namespace gui = apptraverse::chat::gui;
using namespace apptraverse::ui::android;
namespace {
JavaVM* vm{};
jclass activity_class{};
jmethodID enqueue{}, clipboard{}, is_finishing{}, content_root{};
AndroidPresentationHost host;
std::uint64_t copied{};
#ifdef APPTRAVERSE_ANDROID_CHAT_LOCAL_FIXTURE
std::unique_ptr<apptraverse::chat::test::AndroidLocalChatFixture> local_fixture;
#endif
std::unique_ptr<gui::Session> session;

void StopOwnedSession(JNIEnv* env) {
  // Presenters still refer to the old owner while their native views unload.
  session.reset();
#ifdef APPTRAVERSE_ANDROID_CHAT_LOCAL_FIXTURE
  local_fixture.reset();
#endif
  copied = 0;
  if (host.content_root) env->DeleteGlobalRef(host.content_root);
  if (host.activity) env->DeleteGlobalRef(host.activity);
  host.content_root = nullptr;
  host.activity = nullptr;
}

void BindPresentationHost(JNIEnv* env, jobject activity) {
  auto local_root = CheckedJni(env, "get chat content root", [&] {
    return env->CallObjectMethod(activity, content_root);
  });
  host.activity = CheckedJni(env, "retain chat Activity", [&] {
    return env->NewGlobalRef(activity);
  });
  host.content_root = CheckedJni(env, "retain chat content root", [&] {
    return env->NewGlobalRef(local_root);
  });
  env->DeleteLocalRef(local_root);
}

void Changed() {
  JNIEnv* env{};
  bool attached = false;
  if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
    if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
      apptraverse::WriteFatalStderr("fatal: attach Android chat publication thread\n");
      std::abort();
    }
    attached = true;
  }
  CheckedJni(env, "queue chat publication",
             [&] { env->CallStaticVoidMethod(activity_class, enqueue); });
  if (attached) vm->DetachCurrentThread();
}
}  // namespace
extern "C" JNIEXPORT void JNICALL
Java_com_apptraverse_sharedchat_MainActivity_startNative(
    JNIEnv* env, jobject activity, jstring path, jstring name, jboolean is_host,
    jstring invite, jboolean load_only, jstring push_uid) {
  if (!activity_class) {
    if (env->GetJavaVM(&vm) != JNI_OK) FailJni(env, "get chat JavaVM");
    auto cls = CheckedJni(env, "get chat Activity class", [&] {
      return env->GetObjectClass(activity);
    });
    activity_class = static_cast<jclass>(
        CheckedJni(env, "chat class", [&] { return env->NewGlobalRef(cls); }));
    env->DeleteLocalRef(cls);
    enqueue = CheckedJni(env, "chat notification method", [&] {
      return env->GetStaticMethodID(activity_class, "enqueuePublication",
                                    "()V");
    });
    clipboard = CheckedJni(env, "clipboard method", [&] {
      return env->GetMethodID(activity_class, "copyUid", "(Ljava/lang/String;)Z");
    });
    is_finishing = CheckedJni(env, "Activity finishing method", [&] {
      return env->GetMethodID(activity_class, "isFinishing", "()Z");
    });
    content_root = CheckedJni(env, "chat content root method", [&] {
      return env->GetMethodID(activity_class, "contentRoot", "()Landroid/view/ViewGroup;");
    });
    if (!apptraverse::android::RegisterAndroidUiNativeMethods(env))
      FailJni(env, "register chat presenter methods");
    EnsureAndroidUiPresenterRegistration();
    gui::EnsureUiRegistration();
  }
  if (session) {
    bool const finishing = CheckedJni(
        env, "previous chat owner finishing",
        [&] { return env->CallBooleanMethod(host.activity, is_finishing); });
    if (finishing) StopOwnedSession(env);
  }
  if (session) {
    auto old_activity = host.activity, old_root = host.content_root;
    BindPresentationHost(env, activity);
    session->RemountPresentation();
    env->DeleteGlobalRef(old_activity);
    env->DeleteGlobalRef(old_root);
    return;
  }
  copied = 0;
  host.vm = vm;
  BindPresentationHost(env, activity);
  gui::ConfigureUiFactories(
      {[](ae::Domain& d) {
         return AndroidDesktopWindowPresenter::ptr::Create(ae::CreateWith{d});
       },
       [](ae::Domain& d) {
         return AndroidPushButtonPresenter::ptr::Create(ae::CreateWith{d});
       },
       [](ae::Domain& d) {
         return AndroidTextControlPresenter::ptr::Create(ae::CreateWith{d});
       },
       [](ae::Domain& d) {
         return AndroidListContainerPresenter::ptr::Create(ae::CreateWith{d});
       },
       [](apptraverse::ui::UiDeviceState&) {}});
  using apptraverse::chat::ChatSession;
  std::filesystem::path profile{JstringToUtf8(env, path)};
  ChatSession::AdaptersFactory adapters;
#ifdef APPTRAVERSE_ANDROID_CHAT_LOCAL_FIXTURE
  local_fixture =
      std::make_unique<apptraverse::chat::test::AndroidLocalChatFixture>(
          profile / "fixture-peer", is_host, Changed);
  adapters = local_fixture->UiAdapters();
#endif
  session = std::make_unique<gui::Session>(
      profile / "ui-s0", JstringToUtf8(env, name), is_host,
      JstringToUtf8(env, invite), Changed, load_only, ChatSession::FlushProfile{},
      profile / "transport", std::move(adapters));
  session->PrepareDeviceEnvironment(CaptureAndroidDeviceEnvironment(env, activity));
  session->ConfigurePush(JstringToUtf8(env, push_uid));
  session->Start();
}
extern "C" JNIEXPORT jint JNICALL
Java_com_apptraverse_sharedchat_MainActivity_renderNative(JNIEnv* env,
                                                          jobject activity) {
  if (!session || !env->IsSameObject(activity, host.activity)) return -1;
  session->ApplyPublication(host.presenter_host());
#ifdef APPTRAVERSE_ANDROID_CHAT_LOCAL_FIXTURE
  local_fixture->Pump(session->TransportView());
#endif
  auto const* model = session->Mirror();
  if (!model) return -1;
  if (model->copy_request != copied) {
    copied = model->copy_request;
    auto text = Utf8ToJstring(env, model->connection.uid);
    bool const copied_uid = CheckedJni(env, "copy UID", [&] {
      return env->CallBooleanMethod(activity, clipboard, text);
    });
    env->DeleteLocalRef(text);
    session->Proxy().Invoke(gui::RootId(), &gui::ChatUi::ClipboardResult, copied_uid);
  }
  return model->presenter->locale->language_index();
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_apptraverse_sharedchat_MainActivity_checkpointNative(
    JNIEnv* env, jobject activity) {
  if (!session || !env->IsSameObject(activity, host.activity)) return true;
  std::mutex mutex;
  std::condition_variable ready;
  bool done = false, ok = false;
  session->Checkpoint([&](bool result) {
    std::lock_guard lock(mutex);
    ok = result;
    done = true;
    ready.notify_one();
  });
  std::unique_lock lock(mutex);
  ready.wait(lock, [&] { return done; });
  return ok;
}
extern "C" JNIEXPORT void JNICALL
Java_com_apptraverse_sharedchat_MainActivity_stopNative(JNIEnv* env,
                                                        jobject activity) {
  if (!host.activity || !env->IsSameObject(activity, host.activity)) return;
  StopOwnedSession(env);
}

extern "C" JNIEXPORT void JNICALL
Java_com_apptraverse_sharedchat_MainActivity_registerPushTokenNative(
    JNIEnv* env, jclass, jstring token) {
  if (session) session->RegisterPushToken(JstringToUtf8(env, token));
}
