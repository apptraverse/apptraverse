package io.apptraverse.push;

import java.sql.Connection;
import java.sql.PreparedStatement;
import java.sql.ResultSet;
import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;

/** Live provider consumers are replaced by committed per-app credentials. */
public final class ProviderRegistry implements AutoCloseable {
  public interface Provider extends AutoCloseable {
    void send(String address)throws Exception;
    @Override default void close()throws Exception{}
  }
  @FunctionalInterface public interface Factory {
    Provider create(String app,String provider,String revision,byte[] credentials)throws Exception;
  }
  private record Active(String revision,Provider provider) {}
  private final Connection db;
  private final Factory factory;
  private final Map<String,Active> active=new HashMap<>();
  public ProviderRegistry(Connection db,Factory factory){this.db=db;this.factory=factory;}
  private static String key(String app,String provider){return app+"/"+provider;}
  public Provider validate(String app,String provider,String revision,byte[] credentials)throws Exception {
    return factory.create(app,provider,revision,credentials);
  }
  public void activate(String app,String provider,String revision,Provider candidate)throws Exception {
    Active old=active.put(key(app,provider),new Active(revision,candidate));
    if(old!=null)old.provider().close();
  }
  public void send(String app,String provider,String address)throws Exception {
    String revision;byte[] credentials;
    try(PreparedStatement query=db.prepareStatement("SELECT revision,credentials FROM scoped_providers WHERE app=? AND provider=?")) {
      query.setString(1,app);query.setString(2,provider);
      try(ResultSet row=query.executeQuery()) {
        if(!row.next())throw new IllegalArgumentException("Provider not configured");
        revision=row.getString(1);credentials=row.getBytes(2);
      }
    }
    try {
      Active current=active.get(key(app,provider));
      if(current==null||!current.revision().equals(revision)) {
        Provider loaded=factory.create(app,provider,revision,credentials);
        activate(app,provider,revision,loaded);current=active.get(key(app,provider));
      }
      current.provider().send(address);
    }finally{Arrays.fill(credentials,(byte)0);}
  }
  @Override public void close()throws Exception {
    Exception failure=null;
    for(Active provider:active.values())try{provider.provider().close();}catch(Exception e){failure=e;}
    active.clear();if(failure!=null)throw failure;
  }
}
