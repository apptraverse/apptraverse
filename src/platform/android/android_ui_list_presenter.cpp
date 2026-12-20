#include "apptraverse/platform/android/android_ui_list_presenter.h"
#include <algorithm>

#include "android_jni_util.h"

#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/android/android_presentation_host.h"
#include "apptraverse/platform/android/android_ui_window_presenter.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_localization_string.h"

namespace apptraverse::ui::android {

struct AndroidListContainerViewRefs {
  jobject list{nullptr};
};

void AndroidPresentationHost::LoadListContainer(
    AndroidListContainerPresenter& presenter) {
  auto* desktop = static_cast<AndroidDesktopWindowPresenter*>(
      presenter.window_presenter.operator->());
  jobject parent = ClientMount(*desktop);
  if (parent == nullptr) {
    WriteFatalStderr(
        "fatal: AndroidListContainerPresenter::OnLoad missing parent mount\n");
    std::abort();
  }
  JNIEnv* env = RequireUiThreadEnv(*this);
  presenter.view_refs_ = new AndroidListContainerViewRefs();
  jclass ui_class = CheckedJni(env, "FindClass", [&] { return env->FindClass("com/apptraverse/ui/android/AppTraverseAndroidUi"); });
  jmethodID create = CheckedJni(env, "GetStaticMethodID", [&] { return env->GetStaticMethodID(
      ui_class, "createListContainer",
      "(Landroid/view/ViewGroup;IIIIIZJ)Landroid/widget/LinearLayout;"); });
  ui::UiControlLayout const layout =
      presenter.window_presenter->ResolveChildLayout(
          {presenter.layout_x, presenter.layout_y, presenter.layout_width,
           presenter.layout_height, presenter.control_id});
  jobject list_view = CheckedJni(env, "CallStaticObjectMethod", [&] { return env->CallStaticObjectMethod(
      ui_class, create, parent, static_cast<jint>(presenter.control_id),
      layout.x, layout.y, layout.width, layout.height,
      presenter.PresentationScrollAnchor() ? JNI_TRUE : JNI_FALSE,
      reinterpret_cast<jlong>(&presenter)); });
  presenter.view_refs_->list = CheckedJni(env, "NewGlobalRef", [&] { return env->NewGlobalRef(list_view); });
  CheckedJni(env, "DeleteLocalRef", [&] { return env->DeleteLocalRef(list_view); });
  CheckedJni(env, "DeleteLocalRef", [&] { return env->DeleteLocalRef(ui_class); });
  SyncListContainer(presenter);
}

void AndroidPresentationHost::SyncListContainer(
    AndroidListContainerPresenter& presenter) {
  presenter.applying_mirror_sync_ = true;
  JNIEnv* env = RequireUiThreadEnv(*this);
  jclass ui_class = CheckedJni(env, "FindClass", [&] { return env->FindClass("com/apptraverse/ui/android/AppTraverseAndroidUi"); });
  jmethodID begin_update = CheckedJni(env, "GetStaticMethodID", [&] { return env->GetStaticMethodID(
      ui_class, "beginListContainerUpdate", "(Landroid/widget/LinearLayout;)V"); });
  CheckedJni(env, "CallStaticVoidMethod", [&] { env->CallStaticVoidMethod(
      ui_class, begin_update, presenter.view_refs_->list); });
  jmethodID bind_row = CheckedJni(env, "GetStaticMethodID", [&] { return env->GetStaticMethodID(
      ui_class, "bindListRow",
      "(Landroid/widget/LinearLayout;ILjava/lang/String;ZJ)V"); });
  int const language_index =
      presenter.window_presenter->locale->language_index();
  int const selection = presenter.container->PresentationSelectionIndex();
  std::vector<std::string> const labels =
      presenter.ResolveListRowPrimaryTexts(language_index);
  for (std::size_t i = 0; i < labels.size(); ++i) {
    std::string const& label = labels[i];
    jstring jlabel = Utf8ToJstring(env, label.c_str());
    CheckedJni(env, "CallStaticVoidMethod", [&] { return env->CallStaticVoidMethod(
        ui_class, bind_row, presenter.view_refs_->list, static_cast<jint>(i),
        jlabel,
        (selection >= 0 && static_cast<std::size_t>(selection) == i) ? JNI_TRUE
                                                                     : JNI_FALSE,
        reinterpret_cast<jlong>(&presenter)); });
    CheckedJni(env, "DeleteLocalRef", [&] { return env->DeleteLocalRef(jlabel); });
  }
  jmethodID clear_rows = CheckedJni(env, "GetStaticMethodID", [&] { return env->GetStaticMethodID(
      ui_class, "clearListRows", "(Landroid/widget/LinearLayout;I)V"); });
  CheckedJni(env, "CallStaticVoidMethod", [&] { return env->CallStaticVoidMethod(
      ui_class, clear_rows, presenter.view_refs_->list,
      static_cast<jint>(presenter.container->rows.size())); });
  ui::UiControlLayout const layout =
      presenter.window_presenter->ResolveChildLayout(
          {presenter.layout_x, presenter.layout_y, presenter.layout_width,
           presenter.layout_height, presenter.control_id});
  jmethodID update_layout = CheckedJni(env, "GetStaticMethodID", [&] { return env->GetStaticMethodID(
      ui_class, "updateListContainerLayout",
      "(Landroid/widget/LinearLayout;IIII)V"); });
  CheckedJni(env, "CallStaticVoidMethod", [&] { return env->CallStaticVoidMethod(ui_class, update_layout, presenter.view_refs_->list,
                            layout.x, layout.y, layout.width, layout.height); });
  auto const anchor = presenter.PresentationScrollAnchor();
  jint anchor_row = -1;
  if (anchor) {
    if (!anchor->row_id.is_valid()) anchor_row = 0;
    else {
      auto const& rows = presenter.container->rows;
      auto found = std::find_if(rows.begin(), rows.end(), [&](auto const& row) {
        return row.id() == anchor->row_id;
      });
      if (found != rows.end()) anchor_row = static_cast<jint>(std::distance(rows.begin(), found));
    }
  }
  jmethodID finish_update = CheckedJni(env, "GetStaticMethodID", [&] { return env->GetStaticMethodID(
      ui_class, "finishListContainerUpdate", "(Landroid/widget/LinearLayout;II)V"); });
  CheckedJni(env, "CallStaticVoidMethod", [&] { env->CallStaticVoidMethod(
      ui_class, finish_update, presenter.view_refs_->list, anchor_row,
      static_cast<jint>(anchor ? anchor->offset_dip : 0)); });
  CheckedJni(env, "DeleteLocalRef", [&] { return env->DeleteLocalRef(ui_class); });
  presenter.applying_mirror_sync_ = false;
}

void AndroidListContainerPresenter::HandleScrollFromJava(
    int row_index, std::int32_t offset_dip) {
  if (applying_mirror_sync_ || row_index < 0 || !PresentationScrollAnchor()) return;
  auto const row_id = RowIdAtUiIndex(static_cast<std::size_t>(row_index));
  if (row_id) SubmitListScrollFromUi({*row_id, std::max(0, offset_dip)});
}

void AndroidPresentationHost::UnloadListContainer(
    AndroidListContainerPresenter& presenter) {
  if (presenter.view_refs_ == nullptr) {
    return;
  }
  if (presenter.view_refs_->list != nullptr) {
    JNIEnv* env = RequireUiThreadEnv(*this);
    jclass ui_class =
        CheckedJni(env, "FindClass", [&] { return env->FindClass("com/apptraverse/ui/android/AppTraverseAndroidUi"); });
    jmethodID release = CheckedJni(env, "GetStaticMethodID", [&] { return env->GetStaticMethodID(
        ui_class, "releaseListContainer", "(Landroid/widget/LinearLayout;)V"); });
    CheckedJni(env, "CallStaticVoidMethod", [&] { return env->CallStaticVoidMethod(ui_class, release, presenter.view_refs_->list); });
    CheckedJni(env, "DeleteLocalRef", [&] { return env->DeleteLocalRef(ui_class); });
  }
  ClearGlobalRef(*this, presenter.view_refs_->list);
  delete presenter.view_refs_;
  presenter.view_refs_ = nullptr;
}

}  // namespace apptraverse::ui::android
