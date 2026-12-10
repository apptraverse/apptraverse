package io.apptraverse.push;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import java.io.ByteArrayOutputStream;
import java.io.PrintStream;
import java.net.Authenticator;
import java.net.CookieHandler;
import java.net.ProxySelector;
import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpHeaders;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.attribute.PosixFileAttributeView;
import java.security.KeyPair;
import java.security.KeyPairGenerator;
import java.security.Signature;
import java.security.interfaces.ECPrivateKey;
import java.security.interfaces.ECPublicKey;
import java.security.spec.ECGenParameterSpec;
import java.sql.DriverManager;
import java.time.Clock;
import java.time.Duration;
import java.time.Instant;
import java.time.ZoneId;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Base64;
import java.util.List;
import java.util.Map;
import java.util.Optional;
import java.util.Set;
import java.util.UUID;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.Executor;
import javax.net.ssl.SSLContext;
import javax.net.ssl.SSLParameters;
import javax.net.ssl.SSLSession;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;
import static org.junit.jupiter.api.Assertions.*;

class ScopedPushTest {
  @TempDir Path directory;
  static final UUID ADMIN=UUID.fromString("10000000-0000-4000-8000-000000000001");
  static final UUID DEVICE=UUID.fromString("20000000-0000-4000-8000-000000000002");
  static final String SERVICE="30000000-0000-4000-8000-000000000003";
  KeyPair issuer,otherIssuer;
  MutableClock clock;
  long request;
  @BeforeEach void setup()throws Exception {
    issuer=KeyPairGenerator.getInstance("Ed25519").generateKeyPair();
    otherIssuer=KeyPairGenerator.getInstance("Ed25519").generateKeyPair();
    clock=new MutableClock();
  }
  static final class MutableClock extends Clock {
    Instant value=Instant.ofEpochSecond(2000000000);
    public ZoneId getZone(){return ZoneId.of("UTC");}
    public Clock withZone(ZoneId zone){return this;}
    public Instant instant(){return value;}
  }
  ProviderGrantVerifier verifier() {
    return new ProviderGrantVerifier(()->Map.of("shared-editor",List.of(issuer.getPublic()),
        "other-app",List.of(otherIssuer.getPublic())),()->SERVICE,clock);
  }
  String grant(String app,UUID endpoint,String account,String capability,String role)throws Exception {
    return grant(app,endpoint,account,capability,role,SERVICE,clock.instant().getEpochSecond()+300,
        app.equals("shared-editor")?issuer:otherIssuer);
  }
  String grant(String app,UUID endpoint,String account,String capability,String role,
                String target,long expiry,KeyPair signer)throws Exception {
    byte[] payload=new ScopedWire.Writer().number(1).text(app).text(account).text(endpoint.toString())
        .text(target).text(capability).text(role).number(expiry).text(UUID.randomUUID().toString()).bytes();
    Signature signature=Signature.getInstance("Ed25519");signature.initSign(signer.getPrivate());signature.update(payload);
    var base64=Base64.getUrlEncoder().withoutPadding();
    return base64.encodeToString(payload)+"."+base64.encodeToString(signature.sign());
  }
  Protocol.Packet call(ScopedPushService service,UUID sender,int method,ScopedWire.Writer fields) {
    return service.handle(sender,new Protocol.Packet(method,++request,fields.value(),0));
  }
  void authorize(ScopedPushService service,UUID sender,String app,String account,String cap,String role)throws Exception {
    assertEquals(0,service.handle(sender,new Protocol.Packet(5,++request,grant(app,sender,account,cap,role),0)).status());
  }
  String provision(ScopedPushService service,String app,String provider,byte[] secret) {
    String operation=UUID.randomUUID().toString();
    assertEquals(0,call(service,ADMIN,6,new ScopedWire.Writer().text(app).text(operation).text(provider).number(secret.length)).status());
    for(int offset=0;offset<secret.length;offset+=1024)
      assertEquals(0,call(service,ADMIN,7,new ScopedWire.Writer().text(app).text(operation).number(offset)
          .blob(Arrays.copyOfRange(secret,offset,Math.min(secret.length,offset+1024)))).status());
    assertEquals(0,call(service,ADMIN,8,new ScopedWire.Writer().text(app).text(operation)).status());
    return operation;
  }
  static byte[] credentials(String marker){return ("{\"private_marker\":\""+marker+"\"}").getBytes(StandardCharsets.UTF_8);}
  String wakeGrant(UUID sender,String account,long document,UUID target,String targetAccount)throws Exception{
    byte[] payload=new ScopedWire.Writer().number(2).text("shared-editor").text(account).text(sender.toString())
      .text(SERVICE).text("push-wake").text("user").number(clock.instant().getEpochSecond()+300)
      .text(UUID.randomUUID().toString()).number(document).text(target.toString()).text(targetAccount).bytes();
    Signature signature=Signature.getInstance("Ed25519");signature.initSign(issuer.getPrivate());signature.update(payload);
    var base64=Base64.getUrlEncoder().withoutPadding();return base64.encodeToString(payload)+"."+base64.encodeToString(signature.sign());
  }
  @Test void ordinaryCollaboratorsWakeOnlySignedDocumentTargetAndCurrentDeviceOwner()throws Exception{
    UUID alice=UUID.fromString("40000000-0000-4000-8000-000000000004");
    List<String> sends=new ArrayList<>();
    try(var service=new ScopedPushService(directory.resolve("wake.db").toString(),verifier(),
        (app,provider,revision,data)->address->sends.add(address))){
      authorize(service,ADMIN,"shared-editor","owner@example.test","push-admin","owner");
      provision(service,"shared-editor","fcm",credentials("test-provider"));
      authorize(service,alice,"shared-editor","alice@example.test","push-device","user");
      assertEquals(0,service.handleLegacy(alice,new Protocol.Packet(1,++request,"alice-device",0)).status());
      authorize(service,DEVICE,"shared-editor","bob@example.test","push-device","user");
      assertEquals(0,service.handleLegacy(DEVICE,new Protocol.Packet(1,++request,"bob-device",0)).status());
      String aliceGrant=wakeGrant(alice,"alice@example.test",77,DEVICE,"bob@example.test");
      assertEquals(0,service.handle(alice,new Protocol.Packet(5,++request,aliceGrant,0)).status());
      assertEquals(0,call(service,alice,12,new ScopedWire.Writer().text("shared-editor").text(DEVICE.toString()).number(77)).status());
      assertEquals(1,call(service,alice,12,new ScopedWire.Writer().text("shared-editor").text(DEVICE.toString()).number(78)).status());
      assertEquals(1,call(service,alice,12,new ScopedWire.Writer().text("shared-editor").text(ADMIN.toString()).number(77)).status());
      assertEquals(1,call(service,alice,12,new ScopedWire.Writer().text("other-app").text(DEVICE.toString()).number(77)).status());
      assertEquals(1,service.handleLegacy(alice,new Protocol.Packet(2,++request,DEVICE.toString(),0)).status());
      assertEquals(1,service.handleLegacy(alice,new Protocol.Packet(1,++request,"cannot-register-with-wake",0)).status());
      assertEquals(1,call(service,alice,9,new ScopedWire.Writer().text("shared-editor").text("fcm")).status());
      assertEquals(1,call(service,alice,6,new ScopedWire.Writer().text("shared-editor").text(UUID.randomUUID().toString()).text("fcm").number(4)).status());
      assertThrows(IllegalArgumentException.class,()->verifier().verify(ADMIN,aliceGrant));
      String[] split=aliceGrant.split("\\.");byte[] tampered=Base64.getUrlDecoder().decode(split[0]);tampered[tampered.length-1]^=1;
      String forged=Base64.getUrlEncoder().withoutPadding().encodeToString(tampered)+"."+split[1];
      assertEquals(1,service.handle(alice,new Protocol.Packet(5,++request,forged,0)).status());
      String bobGrant=wakeGrant(DEVICE,"bob@example.test",77,alice,"alice@example.test");
      assertEquals(0,service.handle(DEVICE,new Protocol.Packet(5,++request,bobGrant,0)).status());
      assertEquals(0,call(service,DEVICE,12,new ScopedWire.Writer().text("shared-editor").text(alice.toString()).number(77)).status());
      // The recipient UID has subsequently signed into a different account.
      authorize(service,DEVICE,"shared-editor","different@example.test","push-device","user");
      assertEquals(0,service.handleLegacy(DEVICE,new Protocol.Packet(1,++request,"different-account-device",0)).status());
      assertEquals(1,call(service,alice,12,new ScopedWire.Writer().text("shared-editor").text(DEVICE.toString()).number(77)).status());
      clock.value=clock.value.plusSeconds(301);
      assertEquals(1,call(service,alice,12,new ScopedWire.Writer().text("shared-editor").text(DEVICE.toString()).number(77)).status());
    }
    assertEquals(List.of("bob-device","alice-device"),sends);
  }

  @Test void signedRolesAreBoundToAppEndpointServiceAndExpiry()throws Exception {
    var valid=verifier();
    assertEquals("owner@example.test",valid.verify(ADMIN,grant("shared-editor",ADMIN,"owner@example.test","push-admin","owner")).account());
    for(String rejected:List.of(
        grant("shared-editor",DEVICE,"owner@example.test","push-admin","owner"),
        grant("shared-editor",ADMIN,"owner@example.test","push-admin","developer"),
        grant("shared-editor",ADMIN,"owner@example.test","push-admin","owner",UUID.randomUUID().toString(),2000000300,issuer),
        grant("shared-editor",ADMIN,"owner@example.test","push-admin","owner",SERVICE,1999999999,issuer),
        grant("shared-editor",ADMIN,"owner@example.test","push-admin","owner",SERVICE,2000000300,otherIssuer),
        grant("other-app",ADMIN,"owner@example.test","push-admin","owner",SERVICE,2000000300,issuer)))
      assertThrows(IllegalArgumentException.class,()->valid.verify(ADMIN,rejected));
    assertThrows(IllegalArgumentException.class,()->valid.verify(ADMIN,"untrusted-role-claim"));
  }

  @Test void rotationRestartAndDelayedCommitConsumeLatestCredentialAndDeviceToken()throws Exception {
    String db=directory.resolve("scoped.db").toString();List<String> sends=new ArrayList<>();
    ProviderRegistry.Factory factory=(app,provider,revision,secret)->{
      String marker=JsonParser.parseString(new String(secret,StandardCharsets.UTF_8)).getAsJsonObject().get("private_marker").getAsString();
      return address->sends.add(app+"/"+marker+"/"+address);
    };
    String first;
    try(var service=new ScopedPushService(db,verifier(),factory)) {
      assertEquals(1,call(service,DEVICE,6,new ScopedWire.Writer().text("shared-editor").text(UUID.randomUUID().toString()).text("fcm").number(10)).status());
      authorize(service,DEVICE,"shared-editor","device@example.test","push-device","");
      assertEquals(1,call(service,DEVICE,6,new ScopedWire.Writer().text("shared-editor").text(UUID.randomUUID().toString()).text("fcm").number(10)).status());
      authorize(service,ADMIN,"shared-editor","owner@example.test","push-admin","owner");
      first=provision(service,"shared-editor","fcm",credentials("r1-secret"));
      assertEquals(0,service.handleLegacy(DEVICE,new Protocol.Packet(1,1,"device-token-old",0)).status());
      assertEquals(0,service.handleLegacy(DEVICE,new Protocol.Packet(1,2,"device-token-current",0)).status());
      assertEquals(1,service.handleLegacy(DEVICE,new Protocol.Packet(1,3,"ya29.oauth-access-token",0)).status());
      assertEquals(0,service.handleLegacy(ADMIN,new Protocol.Packet(2,4,DEVICE.toString(),0)).status());
      String second=provision(service,"shared-editor","fcm",credentials("r2-secret"));
      assertEquals(0,call(service,ADMIN,8,new ScopedWire.Writer().text("shared-editor").text(first)).status());
      assertEquals(0,call(service,ADMIN,12,new ScopedWire.Writer().text("shared-editor").text(DEVICE.toString())).status());
      var status=call(service,DEVICE,9,new ScopedWire.Writer().text("shared-editor").text("fcm"));
      assertEquals(0,status.status());assertTrue(status.value().contains(second));
      assertFalse(status.value().contains("r2-secret"));assertFalse(status.value().contains("private_marker"));
      assertEquals(1,call(service,DEVICE,12,new ScopedWire.Writer().text("other-app").text(DEVICE.toString())).status());
      clock.value=clock.value.plusSeconds(301);
      assertEquals(1,service.handleLegacy(ADMIN,new Protocol.Packet(2,5,DEVICE.toString(),0)).status());
    }
    try(var service=new ScopedPushService(db,verifier(),factory)) {
      assertTrue(service.hasScope(DEVICE));
      assertEquals(1,service.handleLegacy(DEVICE,new Protocol.Packet(1,9,"unauthorized-after-restart",0)).status());
      authorize(service,ADMIN,"shared-editor","owner@example.test","push-admin","owner");
      assertEquals(0,service.handleLegacy(ADMIN,new Protocol.Packet(2,6,DEVICE.toString(),0)).status());
    }
    assertEquals(List.of("shared-editor/r1-secret/device-token-current",
        "shared-editor/r2-secret/device-token-current","shared-editor/r2-secret/device-token-current"),sends);
  }

  @Test void interruptedCredentialUploadResumesAndRejectsDifferentRepeatedBytes()throws Exception {
    String db=directory.resolve("resumed.db").toString(),operation=UUID.randomUUID().toString();
    byte[] secret=credentials("resume-secret");
    ProviderRegistry.Factory factory=(app,provider,revision,bytes)->address->{};
    try(var service=new ScopedPushService(db,verifier(),factory)) {
      authorize(service,ADMIN,"shared-editor","owner@example.test","push-admin","owner");
      assertEquals(0,call(service,ADMIN,6,new ScopedWire.Writer().text("shared-editor").text(operation).text("fcm").number(secret.length)).status());
      assertEquals(0,call(service,ADMIN,7,new ScopedWire.Writer().text("shared-editor").text(operation).number(0).blob(Arrays.copyOf(secret,3))).status());
      assertEquals(1,call(service,ADMIN,8,new ScopedWire.Writer().text("shared-editor").text(operation)).status());
    }
    try(var service=new ScopedPushService(db,verifier(),factory)) {
      authorize(service,ADMIN,"shared-editor","owner@example.test","push-admin","owner");
      assertEquals(0,call(service,ADMIN,6,new ScopedWire.Writer().text("shared-editor").text(operation).text("fcm").number(secret.length)).status());
      assertEquals(1,call(service,ADMIN,7,new ScopedWire.Writer().text("shared-editor").text(operation).number(0).blob(new byte[]{0,0,0})).status());
      assertEquals(0,call(service,ADMIN,7,new ScopedWire.Writer().text("shared-editor").text(operation).number(0).blob(Arrays.copyOf(secret,3))).status());
      assertEquals(0,call(service,ADMIN,7,new ScopedWire.Writer().text("shared-editor").text(operation).number(3).blob(Arrays.copyOfRange(secret,3,secret.length))).status());
      assertEquals(0,call(service,ADMIN,8,new ScopedWire.Writer().text("shared-editor").text(operation)).status());
    }
  }

  @Test void appIsolationAndOwnerRemovalUseScopedRows()throws Exception {
    List<String> sends=new ArrayList<>();
    try(var scoped=new ScopedPushService(directory.resolve("isolation.db").toString(),verifier(),
        (app,provider,revision,data)->address->sends.add(app+"/"+address))) {
      for(String app:List.of("shared-editor","other-app")) {
        authorize(scoped,ADMIN,app,"owner@example.test","push-admin","owner");
        provision(scoped,app,"fcm",credentials("secret"));
        authorize(scoped,DEVICE,app,"device@example.test","push-device","");
        assertEquals(0,scoped.handleLegacy(DEVICE,new Protocol.Packet(1,1,app+"-token",0)).status());
      }
      authorize(scoped,ADMIN,"shared-editor","owner@example.test","push-admin","owner");
      assertEquals(0,scoped.handleLegacy(ADMIN,new Protocol.Packet(2,2,DEVICE.toString(),0)).status());
      assertEquals(List.of("shared-editor/shared-editor-token"),sends);
      authorize(scoped,DEVICE,"shared-editor","device@example.test","push-device","");
      assertEquals(0,call(scoped,DEVICE,11,new ScopedWire.Writer().text("shared-editor").text("fcm")).status());
      assertEquals(1,scoped.handleLegacy(ADMIN,new Protocol.Packet(2,3,DEVICE.toString(),0)).status());
    }
  }

  private static byte[] fixed(java.math.BigInteger number) {
    byte[] source=number.toByteArray(),result=new byte[32];
    System.arraycopy(source,Math.max(0,source.length-32),result,Math.max(0,32-source.length),Math.min(32,source.length));return result;
  }
  static JsonObject webCredentials()throws Exception {
    var generator=KeyPairGenerator.getInstance("EC");generator.initialize(new ECGenParameterSpec("secp256r1"));
    var pair=generator.generateKeyPair();var publicKey=(ECPublicKey)pair.getPublic();byte[] point=new byte[65];point[0]=4;
    System.arraycopy(fixed(publicKey.getW().getAffineX()),0,point,1,32);System.arraycopy(fixed(publicKey.getW().getAffineY()),0,point,33,32);
    var document=new JsonObject();var base64=Base64.getUrlEncoder().withoutPadding();
    document.addProperty("public_key",base64.encodeToString(point));
    document.addProperty("private_key",base64.encodeToString(fixed(((ECPrivateKey)pair.getPrivate()).getS())));
    document.addProperty("subject","mailto:push@example.test");return document;
  }
  @Test void realWebProviderSignsActualNotifyWithCommittedRotatedKey()throws Exception {
    var http=new RecordingHttp();String db=directory.resolve("provider.db").toString();
    JsonObject first=webCredentials(),second=webCredentials();
    try(var service=new ScopedPushService(db,verifier(),new ConfiguredProviders(http))) {
      authorize(service,ADMIN,"shared-editor","owner@example.test","push-admin","owner");
      provision(service,"shared-editor","web",first.toString().getBytes(StandardCharsets.UTF_8));
      authorize(service,DEVICE,"shared-editor","device@example.test","push-device","");
      assertEquals(0,service.handleLegacy(DEVICE,new Protocol.Packet(4,1,"https://updates.push.services.mozilla.com/wpush/v2/owned-endpoint",0)).status());
      assertEquals(0,service.handleLegacy(ADMIN,new Protocol.Packet(2,2,DEVICE.toString(),0)).status());
      assertTrue(http.sent.getLast().headers().firstValue("Authorization").orElseThrow().endsWith(", k="+first.get("public_key").getAsString()));
      provision(service,"shared-editor","web",second.toString().getBytes(StandardCharsets.UTF_8));
      assertEquals(0,service.handleLegacy(ADMIN,new Protocol.Packet(2,3,DEVICE.toString(),0)).status());
      assertTrue(http.sent.getLast().headers().firstValue("Authorization").orElseThrow().endsWith(", k="+second.get("public_key").getAsString()));
      var status=call(service,DEVICE,9,new ScopedWire.Writer().text("shared-editor").text("web"));
      assertTrue(status.value().contains(second.get("public_key").getAsString()));
      assertFalse(status.value().contains(second.get("private_key").getAsString()));
    }
    try(var service=new ScopedPushService(db,verifier(),new ConfiguredProviders(http))) {
      authorize(service,ADMIN,"shared-editor","owner@example.test","push-admin","owner");
      assertEquals(0,service.handleLegacy(ADMIN,new Protocol.Packet(2,4,DEVICE.toString(),0)).status());
      assertTrue(http.sent.getLast().headers().firstValue("Authorization").orElseThrow().endsWith(", k="+second.get("public_key").getAsString()));
    }
    assertEquals(3,http.sent.size());
  }

  @Test void vapidGenerationWritesOwnerOnlyFileAndNeverPrintsPrivateKey()throws Exception {
    Path file=directory.resolve("vapid.json");var output=new ByteArrayOutputStream();var errors=new ByteArrayOutputStream();
    assertEquals(0,VapidKeys.run(new String[]{"--output",file.toString(),"--subject","mailto:push@example.test"},new PrintStream(output),new PrintStream(errors)));
    JsonObject document=JsonParser.parseString(Files.readString(file)).getAsJsonObject();
    assertTrue(output.toString().contains(document.get("public_key").getAsString()));
    assertFalse(output.toString().contains(document.get("private_key").getAsString()));assertEquals("",errors.toString());
    if(Files.getFileStore(directory).supportsFileAttributeView(PosixFileAttributeView.class))
      assertEquals(java.nio.file.attribute.PosixFilePermissions.fromString("rw-------"),Files.getPosixFilePermissions(file));
    assertEquals(1,VapidKeys.run(new String[]{"--output",file.toString(),"--subject","mailto:push@example.test"},new PrintStream(output),new PrintStream(errors)));
    assertFalse(errors.toString().contains(document.get("private_key").getAsString()));
  }

  static final class RecordingHttp extends HttpClient {
    final List<HttpRequest> sent=new ArrayList<>();
    public Optional<CookieHandler> cookieHandler(){return Optional.empty();}
    public Optional<Duration> connectTimeout(){return Optional.empty();}
    public Redirect followRedirects(){return Redirect.NEVER;}
    public Optional<ProxySelector> proxy(){return Optional.empty();}
    public SSLContext sslContext(){try{return SSLContext.getDefault();}catch(Exception e){throw new RuntimeException(e);}}
    public SSLParameters sslParameters(){return new SSLParameters();}
    public Optional<Authenticator> authenticator(){return Optional.empty();}
    public Version version(){return Version.HTTP_2;}
    public Optional<Executor> executor(){return Optional.empty();}
    public <T> HttpResponse<T> send(HttpRequest request,HttpResponse.BodyHandler<T> handler) {
      sent.add(request);
      return new HttpResponse<T>() {
        public int statusCode(){return 201;}public HttpRequest request(){return request;}
        public Optional<HttpResponse<T>> previousResponse(){return Optional.empty();}
        public HttpHeaders headers(){return HttpHeaders.of(Map.of(),(a,b)->true);}
        public T body(){return null;}public Optional<SSLSession> sslSession(){return Optional.empty();}
        public URI uri(){return request.uri();}public HttpClient.Version version(){return Version.HTTP_2;}
      };
    }
    public <T> CompletableFuture<HttpResponse<T>> sendAsync(HttpRequest request,HttpResponse.BodyHandler<T> handler){return CompletableFuture.completedFuture(send(request,handler));}
    public <T> CompletableFuture<HttpResponse<T>> sendAsync(HttpRequest request,HttpResponse.BodyHandler<T> handler,HttpResponse.PushPromiseHandler<T> push){return sendAsync(request,handler);}
  }
}
