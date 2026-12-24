# UDP Rendezvous acceptance

The test runs a real Æther SDK broker and two SDK peers, each with a fresh
profile. It uses isolated REG/WORK for registration and signaling. Probe
streams allow only the hole-punched UDP route. The test requires all 20 echo
replies and 20 UDP sends on each side, with zero cloud payload sends. In
`dual`, both socket pairs must be connected before the first probe.

## Build

Use a separate Linux checkout of the C++ SDK at
`8862baf73190086aeb7078350a37783a74283e63`, GCC 13, CMake 3.25+ and Ninja.
The local compatibility patch initializes all telemetry snapshot fields and
removes invalid C++20 constexpr qualifiers on circular-buffer methods. The
probe adapts the SDK's Apache-2.0 `examples/peer_rendezvous` example.

From this directory, with `SDK` and `UNITY` pointing to absolute checkout paths:

```bash
git -C "$SDK" apply "$PWD/sdk-gcc13.patch"
cmake -G Ninja -S . -B isolated -DCMAKE_BUILD_TYPE=Debug \
  -DSDK_SOURCE="$SDK" -DUDP_PROBE_UNITY_SOURCE="$UNITY"
cmake --build isolated --target rendezvous-sdk-wire socket-rx rendezvous-sdk-peer-test
ctest --test-dir isolated -R '^rendezvous_udp$' --output-on-failure
```

Unity revision `54f864cf6027a50f4cc5424616e9e01e1bb729da` is used for the
seven focused SDK tests. The generator selects their existing bodies and
relaxes the suite gate for the unrelated LAN and direct-IP build features.
For the live test alone, omit the Unity option and build the first two targets.

## Live test

Use a disposable Linux test environment with Python 3, iproute2, nftables,
and permissions to create network and mount namespaces. Provide an isolated
REG/WORK deployment on one reachable IPv4 address with TCP ports 39100 and
39200. The test root must permit registration of fresh clients. The fixture
uses a child of the standard anonymous UID and a dedicated verification key.

```bash
export APPTRAVERSE_RENDEZVOUS_ROOT_UID='<isolated-parent-uid>'
export APPTRAVERSE_RENDEZVOUS_REGISTRATION_IPV4='<isolated-registration-ipv4>'
export APPTRAVERSE_RENDEZVOUS_TRUST_PUBLIC_KEY='<64 hexadecimal digits>'
bash both-remap-tracked.sh
```

The test creates a private bridge, two routers and two client namespaces.
The TCP relay connects the isolated network to REG/WORK. The UDP broker
listens at `10.77.240.1:46131`. Peer-directed traffic uses separate source
port pools on the two routers, 20000–20099 and 21000–21099. Each router
admits a known peer IP from any source port after outbound traffic, tracking
the local socket and translated external port. The test uses real Linux
conntrack and NAT rules scoped to its own namespaces.

The script reports the temporary evidence directory. WAN and client-interface
captures record UDP metadata and a payload fingerprint. The probe's
`recvfrom` observer records successful reads. The comparison normalizes
destination ports to the local socket when matching fingerprints. Inspect
the WAN captures for actual external ports.

## Observed results

The 45-second deadline applies to connection setup. The following results
describe the isolated test network and its firewall rules.

| NAT and inbound filtering | Standard | Dual |
| --- | --- | --- |
| Both preserve ports, exact remote tuple | 20/20 | 20/20 |
| One remaps, preserving side requires exact remote port | Timeout | Timeout |
| One remaps, preserving side admits known peer IP | 20/20 | 20/20 |
| Both remap, both admit known peer IP and track translated ports | 20/20 | 20/20 |

With exact tuple filtering, the mixed test delivered zero peer datagrams
to either socket. With both ports remapped and IP-based filtering, the
standard test saw broker ports 48025 and 49706. The peer exchanges used
the remapped port 20029 in one direction and the broker port 49706 in the
other. The dual test verified both connected pairs. All successful runs
recorded zero cloud payload sends. A preliminary run that tracked only
pre-translation ports timed out in both modes because the filter dropped
replies to the translated ports.
