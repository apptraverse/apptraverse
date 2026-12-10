package io.apptraverse.push;
import java.nio.channels.FileChannel;
import java.nio.channels.FileLock;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;
/** One native endpoint identity and writable provider/device store per process. */
final class ServiceStateLock implements AutoCloseable {
  private final FileChannel channel;
  private final FileLock lock;
  private ServiceStateLock(FileChannel channel,FileLock lock){this.channel=channel;this.lock=lock;}
  static ServiceStateLock acquire(Path directory){
    FileChannel channel=null;
    try{
      channel=FileChannel.open(directory.resolve("push-service.lock"),StandardOpenOption.CREATE,StandardOpenOption.WRITE);
      FileLock lock=channel.tryLock();
      if(lock!=null)return new ServiceStateLock(channel,lock);
    }catch(Exception ignored){}
    if(channel!=null)try{channel.close();}catch(Exception ignored){}
    return null;
  }
  @Override public void close()throws Exception{try{lock.close();}finally{channel.close();}}
}
