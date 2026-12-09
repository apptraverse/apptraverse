package com.apptraverse.sharededitor;
import android.content.Context;
import android.view.ViewGroup;
import android.widget.ImageView;
import android.widget.FrameLayout;
public final class LogoView extends ImageView {
  public LogoView(Context context){super(context);setContentDescription("Shared editor logo");setScaleType(ScaleType.FIT_CENTER);}
  public static LogoView create(ViewGroup parent,int id){LogoView view=new LogoView(parent.getContext());view.setTag(id);parent.addView(view,new FrameLayout.LayoutParams(1,1));return view;}
  public void sync(byte[] png){android.graphics.Bitmap image=android.graphics.BitmapFactory.decodeByteArray(png,0,png.length);if(image==null)throw new IllegalArgumentException("Invalid editor Image PNG");setImageBitmap(image);}
  public void release(){setImageDrawable(null);((ViewGroup)getParent()).removeView(this);}
}
