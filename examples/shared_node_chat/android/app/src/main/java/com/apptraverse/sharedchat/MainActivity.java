package com.apptraverse.sharedchat;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.res.Configuration;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.widget.FrameLayout;
import java.lang.ref.WeakReference;
import com.apptraverse.ui.android.AppTraverseAndroidUi;

public final class MainActivity extends Activity
    implements AppTraverseAndroidUi.ActivityAppearanceHost {
  private static final String PRESENTED_THEME = "presentedChatTheme";
  static {
    System.loadLibrary("shared_chat_android");
  }
  private static final Handler UI = new Handler(Looper.getMainLooper());
  // Indexed by the active UiLanguage published by the chat model.
  private static final String[][] APPEARANCE_LABELS = {
      {"Auto theme", "Light theme", "Dark theme", "Soften dark theme"},
      {"Системная тема", "Светлая тема", "Тёмная тема", "Смягчить тёмную тему"},
  };
  private static WeakReference<MainActivity> current = new WeakReference<>(null);
  private static boolean queued;
  private FrameLayout surface;
  private int appearanceMenuLanguage = -1;
  private int presentedTheme;
  private boolean mountedDark;
  private boolean themeRecreationPosted;
  static native void registerPushTokenNative(String token);
  static void registerPushToken(String token) {
    UI.post(() -> {
      if (current.get() != null)
        registerPushTokenNative(token);
    });
  }
  private native void startNative(String path, String name, boolean host, String invite,
      boolean loadOnly, String pushServiceUid);
  private native int renderNative();
  private native boolean checkpointNative();
  private native void stopNative();

  public static void enqueuePublication() {
    UI.post(() -> {
      if (queued)
        return;
      queued = true;
      UI.post(() -> {
        queued = false;
        MainActivity activity = current.get();
        if (activity != null)
          activity.render();
      });
    });
  }
  @Override
  public void onCreate(Bundle saved) {
    presentedTheme = saved == null ? 0 : saved.getInt(PRESENTED_THEME);
    mountedDark = isDark(presentedTheme);
    setTheme(mountedDark ? android.R.style.Theme_Material : android.R.style.Theme_Material_Light);
    super.onCreate(saved);
    surface = new FrameLayout(this);
    setContentView(surface);
    current = new WeakReference<>(this);
    String profile = getIntent().getStringExtra("profile");
    if (profile == null)
      profile = "default";
    // Profiles are names inside private app storage, never arbitrary external paths.
    if (!profile.matches("[A-Za-z0-9_-]+"))
      throw new IllegalArgumentException("Invalid profile name");
    String name = getIntent().getStringExtra("name");
    if (name == null)
      name = "Android";
    String invite = getIntent().getStringExtra("invite");
    if (invite == null)
      invite = "";
    startNative(new java.io.File(getFilesDir(), profile).getAbsolutePath(), name,
        getIntent().getBooleanExtra("host", true), invite,
        getIntent().getBooleanExtra("loadOnly", false), BuildConfig.PUSH_SERVICE_UID);
    PushSetup.start(this);
    render();
  }

  private void render() {
    int language = renderNative();
    if (!AppTraverseAndroidUi.hasVisibleClient(surface))
      language = -1;
    if (appearanceMenuLanguage != language) {
      appearanceMenuLanguage = language;
      invalidateOptionsMenu();
    }
  }
  public android.view.ViewGroup contentRoot() {
    return surface;
  }
  public boolean copyUid(String uid) {
    ClipboardManager clipboard = getSystemService(ClipboardManager.class);
    if (clipboard == null)
      return false;
    try {
      clipboard.setPrimaryClip(ClipData.newPlainText("SharedNode ID", uid));
      return true;
    } catch (SecurityException denied) {
      return false;
    }
  }
  private boolean isDark(int mode) {
    int systemMode = getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK;
    return mode == 2 || (mode == 0 && systemMode == Configuration.UI_MODE_NIGHT_YES);
  }
  @Override
  public void setPresentedAppearance(int mode, boolean soften) {
    presentedTheme = mode;
    if (mountedDark == isDark(mode) || themeRecreationPosted)
      return;
    // Apply the model publication before Android recreates its themed chrome.
    themeRecreationPosted = true;
    surface.post(() -> {
      themeRecreationPosted = false;
      if (current.get() == this && !isFinishing() && !isDestroyed()
          && mountedDark != isDark(presentedTheme))
        recreate();
    });
  }
  @Override
  protected void onSaveInstanceState(Bundle saved) {
    saved.putInt(PRESENTED_THEME, presentedTheme);
    super.onSaveInstanceState(saved);
  }
  @Override
  public boolean onCreateOptionsMenu(android.view.Menu menu) {
    if (appearanceMenuLanguage >= 0)
      AppTraverseAndroidUi.populateAppearanceMenu(
          surface, menu, APPEARANCE_LABELS[appearanceMenuLanguage]);
    return true;
  }
  @Override
  public boolean onPrepareOptionsMenu(android.view.Menu menu) {
    menu.clear();
    return onCreateOptionsMenu(menu);
  }
  @Override
  protected void onResume() {
    super.onResume();
    PushSetup.resume(this);
  }
  @Override
  protected void onStop() {
    boolean saved = checkpointNative();
    super.onStop();
    if (!saved)
      throw new IllegalStateException("Could not save device preferences");
  }
  @Override
  protected void onDestroy() {
    if (current.get() == this) {
      current.clear();
      if (isFinishing())
        stopNative();
    }
    super.onDestroy();
  }
}
