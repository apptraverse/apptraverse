// SPDX-License-Identifier: Apache-2.0
package io.aether.admin;

import groovy.lang.Closure;
import io.aether.StandardUUIDs;
import io.aether.api.CryptoUtils;
import io.aether.api.common.CryptoLib;
import io.aether.api.common.KeySignPrivate;
import io.aether.api.common.ServerType;
import io.aether.cloud.server.ServerCloudConfBuilder;
import io.aether.crypto.CryptoProviderFactory;
import io.aether.crypto.PairAsymKeysSigned;
import io.aether.crypto.SignedKey;
import io.aether.utils.HexUtils;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.UUID;

public final class StateCopyPrivateCloud {
    private static final String PEER_ALIAS = "8.8.8.8";

    // The caller assigns PEER_ALIAS only to loopback in a fresh network namespace.
    private static Closure<ServerCloudConfBuilder> server(AdminShell admin, boolean registrar) {
        return new Closure<ServerCloudConfBuilder>(null) {
            public Object doCall() {
                var config = (ServerCloudConfBuilder)getDelegate();
                config.id(registrar ? 10 : 21);
                config.dbUri("postgresql://statecopy:local-only@127.0.0.1:15432/statecopy");
                config.gate("tcp://127.0.0.1:" + (registrar ? 19010 : 19020));
                config.p2pGate("tcp://" + PEER_ALIAS + ":" + (registrar ? 19011 : 19021));
                if (!registrar) config.server("tcp://" + PEER_ALIAS + ":19011");
                for (var suite : CryptoLib.values()) {
                    var provider = CryptoProviderFactory.getProvider(suite.name());
                    var root = admin.rootSigners.get(suite);
                    var asymmetric = provider.createAsymmetricKeys();
                    var signed = new PairAsymKeysSigned(
                        new SignedKey(asymmetric.getPublicKey(), root), asymmetric.getPrivateKey());
                    config.regKeys.add(CryptoUtils.of(signed));
                    config.globalAsymKeys.add(CryptoUtils.of(signed));
                    var signing = provider.createSignKeys();
                    config.serverSigningKeys.add(CryptoUtils.of(
                        new SignedKey(signing.getPublicKey(), root)));
                    config.serverSigningPrivateKeys.add(
                        (KeySignPrivate)CryptoUtils.of(signing.getPrivateKey()));
                }
                var sodium = CryptoProviderFactory.getProvider("SODIUM");
                var peer = sodium.createAsymmetricKeys();
                config.peerKeys = CryptoUtils.of(new PairAsymKeysSigned(
                    new SignedKey(peer.getPublicKey(), sodium.createSignKeys().toSigner()),
                    peer.getPrivateKey()));
                return null;
            }
        };
    }

    private static void requireLoopbackNamespace() throws Exception {
        var outer = System.getenv("STATE_COPY_OUTER_NETNS");
        var namespace = Files.readSymbolicLink(Path.of("/proc/self/ns/net")).toString();
        var interfaces = NetworkInterface.networkInterfaces().toList();
        var alias = NetworkInterface.getByInetAddress(InetAddress.getByName(PEER_ALIAS));
        if (outer == null || outer.equals(namespace) || interfaces.size() != 1 ||
                !interfaces.getFirst().isLoopback() || alias == null || !alias.isLoopback()) {
            throw new IllegalStateException("Run this fixture in a fresh loopback-only namespace");
        }
    }

    public static void main(String[] args) throws Exception {
        requireLoopbackNamespace();
        var clientSuite = args.length > 1 ? CryptoLib.valueOf(args[1]) : CryptoLib.HYDROGEN;
        var admin = new AdminShell();
        Runtime.getRuntime().addShutdownHook(new Thread(() -> admin.destroy(true).waitSuccessful(10_000)));
        for (var suite : CryptoLib.values()) {
            var root = CryptoProviderFactory.getProvider(suite.name()).createSignKeys();
            admin.rootSigners.put(suite, root.toSigner());
            if (suite == clientSuite) {
                Files.writeString(Path.of(args[0], "root-public.hex"),
                    HexUtils.toHexString(root.getPublicKey().getData()));
            }
        }
        var ops = admin.consoleApi;
        ops.startRegServer(server(admin, true));
        ops.startWorkServer(server(admin, false));
        for (var node : admin.localCloudServers) {
            if (!node.startFuture().waitSuccessful(20_000)) {
                throw new IllegalStateException("Private Æther node did not start");
            }
        }
        var parent = UUID.randomUUID();
        ops.createClient(StandardUUIDs.ANONYMOUS_UID.toString(), StandardUUIDs.ROOT_UID.toString());
        ops.createClient(parent.toString(), StandardUUIDs.ANONYMOUS_UID.toString());
        var registrar = admin.localCloudServers.getFirst().getLocalService();
        if (!registrar.clientsByUid.getFuture(parent).waitSuccessful(15_000)) {
            throw new IllegalStateException("Private anonymous test root was not provisioned");
        }
        // Registration assigns only workers already visible to the registrar.
        var deadline = System.nanoTime() + java.util.concurrent.TimeUnit.SECONDS.toNanos(30);
        while (true) {
            var worker = registrar.serversBySID.getNow(21);
            if (worker != null && worker.getType() == ServerType.WORK) break;
            if (System.nanoTime() >= deadline) {
                throw new IllegalStateException("Registrar did not discover WORK SID 21");
            }
            Thread.sleep(100);
        }
        Files.writeString(Path.of(args[0], "parent.uid"), parent.toString());
        System.out.println("STATE_COPY_PRIVATE_CLOUD_READY");
        Thread.currentThread().join();
    }
}
