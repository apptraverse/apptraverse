package com.apptraverse.sharededitor;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.KeyEvent;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.FrameLayout;
import java.util.ArrayList;

/** Native text layout owns only measurements, editing and named caret drawing. */
public final class DocumentView extends EditText {
  private long presenter;
  private boolean applying;
  private final Paint marker = new Paint(Paint.ANTI_ALIAS_FLAG);
  private static final class Caret { String uid,name; long end; }
  private final ArrayList<Caret> carets = new ArrayList<>();
  private static native void edited(long presenter,String value);
  private static native void selection(long presenter,long start,long end);
  private static native void command(long presenter,int action);
  public DocumentView(Context context) {
    super(context);
    setGravity(android.view.Gravity.TOP|android.view.Gravity.START);
    setTypeface(android.graphics.Typeface.MONOSPACE);
    setSingleLine(false);setMinLines(3);setTextSize(16);
    setContentDescription("Shared document");
    addTextChangedListener(new TextWatcher(){
      public void beforeTextChanged(CharSequence s,int start,int count,int after){}
      public void onTextChanged(CharSequence s,int start,int before,int count){
        if(!applying&&presenter!=0)edited(presenter,s.toString());
      }
      public void afterTextChanged(Editable value){}
    });
  }
  public static DocumentView create(ViewGroup parent,int id,long presenter){
    DocumentView view=new DocumentView(parent.getContext());view.presenter=presenter;view.setTag(id);
    parent.addView(view,new FrameLayout.LayoutParams(1,1));return view;
  }
  public void sync(String value,boolean apply,boolean enabled){
    applying=true;
    if(apply&&!getText().toString().equals(value)){
      int a=getSelectionStart(),b=getSelectionEnd();setText(value);
      setSelection(Math.max(0,Math.min(a,value.length())),Math.max(0,Math.min(b,value.length())));
    }
    setEnabled(enabled);applying=false;
  }
  public void clearCarets(){carets.clear();}
  public void addCaret(String uid,String name,long end){Caret caret=new Caret();caret.uid=uid;caret.name=name;caret.end=end;carets.add(caret);}
  @Override protected void onSelectionChanged(int start,int end){
    super.onSelectionChanged(start,end);
    if(!applying&&presenter!=0&&start>=0&&end>=0){
      String text=getText().toString();selection(presenter,text.codePointCount(0,start),text.codePointCount(0,end));
    }
  }
  @Override public boolean onKeyDown(int code,KeyEvent event){
    if(event.isCtrlPressed()&&(code==KeyEvent.KEYCODE_Z||code==KeyEvent.KEYCODE_Y)){
      command(presenter,code==KeyEvent.KEYCODE_Y||event.isShiftPressed()?205:204);return true;
    }
    return super.onKeyDown(code,event);
  }
  @Override public boolean onTextContextMenuItem(int id){
    if(id==android.R.id.undo||id==android.R.id.redo){command(presenter,id==android.R.id.undo?204:205);return true;}
    return super.onTextContextMenuItem(id);
  }
  @Override protected void onDraw(Canvas canvas){
    super.onDraw(canvas);android.text.Layout layout=getLayout();if(layout==null)return;
    String text=getText().toString();int count=text.codePointCount(0,text.length()),collision=0;
    int[] colors={0xff9e1957,0xff006870,0xff3e4aaa,0xff994700};
    marker.setStrokeWidth(2*getResources().getDisplayMetrics().density);
    marker.setTextSize(12*getResources().getDisplayMetrics().scaledDensity);
    for(Caret peer:carets){
      int offset=text.offsetByCodePoints(0,(int)Math.min(peer.end,count));int line=layout.getLineForOffset(offset);
      float x=getTotalPaddingLeft()+layout.getPrimaryHorizontal(offset),y=getTotalPaddingTop()+layout.getLineTop(line);
      float height=layout.getLineBottom(line)-layout.getLineTop(line);
      marker.setColor(colors[Math.floorMod(peer.uid.hashCode(),colors.length)]);
      canvas.drawLine(x,y,x,y+height,marker);canvas.drawText(peer.name,x+4,y+marker.getTextSize()+(collision++%2)*height,marker);
    }
  }
  public void release(){presenter=0;((ViewGroup)getParent()).removeView(this);}
}
