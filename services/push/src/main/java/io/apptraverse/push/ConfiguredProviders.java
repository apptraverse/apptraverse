package io.apptraverse.push;

import com.google.auth.oauth2.ServiceAccountCredentials;
import com.google.firebase.FirebaseApp;
import com.google.firebase.FirebaseOptions;
import com.google.firebase.messaging.AndroidConfig;
import com.google.firebase.messaging.AndroidNotification;
import com.google.firebase.messaging.FirebaseMessaging;
import com.google.firebase.messaging.Message;
import com.google.firebase.messaging.Notification;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import java.io.ByteArrayInputStream;
import java.nio.charset.StandardCharsets;
import java.util.Set;

/** Constructs the actual provider used for sends from committed credentials. */
public final class ConfiguredProviders implements ProviderRegistry.Factory {
  private final java.net.http.HttpClient webHttp;
  public ConfiguredProviders(){this(null);}
  ConfiguredProviders(java.net.http.HttpClient webHttp){this.webHttp=webHttp;}
  static String publicInformation(String provider,String revision,byte[] credentials) {
    JsonObject result=new JsonObject();result.addProperty("configured",true);
    result.addProperty("provider",provider);result.addProperty("revision",revision);
    JsonObject source=JsonParser.parseString(new String(credentials,StandardCharsets.UTF_8)).getAsJsonObject();
    String[] visible=switch(provider){case "web"->new String[]{"public_key","subject"};
      case "fcm"->new String[]{"project_id"};default->new String[]{"team_id","key_id"};};
    for(String field:visible)if(source.has(field)&&source.get(field).isJsonPrimitive()&&source.get(field).getAsJsonPrimitive().isString())
      result.addProperty(field,source.get(field).getAsString());
    return result.toString();
  }
  private static String text(JsonObject json,String name) {
    if(!json.has(name)||!json.get(name).isJsonPrimitive()||!json.get(name).getAsJsonPrimitive().isString())
      throw new IllegalArgumentException("Incomplete provider credentials");
    String result=json.get(name).getAsString();if(result.isBlank())throw new IllegalArgumentException("Incomplete provider credentials");
    return result;
  }
  @Override public ProviderRegistry.Provider create(String app,String provider,String revision,byte[] credentials)throws Exception {
    JsonObject json;
    try{json=JsonParser.parseString(new String(credentials,StandardCharsets.UTF_8)).getAsJsonObject();}
    catch(RuntimeException e){throw new IllegalArgumentException("Invalid provider credential document");}
    switch(provider) {
      case "fcm": {
        if(!text(json,"type").equals("service_account")||
            !Set.of("https://oauth2.googleapis.com/token","https://accounts.google.com/o/oauth2/token").contains(text(json,"token_uri")))
          throw new IllegalArgumentException("FCM service-account credentials required");
        String project=text(json,"project_id");
        if(!project.matches("[a-z0-9][a-z0-9-]{3,62}"))throw new IllegalArgumentException("FCM project");
        var account=ServiceAccountCredentials.fromStream(new ByteArrayInputStream(credentials));
        var firebase=FirebaseApp.initializeApp(FirebaseOptions.builder().setCredentials(account)
            .setProjectId(project).setConnectTimeout(10000).setReadTimeout(20000).setWriteTimeout(10000).build(),
            "push-"+app+"-"+revision);
        return new ProviderRegistry.Provider() {
          @Override public void send(String deviceRegistrationToken)throws Exception {
            var message=Message.builder().setToken(deviceRegistrationToken)
                .setNotification(Notification.builder().setTitle("AppTraverse").setBody("New update").build())
                .setAndroidConfig(AndroidConfig.builder().setPriority(AndroidConfig.Priority.HIGH)
                  .setNotification(AndroidNotification.builder().setChannelId("editor_updates").build()).build()).build();
            FirebaseMessaging.getInstance(firebase).send(message);
          }
          @Override public void close(){firebase.delete();}
        };
      }
      case "apns": {
        var apple=new ApplePush(text(json,"team_id"),text(json,"key_id"),text(json,"private_key"));
        return apple::send;
      }
      case "web": {
        var web=webHttp==null?new WebPushSender(text(json,"public_key"),text(json,"private_key"),text(json,"subject")):
            new WebPushSender(text(json,"public_key"),text(json,"private_key"),text(json,"subject"),webHttp);
        return web::send;
      }
      default:throw new IllegalArgumentException("Unsupported provider");
    }
  }
}
