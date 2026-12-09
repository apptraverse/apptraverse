package com.apptraverse.sharededitor;
import com.google.firebase.messaging.FirebaseMessagingService;
import com.google.firebase.messaging.RemoteMessage;
public final class EditorMessagingService extends FirebaseMessagingService {
  @Override public void onNewToken(String token){MainActivity.registerPushToken(token);}
  @Override public void onMessageReceived(RemoteMessage message){
    // Open replicas receive actual document Events through SharedSync. A push
    // is only a wake signal; foreground delivery must not duplicate a notice.
  }
}
