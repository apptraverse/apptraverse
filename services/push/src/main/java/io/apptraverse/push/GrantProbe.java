package io.apptraverse.push;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.UUID;

/** Cross-language test ingress: grant bytes are read only from a private file. */
public final class GrantProbe {
  public static void main(String[] args) {
    try {
      if(args.length!=10||!args[0].equals("--keys-file")||!args[2].equals("--grant-file")||
          !args[4].equals("--sender")||!args[6].equals("--service")||!args[8].equals("--app"))
        throw new IllegalArgumentException("usage");
      var verifier=new ProviderGrantVerifier(()->ProviderGrantVerifier.readKeys(Path.of(args[1])),()->args[7]);
      var grant=verifier.verify(UUID.fromString(args[5]),Files.readString(Path.of(args[3])).strip());
      if(!grant.app().equals(args[9]))throw new IllegalArgumentException("application");
      System.out.println("NATIVE_JAVA_GRANT_PASS");
    }catch(Exception e){System.err.println("Grant verification failed");System.exit(1);}
  }
}
