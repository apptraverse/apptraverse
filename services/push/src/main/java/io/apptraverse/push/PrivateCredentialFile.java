package io.apptraverse.push;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;
import java.nio.file.attribute.AclEntry;
import java.nio.file.attribute.AclEntryPermission;
import java.nio.file.attribute.AclEntryType;
import java.nio.file.attribute.AclFileAttributeView;
import java.nio.file.attribute.PosixFileAttributeView;
import java.nio.file.attribute.PosixFilePermissions;
import java.util.EnumSet;
import java.util.List;

/** Creates a new owner-only secret file; never replaces an existing key. */
public final class PrivateCredentialFile {
  private PrivateCredentialFile(){}
  public static void write(Path file,String value)throws Exception {
    file=file.toAbsolutePath();
    if(file.getParent()==null||!Files.isDirectory(file.getParent()))
      throw new IllegalArgumentException("Credential directory unavailable");
    boolean posix=Files.getFileStore(file.getParent()).supportsFileAttributeView(PosixFileAttributeView.class);
    if(posix)Files.createFile(file,PosixFilePermissions.asFileAttribute(PosixFilePermissions.fromString("rw-------")));
    else {
      Files.createFile(file);
      AclFileAttributeView acl=Files.getFileAttributeView(file,AclFileAttributeView.class);
      if(acl==null){Files.delete(file);throw new IllegalArgumentException("Private file permissions unavailable");}
      var owner=Files.getOwner(file);
      acl.setAcl(List.of(AclEntry.newBuilder().setType(AclEntryType.ALLOW).setPrincipal(owner)
          .setPermissions(EnumSet.allOf(AclEntryPermission.class)).build()));
    }
    try{Files.writeString(file,value,StandardCharsets.UTF_8,StandardOpenOption.WRITE,StandardOpenOption.TRUNCATE_EXISTING);}
    catch(Exception e){Files.deleteIfExists(file);throw e;}
  }
}
