package com.apptraverse.sharededitor;
import android.app.Activity;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.widget.FrameLayout;
import java.lang.ref.WeakReference;
public final class MainActivity extends Activity {
  static {System.loadLibrary("shared_editor_android");}
  private static final Handler UI=new Handler(Looper.getMainLooper());
  private static WeakReference<MainActivity> current=new WeakReference<>(null);
  private static boolean queued;
  private FrameLayout surface;
  private GoogleSignIn google;
  private static native void googleCompleteNative(long request,byte[] proof,int result);
  static void completeGoogle(long request,byte[] proof,int result){googleCompleteNative(request,proof,result);}
  public static void beginGoogle(long request,String client,String nonce){
    UI.post(()->{MainActivity activity=current.get();
      if(activity==null){completeGoogle(request,new byte[0],1);return;}
      activity.google.start(request,client,nonce);
    });
  }
  public static void cancelGoogle(){UI.post(()->{MainActivity activity=current.get();if(activity!=null)activity.google.cancel();});}
  public static void clearGoogleState(){UI.post(()->{MainActivity activity=current.get();if(activity!=null)activity.google.signOut();});}
  private native void startNative(String profile,String name,boolean host,String invite,String mailbox,String accounts,String updateProvider,String updateStore,boolean offlineAudit);
  private native void renderNative();
  private native boolean checkpointNative();
  private native void stopNative();
  private native void updatePushTokenNative(String token);
  private native void removePushTokenNative();
  public static void registerPushToken(String token){
    UI.post(()->{MainActivity activity=current.get();if(activity!=null)activity.updatePushTokenNative(token);});
  }
  public static void removePushToken(){
    UI.post(()->{MainActivity activity=current.get();if(activity!=null)activity.removePushTokenNative();});
  }
  public static void enqueuePublication(){
    UI.post(()->{if(queued)return;queued=true;UI.post(()->{queued=false;MainActivity activity=current.get();if(activity!=null)activity.renderNative();});});
  }
  @Override public void onCreate(Bundle saved){
    super.onCreate(saved);surface=new FrameLayout(this);setContentView(surface);if(!BuildConfig.OFFLINE_AUDIT)google=new GoogleSignIn(this);current=new WeakReference<>(this);
    String profile=getIntent().getStringExtra("profile");if(profile==null)profile="default";
    if(!profile.matches("[A-Za-z0-9_-]+"))throw new IllegalArgumentException("Invalid profile name");
    String name=getIntent().getStringExtra("name");if(name==null)name="Android";
    String invite=getIntent().getStringExtra("invite");if(invite==null)invite="";
    String mailbox=getIntent().getStringExtra("mailbox");if(mailbox==null)mailbox="";
    String accounts=getIntent().getStringExtra("accounts");if(accounts==null)accounts="";
    String provider=getIntent().getStringExtra("updateProvider");if(provider==null)provider="";
    String store=getIntent().getStringExtra("updateStore");if(store==null)store="";
    if(BuildConfig.OFFLINE_AUDIT){
      startNative(new java.io.File(getFilesDir(),profile).getAbsolutePath(),"Offline audit",true,"","","","","",true);
    }else{
      startNative(new java.io.File(getFilesDir(),profile).getAbsolutePath(),name,getIntent().getBooleanExtra("host",true),invite,mailbox,accounts,provider,store,false);
      PushSetup.start(this);
    }
  }
  public android.view.ViewGroup contentRoot(){return surface;}
  public void copyInvitation(String value){((android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE)).setPrimaryClip(android.content.ClipData.newPlainText("Private editor invitation",value));}
  @Override protected void onStop(){if(!checkpointNative())throw new IllegalStateException("Could not save editor replica");super.onStop();}
  @Override protected void onResume(){super.onResume();if(!BuildConfig.OFFLINE_AUDIT)PushSetup.resume(this);}
  @Override public void onRequestPermissionsResult(int request,String[] permissions,int[] results){super.onRequestPermissionsResult(request,permissions,results);if(!BuildConfig.OFFLINE_AUDIT&&request==702)PushSetup.resume(this);}
  @Override protected void onDestroy(){if(google!=null)google.cancel();if(current.get()==this){current.clear();stopNative();}super.onDestroy();}
}
