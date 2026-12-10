package io.apptraverse.push;

import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.PreparedStatement;
import java.sql.ResultSet;
import java.sql.Statement;
import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;
import java.util.UUID;

/** Account-authorized per-app provisioning and owner device registrations. */
public final class ScopedPushService implements AutoCloseable {
  private static final int MAX_CREDENTIALS=64*1024;
  private final Connection db;
  private final ProviderRegistry registry;
  private final ProviderGrantVerifier authority;
  private final Map<UUID,ProviderGrantVerifier.Grant> grants=new HashMap<>();
  public ScopedPushService(String database,ProviderGrantVerifier authority,ProviderRegistry.Factory factory)throws Exception {
    this.authority=authority;
    db=DriverManager.getConnection("jdbc:sqlite:"+database);
    try(Statement schema=db.createStatement()) {
      schema.execute("PRAGMA secure_delete=ON");
      schema.execute("CREATE TABLE IF NOT EXISTS scoped_providers(app TEXT NOT NULL,provider TEXT NOT NULL,revision TEXT NOT NULL,credentials BLOB NOT NULL,PRIMARY KEY(app,provider))");
      schema.execute("CREATE TABLE IF NOT EXISTS scoped_uploads(app TEXT NOT NULL,id TEXT NOT NULL,owner TEXT NOT NULL,provider TEXT NOT NULL,total INTEGER NOT NULL,data BLOB NOT NULL,committed INTEGER NOT NULL DEFAULT 0,PRIMARY KEY(app,id))");
      schema.execute("CREATE TABLE IF NOT EXISTS scoped_devices(app TEXT NOT NULL,uid TEXT NOT NULL,account TEXT NOT NULL,provider TEXT NOT NULL,address TEXT NOT NULL,PRIMARY KEY(app,uid,provider))");
      schema.execute("CREATE TABLE IF NOT EXISTS scoped_bindings(uid TEXT PRIMARY KEY,app TEXT NOT NULL)");
    }
    registry=new ProviderRegistry(db,factory);
  }
  public synchronized Protocol.Packet handle(UUID sender,Protocol.Packet packet) {
    int status;
    try {
      if(packet.method()==5) {
        var verified=authority.verify(sender,packet.value());
        grants.entrySet().removeIf(entry->!authority.current(entry.getValue()));
        if(grants.size()>=4096&&!grants.containsKey(sender))throw new IllegalArgumentException("authorization capacity");
        try(PreparedStatement bind=db.prepareStatement("INSERT INTO scoped_bindings(uid,app) VALUES(?,?) ON CONFLICT(uid) DO UPDATE SET app=excluded.app")) {
          bind.setString(1,sender.toString());bind.setString(2,verified.app());bind.executeUpdate();
        }
        grants.put(sender,verified);status=0;
      } else {
        var fields=ScopedWire.Reader.value(packet.value());
        String app=ScopedWire.app(fields.text(64));
        var grant=grants.get(sender);
        if(grant==null||!authority.current(grant)||!grant.app().equals(app))
          throw new IllegalArgumentException("authorization required");
        if(packet.method()==9)return new Protocol.Packet(137,packet.request(),providerStatus(grant,fields),0);
        status=switch(packet.method()) {
          case 6 -> begin(sender,grant,fields);
          case 7 -> chunk(sender,grant,fields);
          case 8 -> commit(sender,grant,fields);
          case 10 -> register(sender,grant,fields);
          case 11 -> remove(sender,grant,fields);
          case 12 -> notify(sender,grant,fields);
          default -> throw new IllegalArgumentException("method");
        };
      }
    }catch(IllegalArgumentException e){status=1;}
    catch(Exception e){status=2;System.err.println("Scoped push operation failed: "+e.getClass().getSimpleName());}
    return new Protocol.Packet(packet.method()|128,packet.request(),"",status);
  }
  private String providerStatus(ProviderGrantVerifier.Grant grant,ScopedWire.Reader fields)throws Exception {
    if(grant.capability().equals("push-wake"))throw new IllegalArgumentException("Wake-only capability");
    String provider=ScopedWire.provider(fields.text(8));fields.done();
    try(PreparedStatement query=db.prepareStatement("SELECT revision,credentials FROM scoped_providers WHERE app=? AND provider=?")) {
      query.setString(1,grant.app());query.setString(2,provider);
      try(ResultSet row=query.executeQuery()) {
        if(!row.next())return "{\"configured\":false,\"provider\":\""+provider+"\"}";
        byte[] credentials=row.getBytes(2);
        try{return ConfiguredProviders.publicInformation(provider,row.getString(1),credentials);}
        finally{Arrays.fill(credentials,(byte)0);}
      }
    }
  }
  public synchronized boolean hasScope(UUID sender)throws Exception {
    if(grants.containsKey(sender))return true;
    try(PreparedStatement query=db.prepareStatement("SELECT 1 FROM scoped_bindings WHERE uid=?")) {
      query.setString(1,sender.toString());
      try(ResultSet row=query.executeQuery()){return row.next();}
    }
  }
  /** Reuse the frozen token/Notify methods after explicit scoped authorization. */
  public synchronized Protocol.Packet handleLegacy(UUID sender,Protocol.Packet packet) {
    int status;
    try {
      var grant=grants.get(sender);
      if(grant==null||!authority.current(grant))throw new IllegalArgumentException("authorization required");
      var fields=new ScopedWire.Writer();
      if(packet.method()==2)fields.text(packet.value());
      else fields.text(switch(packet.method()){case 1->"fcm";case 3->"apns";case 4->"web";default->throw new IllegalArgumentException("method");}).text(packet.value());
      var reader=new ScopedWire.Reader(fields.bytes());
      status=packet.method()==2?notify(sender,grant,reader):register(sender,grant,reader);
    }catch(IllegalArgumentException e){status=1;}
    catch(Exception e){status=2;System.err.println("Scoped push operation failed: "+e.getClass().getSimpleName());}
    return new Protocol.Packet(packet.method()|128,packet.request(),"",status);
  }
  private static void admin(ProviderGrantVerifier.Grant grant) {
    if(!grant.capability().equals("push-admin")||!grant.role().equals("owner"))
      throw new IllegalArgumentException("administrator required");
  }
  private static String id(ScopedWire.Reader fields) {
    String value=fields.text(36);UUID parsed=UUID.fromString(value);
    if(!parsed.toString().equals(value))throw new IllegalArgumentException("operation identity");return value;
  }
  private record Upload(String owner,String provider,long total,byte[] data,boolean committed) {}
  private Upload upload(String app,String id)throws Exception {
    try(PreparedStatement query=db.prepareStatement("SELECT owner,provider,total,data,committed FROM scoped_uploads WHERE app=? AND id=?")) {
      query.setString(1,app);query.setString(2,id);
      try(ResultSet row=query.executeQuery()) {
        if(!row.next())throw new IllegalArgumentException("upload unavailable");
        return new Upload(row.getString(1),row.getString(2),row.getLong(3),row.getBytes(4),row.getInt(5)!=0);
      }
    }
  }
  private int begin(UUID sender,ProviderGrantVerifier.Grant grant,ScopedWire.Reader fields)throws Exception {
    admin(grant);String operation=id(fields),provider=ScopedWire.provider(fields.text(8));
    long total=fields.number();fields.done();
    if(total<=0||total>MAX_CREDENTIALS)throw new IllegalArgumentException("credential size");
    try(PreparedStatement query=db.prepareStatement("SELECT owner,provider,total FROM scoped_uploads WHERE app=? AND id=?")) {
      query.setString(1,grant.app());query.setString(2,operation);
      try(ResultSet row=query.executeQuery()) {
        if(row.next()) {
          if(!row.getString(1).equals(sender.toString())||!row.getString(2).equals(provider)||row.getLong(3)!=total)
            throw new IllegalArgumentException("upload identity reused");
          return 0;
        }
      }
    }
    try(PreparedStatement insert=db.prepareStatement("INSERT INTO scoped_uploads(app,id,owner,provider,total,data) VALUES(?,?,?,?,?,?)")) {
      insert.setString(1,grant.app());insert.setString(2,operation);insert.setString(3,sender.toString());
      insert.setString(4,provider);insert.setLong(5,total);insert.setBytes(6,new byte[0]);insert.executeUpdate();
    }
    return 0;
  }
  private int chunk(UUID sender,ProviderGrantVerifier.Grant grant,ScopedWire.Reader fields)throws Exception {
    admin(grant);String operation=id(fields);long offset=fields.number();byte[] data=fields.blob(1024);fields.done();
    Upload current=upload(grant.app(),operation);
    try {
      if(!current.owner().equals(sender.toString())||offset<0||data.length==0||offset>current.total()||data.length>current.total()-offset)
        throw new IllegalArgumentException("credential chunk");
      if(current.committed())return 0;
      if(offset<current.data().length) {
        if(offset+data.length>current.data().length)throw new IllegalArgumentException("overlapping credential chunk");
        for(int i=0;i<data.length;i++)if(data[i]!=current.data()[(int)offset+i])
          throw new IllegalArgumentException("different repeated credential chunk");
        return 0;
      }
      if(offset!=current.data().length)throw new IllegalArgumentException("credential gap");
      byte[] combined=Arrays.copyOf(current.data(),current.data().length+data.length);
      try {
        System.arraycopy(data,0,combined,current.data().length,data.length);
        try(PreparedStatement update=db.prepareStatement("UPDATE scoped_uploads SET data=? WHERE app=? AND id=?")) {
          update.setBytes(1,combined);update.setString(2,grant.app());update.setString(3,operation);update.executeUpdate();
        }
      }finally{Arrays.fill(combined,(byte)0);}
      return 0;
    }finally{Arrays.fill(data,(byte)0);Arrays.fill(current.data(),(byte)0);}
  }
  private int commit(UUID sender,ProviderGrantVerifier.Grant grant,ScopedWire.Reader fields)throws Exception {
    admin(grant);String operation=id(fields);fields.done();Upload current=upload(grant.app(),operation);
    ProviderRegistry.Provider candidate=null;
    try {
      if(!current.owner().equals(sender.toString()))throw new IllegalArgumentException("upload owner");
      if(current.committed())return 0; // Delayed retries cannot roll back a newer rotation.
      if(current.data().length!=current.total())throw new IllegalArgumentException("incomplete credentials");
      candidate=registry.validate(grant.app(),current.provider(),operation,current.data());
      db.setAutoCommit(false);
      try {
        try(PreparedStatement update=db.prepareStatement("INSERT INTO scoped_providers(app,provider,revision,credentials) VALUES(?,?,?,?) ON CONFLICT(app,provider) DO UPDATE SET revision=excluded.revision,credentials=excluded.credentials")) {
          update.setString(1,grant.app());update.setString(2,current.provider());update.setString(3,operation);
          update.setBytes(4,current.data());update.executeUpdate();
        }
        try(PreparedStatement finish=db.prepareStatement("UPDATE scoped_uploads SET committed=1,data=? WHERE app=? AND id=?")) {
          finish.setBytes(1,new byte[0]);finish.setString(2,grant.app());finish.setString(3,operation);finish.executeUpdate();
        }
        db.commit();
      }catch(Exception e){db.rollback();throw e;}
      finally{db.setAutoCommit(true);}
      ProviderRegistry.Provider activated=candidate;candidate=null;
      registry.activate(grant.app(),current.provider(),operation,activated);
      return 0;
    }finally {
      Arrays.fill(current.data(),(byte)0);
      if(candidate!=null)candidate.close();
    }
  }
  private static void device(ProviderGrantVerifier.Grant grant) {
    if(!grant.capability().equals("push-device")&&!grant.capability().equals("push-admin"))
      throw new IllegalArgumentException("device owner required");
  }
  private int register(UUID sender,ProviderGrantVerifier.Grant grant,ScopedWire.Reader fields)throws Exception {
    device(grant);String provider=ScopedWire.provider(fields.text(8)),address=fields.text(2048);fields.done();
    if(address.isBlank())throw new IllegalArgumentException("empty device address");
    if(provider.equals("fcm")&&(address.startsWith("ya29.")||address.startsWith("Bearer ")))
      throw new IllegalArgumentException("FCM device registration token required");
    if(provider.equals("apns"))ApplePush.Address.parse(address);
    if(provider.equals("web")&&!WebPushSender.validEndpoint(address))throw new IllegalArgumentException("Web Push endpoint");
    try(PreparedStatement configured=db.prepareStatement("SELECT 1 FROM scoped_providers WHERE app=? AND provider=?")) {
      configured.setString(1,grant.app());configured.setString(2,provider);
      try(ResultSet row=configured.executeQuery()){if(!row.next())throw new IllegalArgumentException("provider not configured");}
    }
    try(PreparedStatement update=db.prepareStatement("INSERT INTO scoped_devices(app,uid,account,provider,address) VALUES(?,?,?,?,?) ON CONFLICT(app,uid,provider) DO UPDATE SET account=excluded.account,address=excluded.address")) {
      update.setString(1,grant.app());update.setString(2,sender.toString());update.setString(3,grant.account());
      update.setString(4,provider);update.setString(5,address);update.executeUpdate();
    }
    return 0;
  }
  private int remove(UUID sender,ProviderGrantVerifier.Grant grant,ScopedWire.Reader fields)throws Exception {
    device(grant);String provider=ScopedWire.provider(fields.text(8));fields.done();
    try(PreparedStatement erase=db.prepareStatement("DELETE FROM scoped_devices WHERE app=? AND uid=? AND account=? AND provider=?")) {
      erase.setString(1,grant.app());erase.setString(2,sender.toString());erase.setString(3,grant.account());
      erase.setString(4,provider);erase.executeUpdate();
    }
    return 0;
  }
  private int notify(UUID sender,ProviderGrantVerifier.Grant grant,ScopedWire.Reader fields)throws Exception {
    String target=UUID.fromString(fields.text(36)).toString();
    boolean wake=grant.capability().equals("push-wake");
    if(wake){
      long document=fields.number();
      if(document!=grant.document()||!target.equals(grant.target()))
        throw new IllegalArgumentException("wake target scope");
    }
    fields.done();
    boolean privileged=grant.capability().equals("push-admin")||grant.capability().equals("push-notify");
    boolean owner=grant.capability().equals("push-device");
    if(!privileged&&!owner&&!wake)throw new IllegalArgumentException("notify permission");
    boolean found=false,failed=false;
    try(PreparedStatement query=db.prepareStatement("SELECT provider,address,account FROM scoped_devices WHERE app=? AND uid=?")) {
      query.setString(1,grant.app());query.setString(2,target);
      try(ResultSet row=query.executeQuery()) {
        while(row.next()) {
          if(wake&&!row.getString(3).equals(grant.targetAccount()))continue;
          if(!wake&&!privileged&&!row.getString(3).equals(grant.account()))continue;
          found=true;
          try{registry.send(grant.app(),row.getString(1),row.getString(2));}
          catch(Exception e){failed=true;System.err.println("Scoped push delivery failed: "+e.getClass().getSimpleName());}
        }
      }
    }
    return !found?1:failed?2:0;
  }
  @Override public synchronized void close()throws Exception {
    try{registry.close();}finally{db.close();grants.clear();}
  }
}
