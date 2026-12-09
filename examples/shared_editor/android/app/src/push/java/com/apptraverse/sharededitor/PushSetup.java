package com.apptraverse.sharededitor;
import android.app.Activity;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.content.pm.PackageManager;
import android.os.Build;
import com.google.firebase.messaging.FirebaseMessaging;
final class PushSetup {
  static void start(Activity activity){
    if(Build.VERSION.SDK_INT>=26)activity.getSystemService(NotificationManager.class).createNotificationChannel(
      new NotificationChannel("editor_updates","Editor updates",NotificationManager.IMPORTANCE_HIGH));
    if(Build.VERSION.SDK_INT>=33&&activity.checkSelfPermission("android.permission.POST_NOTIFICATIONS")!=PackageManager.PERMISSION_GRANTED)
      activity.requestPermissions(new String[]{"android.permission.POST_NOTIFICATIONS"},702);
  }
  static void resume(Activity activity){
    activity.getSystemService(NotificationManager.class).cancelAll();
    if(Build.VERSION.SDK_INT>=33&&activity.checkSelfPermission("android.permission.POST_NOTIFICATIONS")!=PackageManager.PERMISSION_GRANTED){MainActivity.removePushToken();return;}
    // Firebase owns background token persistence. Re-read its current value;
    // native pending/receipt belongs to private AppTraverse LOCAL, not a Bundle.
    FirebaseMessaging.getInstance().getToken().addOnSuccessListener(MainActivity::registerPushToken)
      .addOnFailureListener(error->android.util.Log.w("EditorPush","Device registration unavailable"));
  }
}
