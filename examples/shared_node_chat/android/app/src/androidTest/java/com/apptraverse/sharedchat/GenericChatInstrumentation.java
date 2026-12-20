package com.apptraverse.sharedchat;

import android.accessibilityservice.AccessibilityServiceInfo;
import android.app.Activity;
import android.app.Application;
import android.app.Instrumentation;
import android.app.UiAutomation;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.content.res.Configuration;
import android.graphics.Rect;
import android.os.Bundle;
import android.os.SystemClock;
import android.text.TextUtils;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewTreeObserver;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.accessibility.AccessibilityWindowInfo;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.widget.EditText;
import android.widget.TextView;
import android.widget.Button;
import java.io.DataInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.List;
import java.util.concurrent.Callable;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

/** Native widget and lifecycle acceptance using the selected APK's transport. */
public final class GenericChatInstrumentation extends Instrumentation {
  private static final String LOCAL_PEER_UID = "00000000-0000-4000-8000-000000000002";
  private static final String PEER_REPLY = "peer-reply \u041f\u0440\u0438\u0432\u0435\u0442 \ud83c\udf0d";
  private static final byte[] EXPERIMENTAL_LOCAL_SENTINEL =
      "earlier experimental LOCAL fixture".getBytes(StandardCharsets.UTF_8);
  private Bundle arguments;
  private Activity activity;
  private final LifecycleProbe lifecycle = new LifecycleProbe();
  private static final class LifecycleProbe implements Application.ActivityLifecycleCallbacks {
    volatile Activity created;
    public void onActivityCreated(Activity a, Bundle state) {
      if (a instanceof MainActivity)
        created = a;
    }
    public void onActivityStarted(Activity a) {}
    public void onActivityResumed(Activity a) {}
    public void onActivityPaused(Activity a) {}
    public void onActivityStopped(Activity a) {}
    public void onActivitySaveInstanceState(Activity a, Bundle b) {}
    public void onActivityDestroyed(Activity a) {}
  }
  private final String marker = "android-native \u041f\u0440\u0438\u0432\u0435\u0442 \ud83c\udf0d";
  @Override
  public void onCreate(Bundle args) {
    arguments = args;
    start();
  }
  @Override
  public void onStart() {
    Bundle result = new Bundle();
    Application application = (Application) getTargetContext().getApplicationContext();
    application.registerActivityLifecycleCallbacks(lifecycle);
    try {
      String profile = arguments.getString("profile", "native_acceptance");
      String mode = arguments.getString("mode",
          BuildConfig.LOCAL_CHAT_FIXTURE ? "fixture_host" : "full");
      boolean fixtureJoin = "fixture_join".equals(mode);
      boolean fixtureHost = "fixture_host".equals(mode);
      if (fixtureJoin || fixtureHost)
        check(BuildConfig.LOCAL_CHAT_FIXTURE, "fixture mode requires the local APK");
      if (BuildConfig.LOCAL_CHAT_FIXTURE && "local_prepare".equals(mode))
        prepareExperimentalLocal(profile);
      activity = launch(profile, mode.startsWith("local_"), !fixtureJoin);
      if (fixtureJoin) joinLocalPeer();
      await(() -> value(108) != null && value(108).isEnabled(), "connected room");
      if (fixtureJoin || fixtureHost) {
        verifyNativeComposition(fixtureHost);
        if (fixtureHost) {
          copyAndCheck();
          verifyLongNativeInput();
          verifyInProcessRemount();
        } else {
          setText(marker);
          click(108);
        }
        await(() -> text(106).contains(PEER_REPLY), "local peer received and replied");
        result.putString("stream", "PASS Android native " + mode
            + " with a local SharedNode peer\n");
        finish(Activity.RESULT_OK, result);
        return;
      }
      if ("send_latency".equals(mode)) {
        measureSendLatency();
        result.putString("stream", "PASS Android send latency\n");
        finish(Activity.RESULT_OK, result);
        return;
      }
      if ("local_prepare".equals(mode) || "local_verify".equals(mode)) {
        verifyLocalPreferences(profile, "local_prepare".equals(mode));
        result.putString("stream", "PASS Android native LOCAL " + mode + "\n");
        result.putInt("nativePid", android.os.Process.myPid());
        finish(Activity.RESULT_OK, result);
        return;
      }
      if ("local_localized_layout".equals(mode)) {
        verifyLocalizedLayout();
        result.putString("stream",
            "PASS Android Russian appearance menu, single-line Send and fully visible room status\n");
        finish(Activity.RESULT_OK, result);
        return;
      }
      if ("long_text".equals(arguments.getString("mode"))) {
        verifyLongNativeInput();
        result.putString("stream",
            "PASS Android native IME commitText40 and fresh-timestamp40 keys, normal publications "
                + "and Enter\n");
        finish(Activity.RESULT_OK, result);
        return;
      }
      check(onUi(() -> currentActivity().getResources().getConfiguration().fontScale) == 1.0f,
          "normalized font-scale baseline");
      status("FONT_SCALE baseline=1.0 target=1.15");
      status("HOST_UID " + text(101));
      check("Message".contentEquals(value(107).getContentDescription()),
          "composer accessible name");
      check("Messages".contentEquals(value(106).getContentDescription()),
          "transcript accessible name");
      check(((EditText) value(106)).getKeyListener() == null, "transcript read-only");
      check(value(105) != null, "native participant list");
      setText("abcdef");
      onUi(() -> {
        EditText e = input();
        e.requestFocus();
        e.setSelection(3);
        return null;
      });
      copyAndCheck();
      await(() -> text(107).equals("abcdef"), "unrelated publication retains draft");
      check(onUi(() -> input().getSelectionStart()) == 3, "caret retained");
      sendStringSync("Z");
      await(() -> text(107).equals("abcZdef"), "native insertion at caret");
      setText(marker);
      onUi(() -> {
        input().onEditorAction(EditorInfo.IME_ACTION_DONE);
        return null;
      });
      await(() -> text(106).contains(marker), "Unicode outbound accepted");
      await(() -> text(107).isEmpty(), "Enter clears composer");
      check(occurrences(text(106), marker) == 1, "Enter once");
      status("WAIT_PEER_UNICODE");
      await(
          ()
              -> text(106).contains(PEER_REPLY),
          "Unicode peer reply");
      setText("revision-before-remount");
      onUi(() -> {
        input().setSelection(7);
        return null;
      });
      status("REQUEST_ROTATION");
      await(()
                -> onUi(()
                            -> currentActivity().getResources().getConfiguration().orientation
                        == Configuration.ORIENTATION_LANDSCAPE),
          "native rotation");
      check(text(107).equals("revision-before-remount"), "draft survives rotation");
      setText("rotated-revision-before-remount");
      float oldSize = onUi(() -> input().getTextSize());
      Activity old = activity;
      status("REQUEST_FONT_SCALE");
      await(()
                -> onUi(() -> currentActivity().getResources().getConfiguration().fontScale) > 1.0f,
          "system font scale changed");
      Thread.sleep(2000);
      if (lifecycle.created == old)
        onUi(() -> {
          old.recreate();
          return null;
        });
      await(()
                -> lifecycle.created != null && lifecycle.created != old,
          "Activity recreation callback");
      Activity remounted = lifecycle.created;
      activity = remounted;
      status("REMOUNT candidate=" + System.identityHashCode(activity));
      await(() -> {
        if (lifecycle.created != activity) {
          activity = lifecycle.created;
          status("REMOUNT latest=" + System.identityHashCode(activity));
        }
        return value(107) != null;
      }, "remounted native composer");
      await(() -> text(107).equals("rotated-revision-before-remount"), "draft survives remount");
      check(onUi(() -> input().getTextSize()) > oldSize, "native SP font scale");
      setText("after-remount-send");
      click(108);
      await(()
                -> text(106).contains("after-remount-send"),
          "native edit/send after nonzero revision remount");
      await(() -> text(107).isEmpty(), "button clears composer");
      check(onUi(() -> input().hasFocus()), "Send returns composer focus");
      setText("replacement-draft");
      await(() -> text(107).equals("replacement-draft"), "new draft survives Send acknowledgement");
      // Finish and relaunch in this process, preserving SDK identity but no business RAM.
      Activity previousOwner = currentActivity();
      onUi(() -> {
        previousOwner.finish();
        return null;
      });
      activity = launch(profile, true, true);
      await(() -> value(102) != null && value(102).isEnabled(), "fresh session Copy enabled");
      check(text(106).isEmpty() && text(107).isEmpty(), "business reset after finish");
      // Exercise a delayed native teardown callback from the obsolete owner.
      onUi(() -> {
        java.lang.reflect.Method stop = MainActivity.class.getDeclaredMethod("stopNative");
        stop.setAccessible(true);
        stop.invoke(previousOwner);
        return null;
      });
      check(value(102) != null && value(102).isEnabled(), "stale owner teardown ignored");
      copyAndCheck();
      result.putString("stream",
          "PASS Android native Unicode peer exchange, a11y/read-only/list, caret, Enter once, "
              + "rotation/font-scale Activity remount/edit/Send/focus, same-process first Copy "
              + "reset\n");
      status("NATIVE_ACCEPTANCE_PASS");
      finish(Activity.RESULT_OK, result);
    } catch (Throwable failure) {
      result.putString("stream", "FAIL " + android.util.Log.getStackTraceString(failure));
      finish(Activity.RESULT_CANCELED, result);
    } finally {
      application.unregisterActivityLifecycleCallbacks(lifecycle);
    }
  }
  private void joinLocalPeer() throws Exception {
    await(() -> value(104) != null && value(104).isEnabled(), "native Join enabled");
    onUi(() -> {
      EditText invite = currentActivity().getWindow().getDecorView().findViewWithTag(103);
      check(invite != null && invite.isShown(), "native invite editor");
      invite.setText(LOCAL_PEER_UID);
      return null;
    });
    click(104);
  }

  private static boolean shown(View view) {
    return view != null && view.isShown();
  }

  private void verifyNativeComposition(boolean host) throws Exception {
    String tree = onUi(() -> {
      View root = currentActivity().getWindow().getDecorView();
      EditText uid = root.findViewWithTag(101);
      View copy = root.findViewWithTag(102);
      View invite = root.findViewWithTag(103);
      View join = root.findViewWithTag(104);
      View participants = root.findViewWithTag(105);
      EditText messages = root.findViewWithTag(106);
      EditText composer = root.findViewWithTag(107);
      View send = root.findViewWithTag(108);
      View status = root.findViewWithTag(109);
      check(shown(uid) == host && shown(copy) == host, "host UID and Copy visibility");
      check(shown(invite) != host && shown(join) != host, "client invite and Join visibility");
      if (host) {
        check(uid.getKeyListener() == null && copy instanceof Button, "native read-only UID and Copy");
      } else {
        check(invite instanceof EditText && join instanceof Button, "native invite field and Join");
      }
      check(shown(participants) && shown(messages) && shown(composer) && shown(status),
          "attached participants, messages, composer and status");
      check(send instanceof Button && send.isEnabled(), "native Send button");
      check("Messages".contentEquals(messages.getContentDescription())
          && messages.getKeyListener() == null, "read-only accessible transcript");
      check("Message".contentEquals(composer.getContentDescription()), "accessible composer");
      int[] people = new int[2], transcript = new int[2], draft = new int[2],
          action = new int[2], bottom = new int[2];
      participants.getLocationInWindow(people);
      messages.getLocationInWindow(transcript);
      composer.getLocationInWindow(draft);
      send.getLocationInWindow(action);
      status.getLocationInWindow(bottom);
      check(people[0] < transcript[0] && transcript[1] < draft[1]
          && draft[0] < action[0] && draft[1] < bottom[1], "common native layout order");
      return "ANDROID_NATIVE_TREE " + (host ? "uid,copy" : "invite,join")
          + " / participants | messages,composer,send / status";
    });
    status(tree);
  }

  private void verifyInProcessRemount() throws Exception {
    setText("fixture-draft-before-remount");
    Activity previous = currentActivity();
    onUi(() -> {
      previous.recreate();
      return null;
    });
    await(() -> currentActivity() != previous && value(107) != null,
        "replacement native Activity and composer");
    check(text(107).equals("fixture-draft-before-remount"), "draft survives native remount");
    click(108);
    await(() -> text(106).contains("fixture-draft-before-remount") && text(107).isEmpty(),
        "native Send after remount");
    check(onUi(() -> input().hasFocus()), "native composer focus after remount Send");
  }
  private boolean nativeDarkChecked() throws Exception {
    return onUi(() -> {
      android.widget.PopupMenu observation =
          new android.widget.PopupMenu(currentActivity(), input());
      currentActivity().onPrepareOptionsMenu(observation.getMenu());
      android.view.MenuItem dark = observation.getMenu().findItem(102);
      return dark != null && dark.isChecked();
    });
  }

  private void selectNativeDarkTheme() throws Exception {
    openNativeAppearanceMenu("Dark theme");
  }

  private void verifyLocalizedLayout() throws Exception {
    await(this::nativeDarkChecked, "native LOCAL Dark after Russian USER import");
    await(() -> onUi(() -> {
      Button send = currentActivity().getWindow().getDecorView().findViewWithTag(108);
      if (send == null || send.isLayoutRequested() || !send.isShown()
          || !"Отправить".contentEquals(send.getText()))
        return false;
      android.text.Layout layout = send.getLayout();
      return layout != null && layout.getLineCount() == 1 && layout.getEllipsisCount(0) == 0
          && layout.getLineEnd(0) == layout.getText().length()
          && layout.getLineWidth(0) <= send.getWidth()
              - send.getCompoundPaddingLeft() - send.getCompoundPaddingRight();
    }), "Russian native Send label fits on one line");
    verifyLocalizedStatus();
    openNativeAppearanceMenu(null, "Системная тема", "Светлая тема", "Тёмная тема",
        "Смягчить тёмную тему");
  }

  private void verifyLocalizedStatus() throws Exception {
    String expected = "В сети | Комната создана. Передайте участникам свой Aether ID";
    await(() -> onUi(() -> {
      TextView label = currentActivity().getWindow().getDecorView().findViewWithTag(109);
      return label != null && !label.isLayoutRequested() && expected.contentEquals(label.getText());
    }), "connected host status laid out in Russian");
    onUi(() -> {
      TextView label = currentActivity().getWindow().getDecorView().findViewWithTag(109);
      android.text.Layout layout = label.getLayout();
      check(layout != null && layout.getLineCount() > 0, "native room status text layout");
      int lastLine = layout.getLineCount() - 1;
      check(layout.getLineEnd(lastLine) == expected.length(), "all room status text laid out");
      for (int i = 0; i <= lastLine; ++i)
        check(layout.getEllipsisCount(i) == 0, "no abbreviated room status text");
      int requiredHeight = label.getCompoundPaddingTop() + layout.getHeight()
          + label.getCompoundPaddingBottom();
      check(label.getHeight() >= requiredHeight, "room status height "
          + label.getHeight() + " < native text height " + requiredHeight);
      Rect bounds = new Rect(0, 0, label.getWidth(), label.getHeight());
      Rect visible = new Rect();
      check(label.getLocalVisibleRect(visible) && visible.contains(bounds),
          "room status visible on opening " + visible + " of " + bounds);
      int[] position = new int[2];
      label.getLocationOnScreen(position);
      visible.offset(position[0], position[1]);
      status("ROOM_STATUS_VISIBLE lines=" + layout.getLineCount() + " screen=" + visible);
      return null;
    });
  }

  private void openNativeAppearanceMenu(String activate, String... expectedLabels)
      throws Exception {
    UiAutomation automation = getUiAutomation(UiAutomation.FLAG_DONT_SUPPRESS_ACCESSIBILITY_SERVICES);
    AccessibilityServiceInfo service = automation.getServiceInfo();
    int originalFlags = service.flags;
    service.flags |= AccessibilityServiceInfo.FLAG_RETRIEVE_INTERACTIVE_WINDOWS;
    automation.setServiceInfo(service);
    try {
      onUi(() -> {
        currentActivity().openOptionsMenu();
        return null;
      });
      for (String label : expectedLabels)
        await(() -> findNativeMenuItem(automation, label, false), "visible native menu " + label);
      if (activate != null)
        await(() -> findNativeMenuItem(automation, activate, true), "real native Dark menu action");
    } finally {
      service.flags = originalFlags;
      automation.setServiceInfo(service);
    }
  }

  private boolean findNativeMenuItem(UiAutomation automation, String label, boolean activate) {
    List<AccessibilityWindowInfo> windows = automation.getWindows();
    try {
      for (AccessibilityWindowInfo window : windows) {
        if (findNativeMenuItem(window.getRoot(), label, activate))
          return true;
      }
      return windows.isEmpty()
          && findNativeMenuItem(automation.getRootInActiveWindow(), label, activate);
    } finally {
      for (AccessibilityWindowInfo window : windows)
        window.recycle();
    }
  }

  private boolean findNativeMenuItem(AccessibilityNodeInfo root, String label, boolean activate) {
    if (root == null)
      return false;
    List<AccessibilityNodeInfo> items = root.findAccessibilityNodeInfosByText(label);
    try {
      String packageName = getTargetContext().getPackageName();
      for (AccessibilityNodeInfo item : items) {
        if (item.isVisibleToUser() && item.isEnabled()
            && TextUtils.equals(item.getPackageName(), packageName)
            && TextUtils.equals(item.getText(), label)
            && (!activate || clickItemOrRow(item, packageName)))
          return true;
      }
      return false;
    } finally {
      for (AccessibilityNodeInfo item : items)
        item.recycle();
      root.recycle();
    }
  }

  private static boolean clickItemOrRow(AccessibilityNodeInfo item, String packageName) {
    AccessibilityNodeInfo row = item;
    while (row != null) {
      boolean inMenu = row.isVisibleToUser() && row.isEnabled()
          && TextUtils.equals(row.getPackageName(), packageName);
      boolean clicked = inMenu && row.isClickable()
          && row.performAction(AccessibilityNodeInfo.ACTION_CLICK);
      AccessibilityNodeInfo parent = inMenu && !clicked ? row.getParent() : null;
      if (row != item)
        row.recycle();
      if (clicked)
        return true;
      row = parent;
    }
    return false;
  }

  private File profileRoot(String profile) {
    check(profile.matches("[A-Za-z0-9_-]+"), "private fixture profile name");
    return new File(getTargetContext().getFilesDir(), profile);
  }

  private File experimentalLocalFile(String profile) {
    return new File(profileRoot(profile), "local/user.bin");
  }

  private void prepareExperimentalLocal(String profile) throws IOException {
    File file = experimentalLocalFile(profile);
    File directory = file.getParentFile();
    check(directory.isDirectory() || directory.mkdirs(), "experimental LOCAL fixture directory");
    if (file.createNewFile()) {
      try (FileOutputStream output = new FileOutputStream(file)) {
        output.write(EXPERIMENTAL_LOCAL_SENTINEL);
      }
    }
    verifyExperimentalLocal(profile);
  }

  private void verifyExperimentalLocal(String profile) throws IOException {
    byte[] actual = new byte[EXPERIMENTAL_LOCAL_SENTINEL.length];
    try (DataInputStream input = new DataInputStream(
        new FileInputStream(experimentalLocalFile(profile)))) {
      input.readFully(actual);
      check(Arrays.equals(actual, EXPERIMENTAL_LOCAL_SENTINEL) && input.read() == -1,
          "earlier experimental LOCAL bytes are preserved");
    }
  }

  private void verifyLocalPreferences(String profile, boolean prepare) throws Exception {
    String uid = text(101);
    check(uid.matches("[0-9a-f-]{36}"), "nonempty endpoint UID");
    if (prepare) {
      setText("local-business-message");
      onUi(() -> {
        input().onEditorAction(EditorInfo.IME_ACTION_DONE);
        return null;
      });
      await(()
                -> text(106).contains("local-business-message") && text(107).isEmpty(),
          "business before cold stop");
      setText("local-unsaved-draft");
      selectNativeDarkTheme();
      await(this::nativeDarkChecked, "published native Dark state");
      status("LOCAL_PREPARED_UID " + uid);
      Activity owner = currentActivity();
      onUi(() -> {
        owner.finish();
        return null;
      });
      await(() -> onUi(owner::isDestroyed), "onStop/final LOCAL completed");
    } else {
      check(uid.equals(arguments.getString("expectedUid")), BuildConfig.LOCAL_CHAT_FIXTURE
          ? "fixture endpoint UID across cold start" : "SDK identity cold restore");
      check(!Integer.toString(android.os.Process.myPid()).equals(arguments.getString("oldPid")),
          "new cold process");
      check(text(106).isEmpty() && text(107).isEmpty(), "business/draft absent after cold process");
      await(this::nativeDarkChecked, "native LOCAL Dark cold restore");
    }
    File root = profileRoot(profile);
    check(new File(root, "ui-s0/local/user.bin").isFile(), "current S0 Android LOCAL file");
    check(!new File(root, "user.bin").exists()
            && !new File(root, "ui-s0/user.bin").exists()
            && !new File(root, "transport/user.bin").exists(),
        "default Android language has no USER file and business stays in RAM");
    if (BuildConfig.LOCAL_CHAT_FIXTURE)
      verifyExperimentalLocal(profile);
  }
  private void verifyLongNativeInput() throws Exception {
    String ime = "imeabcdefghijklmnopqrstuvwxyz0123456789A";
    String keys = "abcdefghijklmnopqrstuvwxyz0123456789ABCD";
    check(ime.length() == 40 && keys.length() == 40, "forty-character payloads");
    setText("");
    onUi(() -> {
      InputConnection connection = input().onCreateInputConnection(new EditorInfo());
      check(connection != null, "native input connection");
      check(connection.commitText(ime, 1), "native IME commit");
      return null;
    });
    await(() -> text(107).equals(ime), "native IME forty");
    onUi(() -> {
      input().onEditorAction(EditorInfo.IME_ACTION_DONE);
      return null;
    });
    await(() -> text(106).contains(ime) && text(107).isEmpty(), "IME forty model/send");
    check(occurrences(text(106), ime) == 1, "IME forty Enter once");
    status("IME40_PASS");
    setText("");
    // Instrumentation refreshes each event timestamp, without sleeps or pacing.
    sendStringSync(keys);
    await(() -> text(107).equals(keys), "fresh timestamp forty");
    check(onUi(() -> input().hasFocus()), "forty-character focus");
    sendKeyDownUpSync(KeyEvent.KEYCODE_ENTER);
    await(() -> text(106).contains(keys) && text(107).isEmpty(), "key forty model/send");
    check(occurrences(text(106), keys) == 1, "key forty Enter once");
    status("FRESH_KEYS40_PASS");
  }
  private void measureSendLatency() throws Exception {
    for (int i = 0; i < 3; ++i) {
      String marker = "latency-" + SystemClock.elapsedRealtimeNanos();
      setText(marker);
      View send = value(108);
      TextView history = (TextView) value(106);
      CountDownLatch drawn = new CountDownLatch(1);
      long[] timestamps = new long[2];
      ViewTreeObserver.OnPreDrawListener listener = () -> {
        if (drawn.getCount() != 0 && history.getText().toString().contains(marker)) {
          timestamps[1] = SystemClock.elapsedRealtimeNanos();
          drawn.countDown();
        }
        return true;
      };
      try {
        onUi(() -> {
          history.getViewTreeObserver().addOnPreDrawListener(listener);
          timestamps[0] = SystemClock.elapsedRealtimeNanos();
          check(send.performClick(), "native Send click");
          return null;
        });
        check(drawn.await(30, TimeUnit.SECONDS), "local message draw");
        status("SEND_TO_LOCAL_PREDRAW_MS " +
            TimeUnit.NANOSECONDS.toMillis(timestamps[1] - timestamps[0]));
      } finally {
        onUi(() -> {
          history.getViewTreeObserver().removeOnPreDrawListener(listener);
          return null;
        });
      }
    }
  }
  private Activity launch(String profile, boolean load, boolean host) {
    Intent intent = new Intent(getTargetContext(), MainActivity.class);
    intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
    intent.putExtra("profile", profile)
        .putExtra("name", "AndroidNative")
        .putExtra("host", host && !("send_latency".equals(arguments.getString("mode"))
            && arguments.containsKey("hostUid")))
        .putExtra("invite", arguments.getString("hostUid", ""))
        .putExtra("loadOnly", load);
    return startActivitySync(intent);
  }
  private Activity currentActivity() {
    return lifecycle.created;
  }
  private View value(int id) throws Exception {
    return onUi(() -> currentActivity().getWindow().getDecorView().findViewWithTag(id));
  }
  private EditText input() {
    return currentActivity().getWindow().getDecorView().findViewWithTag(107);
  }
  private String text(int id) throws Exception {
    return onUi(()
                    -> ((TextView) currentActivity().getWindow().getDecorView().findViewWithTag(id))
                        .getText()
                        .toString());
  }
  private void setText(String text) throws Exception {
    onUi(() -> {
      input().setText(text);
      input().setSelection(text.length());
      input().requestFocus();
      return null;
    });
  }
  private void click(int id) throws Exception {
    onUi(() -> {
      View v = currentActivity().getWindow().getDecorView().findViewWithTag(id);
      check(v != null && v.isEnabled(), "click enabled " + id);
      v.performClick();
      return null;
    });
  }
  private void copyAndCheck() throws Exception {
    String uid = text(101);
    onUi(() -> {
      clipboard().setPrimaryClip(ClipData.newPlainText("test", "sentinel"));
      return null;
    });
    click(102);
    await(
        ()
            -> onUi(()
                        -> clipboard().hasPrimaryClip()
                    && clipboard().getPrimaryClip().getItemAt(0).getText().toString().equals(uid)),
        "native Copy clipboard");
  }
  private ClipboardManager clipboard() {
    return (ClipboardManager) currentActivity().getSystemService(Activity.CLIPBOARD_SERVICE);
  }
  private interface Condition {
    boolean get() throws Exception;
  }
  private void await(Condition condition, String what) throws Exception {
    long end = System.currentTimeMillis() + 120000;
    do {
      if (condition.get())
        return;
      Thread.sleep(200);
    } while (System.currentTimeMillis() < end);
    throw new AssertionError("Timeout: " + what);
  }
  private <T> T onUi(Callable<T> task) throws Exception {
    final Object[] result = new Object[1];
    final Throwable[] error = new Throwable[1];
    runOnMainSync(() -> {
      try {
        result[0] = task.call();
      } catch (Throwable t) {
        error[0] = t;
      }
    });
    if (error[0] != null)
      throw new RuntimeException(error[0]);
    return (T) result[0];
  }
  private void status(String text) {
    Bundle b = new Bundle();
    b.putString("stream", text + "\n");
    sendStatus(0, b);
  }
  private static void check(boolean condition, String what) {
    if (!condition)
      throw new AssertionError(what);
  }
  private static int occurrences(String value, String needle) {
    int n = 0, p = 0;
    while ((p = value.indexOf(needle, p)) >= 0) {
      ++n;
      p += needle.length();
    }
    return n;
  }
}
