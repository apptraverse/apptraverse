package com.apptraverse.sharededitor;
import android.content.Context;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.FrameLayout;
/** Password remains only in this native field and the submitted worker command. */
public final class PasswordView extends EditText {
  private long presenter;
  private static native void submitted(long presenter);
  public PasswordView(Context context){
    super(context);setSingleLine(true);
    setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);
    setContentDescription("Account password");
    if(android.os.Build.VERSION.SDK_INT>=26)setImportantForAutofill(android.view.View.IMPORTANT_FOR_AUTOFILL_NO_EXCLUDE_DESCENDANTS);
    setOnEditorActionListener((view,action,event)->{if(presenter!=0)submitted(presenter);return true;});
  }
  public static PasswordView create(ViewGroup parent,int id,long presenter){
    PasswordView view=new PasswordView(parent.getContext());view.presenter=presenter;view.setTag(id);
    parent.addView(view,new FrameLayout.LayoutParams(1,1));return view;
  }
  public String readSecret(){return getText().toString();}
  public void sync(boolean busy,boolean signedIn,boolean visible){setEnabled(!busy);setVisibility(visible?VISIBLE:GONE);if(signedIn)setText("");}
  public void release(){presenter=0;setText("");setOnEditorActionListener(null);((ViewGroup)getParent()).removeView(this);}
}
