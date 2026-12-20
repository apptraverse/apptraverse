#ifndef APPTRAVERSE_EXAMPLE_SURFACES_WINDOW_CATALOG_NATIVE_RUNTIME_H_
#define APPTRAVERSE_EXAMPLE_SURFACES_WINDOW_CATALOG_NATIVE_RUNTIME_H_

#include <filesystem>
#include <memory>
#include <optional>

#include <jni.h>

#include "apptraverse/application_model_runtime.h"
#include "apptraverse/platform/android/android_application_host.h"
#include "apptraverse/platform/android/android_presentation_host.h"
#include "apptraverse/platform/android/android_ui_bridge.h"

#include "../window_catalog_android_embedded_profile.h"
#include "window_catalog_ui_bridge.h"
#include "window_catalog_menu_projection.h"

#include "window_catalog_model.h"

namespace apptraverse::example::surfaces {

class WindowCatalogNativeRuntime {
 public:
  WindowCatalogNativeRuntime(
      std::filesystem::path files_dir, std::filesystem::path state_subdir,
      std::filesystem::path local_seed_subdir,
      android::WindowCatalogUiBridge ui_bridge,
      android::AndroidUiBridge android_ui_bridge);
  ~WindowCatalogNativeRuntime();

  void SetPresentationRoot(JNIEnv* env, jobject activity, jobject content_root);
  void ClearPresentationRoot(JNIEnv* env, jobject activity);
  void StartModelThread();
  void ConsumePublication(int kind);
  void FlushPendingBackgroundSaves();
  void MobileSwipe(int delta);
  void PopulateMenu(JNIEnv* env, jobject menu);
  void ExecuteMenuCommand(int native_item_id);
  void ExitFullscreen();

 private:
  void PublishMobilePages();
  void SyncMobilePagerChrome(apptraverse::WindowCatalog& catalog);

  android::WindowCatalogUiBridge ui_bridge_;
  android::AndroidUiBridge android_ui_bridge_;
  WindowCatalogAndroidEmbeddedProfile profile_;
  ui::UiDeviceEnvironment startup_environment_;
  ApplicationModelRuntime runtime_;
  ui::android::AndroidPresentationHost presentation_host_;
  std::unique_ptr<android::AndroidApplicationHost> host_;
  // Native popup lifetime only: its caption and intent refer to the same page.
  ae::ObjId menu_window_id_;
  bool menu_fullscreen_intent_{false};
  std::optional<AndroidCatalogMenuProjection> published_menu_projection_;
};

}  // namespace apptraverse::example::surfaces

#endif  // APPTRAVERSE_EXAMPLE_SURFACES_WINDOW_CATALOG_NATIVE_RUNTIME_H_
