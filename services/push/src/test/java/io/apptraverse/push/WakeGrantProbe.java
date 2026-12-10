package io.apptraverse.push;

import java.nio.file.Files;
import java.nio.file.Path;
import java.security.PublicKey;
import java.time.Clock;
import java.time.Instant;
import java.time.ZoneId;
import java.util.ArrayList;
import java.util.Base64;
import java.util.List;
import java.util.Map;
import java.util.UUID;

/** Native authority interoperability, without cloud/provider credentials.
 * All grants come from protected files produced by the actual native handler.
 * Only the provider network sink is substituted in this isolated probe. */
public final class WakeGrantProbe {
  private static long sequence;
  private record Signed(String encoded,ProviderGrantVerifier.Grant grant){}
  private static final class TestClock extends Clock {
    Instant now=Instant.now();
    public ZoneId getZone(){return ZoneId.of("UTC");}
    public Clock withZone(ZoneId zone){return this;}
    public Instant instant(){return now;}
  }
  private static void check(boolean condition){if(!condition)throw new IllegalArgumentException("interop invariant");}
  private static Signed read(Path path,ProviderGrantVerifier verifier)throws Exception{
    check(Files.size(path)<=4096);String encoded=Files.readString(path).strip();
    // Test transport selects its public fixture UID from the opaque envelope;
    // verification below authenticates every claim before any scoped request.
    String[] parts=encoded.split("\\.",-1);check(parts.length==2);
    var reader=new ScopedWire.Reader(Base64.getUrlDecoder().decode(parts[0]));
    reader.number();reader.text(64);reader.text(254);UUID sender=UUID.fromString(reader.text(36));
    return new Signed(encoded,verifier.verify(sender,encoded));
  }
  private static void authorize(ScopedPushService service,Signed grant){
    check(service.handle(grant.grant().endpoint(),new Protocol.Packet(5,++sequence,grant.encoded(),0)).status()==0);
  }
  private static int request(ScopedPushService service,UUID sender,int method,ScopedWire.Writer fields){
    return service.handle(sender,new Protocol.Packet(method,++sequence,fields.value(),0)).status();
  }
  private static int wake(ScopedPushService service,Signed grant,String app,String target,long document){
    return request(service,grant.grant().endpoint(),12,new ScopedWire.Writer().text(app).text(target).number(document));
  }
  public static void main(String[] args){
    try{
      check(args.length==4&&args[0].equals("--fixture")&&args[2].equals("--service"));
      Path root=Path.of(args[1]);String serviceUid=UUID.fromString(args[3]).toString();
      Map<String,List<PublicKey>> keys=ProviderGrantVerifier.readKeys(root.resolve("keys.properties"));
      var clock=new TestClock();var verifier=new ProviderGrantVerifier(()->keys,()->serviceUid,clock);
      Signed admin=read(root.resolve("admin.grant"),verifier);
      Signed aliceDevice=read(root.resolve("alice-device.grant"),verifier),bobDevice=read(root.resolve("bob-device.grant"),verifier);
      Signed aliceWake=read(root.resolve("alice-wake.grant"),verifier),bobWake=read(root.resolve("bob-wake.grant"),verifier);
      check(admin.grant().capability().equals("push-admin")&&admin.grant().role().equals("owner"));
      for(Signed device:List.of(aliceDevice,bobDevice))check(device.grant().app().equals("shared-editor")&&device.grant().capability().equals("push-device"));
      check(aliceWake.grant().capability().equals("push-wake")&&bobWake.grant().capability().equals("push-wake"));
      check(aliceWake.grant().endpoint().equals(aliceDevice.grant().endpoint())&&bobWake.grant().endpoint().equals(bobDevice.grant().endpoint()));
      check(!aliceWake.grant().role().equals("owner")&&!aliceWake.grant().role().equals("developer"));
      check(!bobWake.grant().role().equals("owner")&&!bobWake.grant().role().equals("developer"));
      check(aliceWake.grant().target().equals(bobDevice.grant().endpoint().toString())&&aliceWake.grant().targetAccount().equals(bobDevice.grant().account()));
      check(bobWake.grant().target().equals(aliceDevice.grant().endpoint().toString())&&bobWake.grant().targetAccount().equals(aliceDevice.grant().account()));
      check(aliceWake.grant().document()==bobWake.grant().document());
      List<String> sent=new ArrayList<>();
      try(var scoped=new ScopedPushService(":memory:",verifier,(app,provider,revision,secret)->address->sent.add(address))){
        authorize(scoped,admin);String operation=UUID.randomUUID().toString();
        check(request(scoped,admin.grant().endpoint(),6,new ScopedWire.Writer().text("shared-editor").text(operation).text("fcm").number(2))==0);
        check(request(scoped,admin.grant().endpoint(),7,new ScopedWire.Writer().text("shared-editor").text(operation).number(0).blob(new byte[]{'{','}'}))==0);
        check(request(scoped,admin.grant().endpoint(),8,new ScopedWire.Writer().text("shared-editor").text(operation))==0);
        authorize(scoped,aliceDevice);authorize(scoped,bobDevice);
        check(scoped.handleLegacy(aliceDevice.grant().endpoint(),new Protocol.Packet(1,++sequence,"interop-alice-device",0)).status()==0);
        check(scoped.handleLegacy(bobDevice.grant().endpoint(),new Protocol.Packet(1,++sequence,"interop-bob-device",0)).status()==0);
        authorize(scoped,aliceWake);authorize(scoped,bobWake);
        for(Signed grant:List.of(aliceWake,bobWake)){
          var value=grant.grant();
          check(wake(scoped,grant,"shared-editor",value.target(),value.document())==0);
          check(wake(scoped,grant,"other-app",value.target(),value.document())==1);
          check(wake(scoped,grant,"shared-editor",value.target(),value.document()+1)==1);
          check(wake(scoped,grant,"shared-editor",admin.grant().endpoint().toString(),value.document())==1);
          check(scoped.handleLegacy(value.endpoint(),new Protocol.Packet(2,++sequence,value.target(),0)).status()==1);
        }
        check(sent.equals(List.of("interop-bob-device","interop-alice-device")));
        check(scoped.handle(bobWake.grant().endpoint(),new Protocol.Packet(5,++sequence,aliceWake.encoded(),0)).status()==1);
        clock.now=clock.now.plusSeconds(601);
        check(wake(scoped,aliceWake,"shared-editor",aliceWake.grant().target(),aliceWake.grant().document())==1);
      }
      System.out.println("NATIVE_JAVA_EXACT_WAKE_PASS");
    }catch(Exception error){System.err.println("Native wake interoperability failed");System.exit(1);}
  }
}
