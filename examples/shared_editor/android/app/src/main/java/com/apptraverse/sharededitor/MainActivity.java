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
  private native void startNative(String profile,String name,boolean host,String invite,String mailbox,String accounts);
  private native void renderNative();
  private native boolean checkpointNative();
  private native void stopNative();
  public static void enqueuePublication(){
    UI.post(()->{if(queued)return;queued=true;UI.post(()->{queued=false;MainActivity activity=current.get();if(activity!=null)activity.renderNative();});});
  }
  @Override public void onCreate(Bundle saved){
    super.onCreate(saved);surface=new FrameLayout(this);setContentView(surface);current=new WeakReference<>(this);
    String profile=getIntent().getStringExtra("profile");if(profile==null)profile="default";
    if(!profile.matches("[A-Za-z0-9_-]+"))throw new IllegalArgumentException("Invalid profile name");
    String name=getIntent().getStringExtra("name");if(name==null)name="Android";
    String invite=getIntent().getStringExtra("invite");if(invite==null)invite="";
    String mailbox=getIntent().getStringExtra("mailbox");if(mailbox==null)mailbox="";
    String accounts=getIntent().getStringExtra("accounts");if(accounts==null)accounts="";
    startNative(new java.io.File(getFilesDir(),profile).getAbsolutePath(),name,getIntent().getBooleanExtra("host",true),invite,mailbox,accounts);
  }
  public android.view.ViewGroup contentRoot(){return surface;}
  @Override protected void onStop(){if(!checkpointNative())throw new IllegalStateException("Could not save editor replica");super.onStop();}
  @Override protected void onDestroy(){if(current.get()==this){current.clear();stopNative();}super.onDestroy();}
}
