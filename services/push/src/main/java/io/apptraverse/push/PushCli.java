package io.apptraverse.push;

import io.aether.cloud.client.AetherCloudClient;
import io.aether.cloud.client.ClientStateInFile;
import java.net.URI;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.List;
import java.util.UUID;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ThreadLocalRandom;
import java.util.concurrent.TimeUnit;

/** Operator probe for the frozen, UID-authorized Push service API. */
public final class PushCli {
  public static void main(String[] args) {
    if (args.length == 1 && args[0].equals("--help")) {
      usage();
      return;
    }
    int exit;
    try {
      exit = run(args);
    } catch (IllegalArgumentException e) {
      usage();
      exit = 2;
    } catch (Exception e) {
      System.err.println("Push CLI failed: " + e.getClass().getSimpleName());
      exit = 3;
    }
    System.exit(exit);
  }

  private static void usage() {
    System.err.println("Usage: push-cli PROFILE <uid | register SERVICE_UID | notify SERVICE_UID DEVICE_UID>");
    System.err.println("Set AETHER_PARENT_UID and AETHER_REGISTRATION_URI explicitly. Register reads the FCM token from stdin.");
  }

  private static int run(String[] args) throws Exception {
    if (args.length < 2) throw new IllegalArgumentException();
    int method = switch (args[1]) {
      case "uid" -> 0;
      case "register" -> 1;
      case "notify" -> 2;
      default -> throw new IllegalArgumentException();
    };
    if (args.length != method + 2) throw new IllegalArgumentException();
    UUID destination = method == 0 ? null : uid(args[2]);
    UUID parent = uid(System.getenv("AETHER_PARENT_UID"));
    String registrar = System.getenv("AETHER_REGISTRATION_URI");
    if (registrar == null) throw new IllegalArgumentException();
    URI uri = URI.create(registrar);
    if (!"tcp".equals(uri.getScheme()) || uri.getHost() == null || uri.getPort() <= 0
        || uri.getUserInfo() != null) throw new IllegalArgumentException();

    String value = switch (method) {
      case 1 -> readToken();
      case 2 -> uid(args[3]).toString();
      default -> "";
    };
    long request = ThreadLocalRandom.current().nextLong();
    byte[] frame = method == 0 ? null : Protocol.encode(new Protocol.Packet(method, request, value, 0));
    Path profile = Path.of(args[0]);
    Files.createDirectories(profile);
    try (var lock = ServiceStateLock.acquire(profile)) {
      if (lock == null) throw new IllegalStateException("Profile unavailable");
      var state = new ClientStateInFile(parent, List.of(uri), profile.resolve("cli-identity.bin").toFile());
      var client = new AetherCloudClient(state, "apptraverse-push-cli");
      try {
        var started = new CompletableFuture<Void>();
        client.startFuture.to(() -> started.complete(null));
        client.connect();
        started.get(120, TimeUnit.SECONDS);
        state.saveState();
        System.out.println("PUSH_CLIENT_UID=" + client.getUid());
        if (method == 0) return 0;

        var response = new CompletableFuture<Integer>();
        var reader = new Protocol.Reader();
        var node = client.getMessageNode(destination);
        node.bufferIn.add(bytes -> {
          try {
            reader.feed(bytes, packet -> {
              if (packet.method() == (method | 128) && packet.request() == request)
                response.complete(packet.status());
            });
          } catch (IllegalArgumentException e) {
            response.completeExceptionally(e);
          }
        });
        node.send(frame);
        int status = response.get(60, TimeUnit.SECONDS);
        System.out.println("PUSH_STATUS=" + status);
        return switch (status) {
          case 0 -> 0;
          case 1 -> 4;
          default -> 5;
        };
      } finally {
        client.destroy(true);
        if (frame != null) Arrays.fill(frame, (byte) 0);
      }
    }
  }

  private static String readToken() throws Exception {
    // Allow CR/LF from redirected files while bounding input before decoding.
    byte[] bytes = System.in.readNBytes(2051);
    try {
      if (bytes.length > 2050) throw new IllegalArgumentException();
      String token = StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(bytes)).toString().stripTrailing();
      if (token.isBlank()) throw new IllegalArgumentException();
      return token;
    } finally {
      Arrays.fill(bytes, (byte) 0);
    }
  }

  private static UUID uid(String text) {
    if (text == null) throw new IllegalArgumentException();
    UUID uid = UUID.fromString(text);
    if (!uid.toString().equalsIgnoreCase(text) || (uid.getMostSignificantBits() == 0
        && uid.getLeastSignificantBits() == 0)) throw new IllegalArgumentException();
    return uid;
  }
}
