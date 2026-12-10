#include <jni.h>
#include "client.h"

namespace {
std::string Data(JNIEnv* env, jbyteArray value) {
  std::string text(env->GetArrayLength(value), '\0');
  env->GetByteArrayRegion(value, 0, static_cast<jsize>(text.size()), reinterpret_cast<jbyte*>(text.data()));
  return text;
}
jbyteArray Data(JNIEnv* env, std::string const& text) {
  auto result = env->NewByteArray(static_cast<jsize>(text.size()));
  env->SetByteArrayRegion(result, 0, static_cast<jsize>(text.size()), reinterpret_cast<jbyte const*>(text.data()));
  return result;
}
}
extern "C" {
JNIEXPORT jlong JNICALL Java_net_apptraverse_simplenote_MainActivity_open(
    JNIEnv* env, jclass, jbyteArray path, jbyteArray endpoint, jbyteArray app) {
  return reinterpret_cast<jlong>(new note::Editor(Data(env, path), Data(env, endpoint),
      Data(env, app), "android", SIMPLENOTE_VERSION));
}
JNIEXPORT void JNICALL Java_net_apptraverse_simplenote_MainActivity_dispose(JNIEnv*, jclass, jlong handle) {
  delete reinterpret_cast<note::Editor*>(handle);
}
JNIEXPORT void JNICALL Java_net_apptraverse_simplenote_MainActivity_tick(JNIEnv*, jclass, jlong handle) {
  reinterpret_cast<note::Editor*>(handle)->Tick();
}
JNIEXPORT jboolean JNICALL Java_net_apptraverse_simplenote_MainActivity_edit(
    JNIEnv* env, jclass, jlong handle, jbyteArray value) {
  return reinterpret_cast<note::Editor*>(handle)->Edit(Data(env, value));
}
JNIEXPORT void JNICALL Java_net_apptraverse_simplenote_MainActivity_auth(
    JNIEnv* env, jclass, jlong handle, jboolean signup, jbyteArray email, jbyteArray password) {
  reinterpret_cast<note::Editor*>(handle)->Authenticate(signup, Data(env, email), Data(env, password));
}
JNIEXPORT jbyteArray JNICALL Java_net_apptraverse_simplenote_MainActivity_text(JNIEnv* env, jclass, jlong handle) {
  return Data(env, reinterpret_cast<note::Editor*>(handle)->Text());
}
JNIEXPORT jbyteArray JNICALL Java_net_apptraverse_simplenote_MainActivity_status(JNIEnv* env, jclass, jlong handle) {
  return Data(env, reinterpret_cast<note::Editor*>(handle)->Status());
}
JNIEXPORT jboolean JNICALL Java_net_apptraverse_simplenote_MainActivity_needsLogin(JNIEnv*, jclass, jlong handle) {
  return reinterpret_cast<note::Editor*>(handle)->NeedsLogin();
}
}
