package io.apptraverse.push;
import java.nio.file.Path;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;
import static org.junit.jupiter.api.Assertions.*;
final class ServiceStateLockTest {
  @TempDir Path directory;
  @Test void rejectsSecondWriterAndReleasesForRestart()throws Exception{
    var first=ServiceStateLock.acquire(directory);assertNotNull(first);
    assertNull(ServiceStateLock.acquire(directory));first.close();
    try(var restart=ServiceStateLock.acquire(directory)){assertNotNull(restart);}
  }
}
