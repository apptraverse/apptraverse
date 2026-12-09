package io.apptraverse.push;

import java.security.*;
import java.security.interfaces.*;
import java.security.spec.ECGenParameterSpec;
import java.util.Base64;
import java.nio.file.Path;
import java.io.PrintStream;
import com.google.gson.JsonObject;

/** Emits only the public key; private key material goes to a new owner-only file. */
public final class VapidKeys {
  public static void main(String[] args) {
    int status=run(args,System.out,System.err);if(status!=0)System.exit(status);
  }
  public static int run(String[] args,PrintStream output,PrintStream errors) {
    if(args.length!=4||!args[0].equals("--output")||!args[2].equals("--subject")||
        !args[3].matches("mailto:[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+")) {
      errors.println("Usage: push-vapid-keys --output PRIVATE_FILE --subject mailto:CONTACT");return 2;
    }
    try {
    KeyPairGenerator generator=KeyPairGenerator.getInstance("EC");
    generator.initialize(new ECGenParameterSpec("secp256r1"));
    KeyPair pair=generator.generateKeyPair();
    ECPublicKey publicKey=(ECPublicKey)pair.getPublic();
    ECPrivateKey privateKey=(ECPrivateKey)pair.getPrivate();
    byte[] raw=new byte[65];raw[0]=4;
    System.arraycopy(fixed(publicKey.getW().getAffineX()),0,raw,1,32);
    System.arraycopy(fixed(publicKey.getW().getAffineY()),0,raw,33,32);
    var b64=Base64.getUrlEncoder().withoutPadding();
    String publicValue=b64.encodeToString(raw);
    JsonObject document=new JsonObject();document.addProperty("public_key",publicValue);
    document.addProperty("private_key",b64.encodeToString(fixed(privateKey.getS())));
    document.addProperty("subject",args[3]);
    PrivateCredentialFile.write(Path.of(args[1]),document.toString());
    output.println("PUSH_VAPID_PUBLIC="+publicValue);
    return 0;
    }catch(Exception e){errors.println("VAPID generation failed");return 1;}
  }
  private static byte[] fixed(java.math.BigInteger value) {
    byte[] input=value.toByteArray(),output=new byte[32];
    System.arraycopy(input,Math.max(0,input.length-32),output,Math.max(0,32-input.length),Math.min(32,input.length));
    return output;
  }
}
