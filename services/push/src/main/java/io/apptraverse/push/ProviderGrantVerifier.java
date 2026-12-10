package io.apptraverse.push;

import java.nio.file.Files;
import java.nio.file.Path;
import java.security.KeyFactory;
import java.security.PublicKey;
import java.security.Signature;
import java.security.spec.X509EncodedKeySpec;
import java.time.Clock;
import java.util.Base64;
import java.util.List;
import java.util.Map;
import java.util.Properties;
import java.util.UUID;
import java.util.function.Supplier;

/** Trust comes exclusively from server-configured per-app authority keys. */
public final class ProviderGrantVerifier {
  public record Grant(String app,String account,UUID endpoint,String service,
                      String capability,String role,long expires,String nonce,
                      long document,String target,String targetAccount) {}
  private final Supplier<Map<String,List<PublicKey>>> keys;
  private final Supplier<String> service;
  private final Clock clock;
  public ProviderGrantVerifier(Supplier<Map<String,List<PublicKey>>> keys,Supplier<String> service) {
    this(keys,service,Clock.systemUTC());
  }
  ProviderGrantVerifier(Supplier<Map<String,List<PublicKey>>> keys,Supplier<String> service,Clock clock) {
    this.keys=keys;this.service=service;this.clock=clock;
  }
  public static Map<String,List<PublicKey>> readKeys(Path path) {
    try {
      if(path==null)return Map.of();
      Properties values=new Properties();
      try(var input=Files.newInputStream(path)){values.load(input);}
      var result=new java.util.HashMap<String,List<PublicKey>>();
      for(String name:values.stringPropertyNames()) {
        ScopedWire.app(name);
        var parsed=new java.util.ArrayList<PublicKey>();
        for(String value:values.getProperty(name).split(","))
          parsed.add(KeyFactory.getInstance("Ed25519").generatePublic(
              new X509EncodedKeySpec(Base64.getUrlDecoder().decode(value.trim()))));
        if(parsed.isEmpty())throw new IllegalArgumentException("authority key");
        result.put(name,List.copyOf(parsed));
      }
      return Map.copyOf(result);
    }catch(Exception e){throw new IllegalArgumentException("Authority configuration unavailable");}
  }
  public Grant verify(UUID sender,String value) {
    try {
      if(value.length()>2048)throw new IllegalArgumentException("grant size");
      String[] parts=value.split("\\.",-1);
      if(parts.length!=2)throw new IllegalArgumentException("grant");
      byte[] payload=Base64.getUrlDecoder().decode(parts[0]);
      byte[] signed=Base64.getUrlDecoder().decode(parts[1]);
      var fields=new ScopedWire.Reader(payload);
      long version=fields.number();
      if(version!=1&&version!=2)throw new IllegalArgumentException("grant version");
      String app=ScopedWire.app(fields.text(64)),account=fields.text(254);
      UUID endpoint=UUID.fromString(fields.text(36));
      String destination=fields.text(36),capability=fields.text(32),role=fields.text(16);
      long expires=fields.number();String nonce=fields.text(64);
      long document=0;String target="",targetAccount="";
      if(version==2){
        document=fields.number();String requested=fields.text(36);
        target=UUID.fromString(requested).toString();targetAccount=fields.text(254);
        if(!target.equals(requested)||document<=0||document>0xffffffffL||
            !app.equals("shared-editor")||!capability.equals("push-wake")||
            targetAccount.equals("test")||!targetAccount.matches("[^\\s@]+@[^\\s@]+"))
          throw new IllegalArgumentException("wake scope");
      }
      fields.done();
      long now=clock.instant().getEpochSecond();
      if(!endpoint.equals(sender)||!destination.equals(service.get())||
          expires<now||expires>now+600||nonce.isBlank()||account.equals("test")||
          !account.matches("[^\\s@]+@[^\\s@]+")||
          !(version==2&&capability.equals("push-wake")||version==1&&(
            capability.equals("push-admin")&&role.equals("owner")||
            capability.equals("push-notify")&&(role.equals("owner")||role.equals("developer"))||
            capability.equals("push-device"))))throw new IllegalArgumentException("grant scope");
      boolean valid=false;
      for(PublicKey key:keys.get().getOrDefault(app,List.of())) {
        Signature verifier=Signature.getInstance("Ed25519");
        verifier.initVerify(key);verifier.update(payload);
        if(verifier.verify(signed)){valid=true;break;}
      }
      if(!valid)throw new IllegalArgumentException("grant signature");
      return new Grant(app,account,endpoint,destination,capability,role,expires,nonce,document,target,targetAccount);
    }catch(Exception e){throw new IllegalArgumentException("Authorization rejected");}
  }
  public boolean current(Grant grant){return grant.expires()>=clock.instant().getEpochSecond();}
}
