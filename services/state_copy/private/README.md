# Private Æther registration for State Copy

Use a dedicated registrar and relay with separate test credentials and
resource namespace. Obtain the private registrar address, TCP port, its
root signing public key and a registration parent UID provisioned for anonymous
registration in that deployment. The SDK registration request takes the
parent UID as input. The UID alone does not select the deployment or prove its
anonymous policy. Use a firewall or network namespace that permits only
private test registrar and relay endpoints at runtime. Start with fresh SDK
profiles, because persisted registration and connection objects take
precedence on restart.

For an isolated loopback registrar, build with the standard managed SDK and
pass `--loopback PORT ROOT_PUBLIC_KEY_HEX` before each network command.
Use a clean checkout of the pinned SDK. On Windows the managed build applies
the ConnectEx/IOCP patch for the compatible pin. The private fixture uses
Hydrogen by default. Pass `SODIUM` after the trial directory when starting it
for a Windows client using the standard Sodium profile.

~~~sh
parent=$(cat "$trial/parent.uid")
key=$(cat "$trial/root-public.hex")
"$bin" --loopback 19010 "$key" identity "$trial/probe" "$parent"
python3 services/state_copy/tests/acceptance.py "$bin" \
  --private-parent "$parent" --profile-root "$trial/matrix" \
  --loopback-port 19010 --root-key-file "$trial/root-public.hex"
~~~

For a dedicated private registrar at a non-loopback address, the SDK pin is
4163a08ebf8a841bbb4f1f21319143e792b1399a. In an owned checkout
at that commit, apply sdk-private-registration.patch and copy aether_config.h.in
to a private config. Fill in the absolute base header path, registration
endpoint and the public test signing key for the build's signature suite.
The template uses loopback TCP port 19010. The patch selects exactly one
registrar and uses its trust key. Keep private keys on the registrar.
The patch is independent of AppTraverse's standard SDK build.

~~~sh
repo=$(pwd)
sdk=/absolute/path/to/owned-test-sdk
config=/absolute/path/to/private-aether-config.h
git -C "$sdk" apply "$repo/services/state_copy/private/sdk-private-registration.patch"
cmake -S "$repo" -B build-state-copy-private -DCMAKE_BUILD_TYPE=Debug \
  -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF \
  -DAPPTRAVERSE_BUILD_LINUX_GUI=OFF \
  -DAPPTRAVERSE_BUILD_AETHER_LINK=ON -DAPPTRAVERSE_BUILD_STATE_COPY=ON \
  -DAPPTRAVERSE_AETHER_USE_WORKSPACE_SOURCE=ON \
  -DAPPTRAVERSE_AETHER_CLIENT_SOURCE="$sdk" \
  -DAPPTRAVERSE_AETHER_USER_CONFIG="$config"
cmake --build build-state-copy-private --config Debug --target apptraverse_state_copy
~~~

First run identity on an empty profile with the private registration parent
and check that the resulting UID persists when repeated with that profile.
Confirm it is a distinct child identity. Then run the live acceptance matrix
with its own new profile root. Check the test deployment policy if registration
is refused or if its relay disallows sibling communication.

For a coordinator-provided test root hosted by an existing Æther deployment,
use that deployment's approved SDK configuration and the supplied parent UID.
The same two identity invocations are the non-administrative anonymous
registration probe. They create a disposable child identity without changing
registrar configuration or global resources.

The supplied config and patch configure the client side of the isolated
environment. Live acceptance requires a real Æther registrar and relay.

## Local registrar and relay fixture

`StateCopyPrivateCloud.java` starts real Æther REG and WORK nodes under an
isolated PostgreSQL instance. It generates fresh signing material in memory
and provisions a random test parent under the server's ANONYMOUS UID. It writes
only that parent UID and the Hydrogen root public key for the Linux client.

Build `:admin-shell:installDist` in an owned checkout of
[Æther server](https://github.com/aethernetio/aether/tree/76669e97f04ec29bac31b880cf81d53425be718f)
at the linked revision with Java 25 and its sibling `aether-messenger` build.
Use a Linux build or normalize path separators in the Gradle protocol
generator's source scan when building from Windows. The fixture does not need
the optional Java client composite. Compile it into a temporary directory with
`javac -cp "$admin_libs/*" -d "$fixture_classes" StateCopyPrivateCloud.java`,
where `admin_libs` points to `admin-shell/build/install/admin-shell/lib`.

Before launching PostgreSQL or the fixture, create a loopback-only namespace.
On Linux with user namespaces enabled, set the following in the launch shell.

~~~sh
trial=$(mktemp -d)
export STATE_COPY_OUTER_NETNS=$(readlink /proc/self/ns/net)
export trial admin_libs fixture_classes
unshare --user --map-current-user --keep-caps --net -- bash
test "$(readlink /proc/self/ns/net)" != "$STATE_COPY_OUTER_NETNS" || exit 1
test "$(ip -o link show | wc -l)" -eq 1 || exit 1
ip link set lo up
ip addr add 8.8.8.8/32 dev lo
test -z "$(ip route show default)" || exit 1
~~~

The alias is local to this namespace and satisfies the server's advertised
peer-address rule. REG and WORK accept clients on loopback ports 19010 and
19020. In that namespace start a fresh PostgreSQL data directory with username
`statecopy` on loopback port 15432. Loopback trust authentication is sufficient
inside this dedicated namespace. Then launch the fixture with a fresh
`trial` directory.

~~~sh
umask 077
mkdir -p "$trial/home" "$trial/socket"
initdb -D "$trial/pg" --username=statecopy --auth=trust --encoding=UTF8
pg_ctl -D "$trial/pg" -l "$trial/postgres.log" \
  -o "-h 127.0.0.1 -p 15432 -k $trial/socket" -w start
java --enable-native-access=ALL-UNNAMED \
  --add-opens=java.base/java.lang=ALL-UNNAMED \
  --add-opens=java.base/java.nio=ALL-UNNAMED \
  --add-opens=java.base/sun.nio.ch=ALL-UNNAMED \
  --add-opens=java.base/jdk.internal.misc=ALL-UNNAMED \
  --add-exports=java.base/jdk.internal.misc=ALL-UNNAMED \
  "-Duser.home=$trial/home" -Dio.netty.tryReflectionSetAccessible=true \
  -cp "$fixture_classes:$admin_libs/*" io.aether.admin.StateCopyPrivateCloud "$trial"
~~~

The fixture waits for REG to discover WORK SID 21 before reporting readiness.
After the fixture reports readiness, use the loopback commands above with
`root-public.hex` and run the registration probe and acceptance in the same
namespace with `parent.uid`. Cache or build dependencies before entering the
namespace. Keep the REG and WORK process running for the test, then stop it
and its PostgreSQL instance.
