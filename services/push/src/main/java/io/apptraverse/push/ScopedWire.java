package io.apptraverse.push;

import java.io.ByteArrayOutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.StandardCharsets;
import java.util.Base64;

/** New v1 methods carry bounded base64url fields; methods 1-4 stay frozen. */
public final class ScopedWire {
  private ScopedWire() {}
  public static final class Writer {
    private final ByteArrayOutputStream data = new ByteArrayOutputStream();
    public Writer number(long value) {
      for(int i=0;i<8;i++)data.write((int)(value >>> (i*8)) & 255);
      return this;
    }
    public Writer blob(byte[] value) {
      number(value.length);data.writeBytes(value);return this;
    }
    public Writer text(String value) {return blob(value.getBytes(StandardCharsets.UTF_8));}
    public byte[] bytes(){return data.toByteArray();}
    public String value(){return Base64.getUrlEncoder().withoutPadding().encodeToString(bytes());}
  }
  public static final class Reader {
    private final ByteBuffer data;
    public Reader(byte[] value){data=ByteBuffer.wrap(value).order(ByteOrder.LITTLE_ENDIAN);}
    public static Reader value(String value) {
      if(value.length()>2048)throw new IllegalArgumentException("fields too large");
      return new Reader(Base64.getUrlDecoder().decode(value));
    }
    public long number(){if(data.remaining()<8)throw new IllegalArgumentException("field");return data.getLong();}
    public byte[] blob(int maximum) {
      long size=number();
      if(size<0||size>maximum||size>data.remaining())throw new IllegalArgumentException("field size");
      byte[] result=new byte[(int)size];data.get(result);return result;
    }
    public String text(int maximum) {
      try{return StandardCharsets.UTF_8.newDecoder().onMalformedInput(CodingErrorAction.REPORT)
          .decode(ByteBuffer.wrap(blob(maximum))).toString();}
      catch(CharacterCodingException e){throw new IllegalArgumentException("UTF-8");}
    }
    public void done(){if(data.hasRemaining())throw new IllegalArgumentException("trailing fields");}
  }
  public static String app(String value) {
    if(!value.matches("[a-z0-9][a-z0-9_-]{0,63}"))throw new IllegalArgumentException("application");
    return value;
  }
  public static String provider(String value) {
    if(!value.equals("fcm")&&!value.equals("apns")&&!value.equals("web"))
      throw new IllegalArgumentException("provider");
    return value;
  }
}
