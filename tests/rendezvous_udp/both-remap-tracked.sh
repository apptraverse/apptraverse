#!/usr/bin/env bash
set -euo pipefail
workspace=$(cd "$(dirname "$0")" && pwd)
: "${APPTRAVERSE_RENDEZVOUS_ROOT_UID:?Set the isolated test root UID}"
: "${APPTRAVERSE_RENDEZVOUS_REGISTRATION_IPV4:?Set the isolated registration IPv4}"
: "${APPTRAVERSE_RENDEZVOUS_TRUST_PUBLIC_KEY:?Set the isolated verification key}"
export APPTRAVERSE_RENDEZVOUS_REGISTRATION_PORT=39100
if [[ ${1:-} != inner ]]; then
  lab=$(mktemp -d /tmp/rendezvous-nat.XXXXXXXX)
  echo "UDP_NAT_LAB $lab"
  [[ -x "$workspace/isolated/rendezvous-sdk-wire" && -f "$workspace/isolated/socket-rx.so" ]]
  python3 "$workspace/udp-tcp-relay.py" host "$lab" "$APPTRAVERSE_RENDEZVOUS_REGISTRATION_IPV4" >"$lab/relay-host.log" 2>&1 &
  host_relay=$!
  trap 'kill "$host_relay" 2>/dev/null || true; wait "$host_relay" || true' EXIT
  unshare --mount --net --propagation private bash "$0" inner "$lab"
  exit
fi
lab=$2
mount -t tmpfs tmpfs /run
mkdir -p /run/netns
ip link set lo up
ip addr add "$APPTRAVERSE_RENDEZVOUS_REGISTRATION_IPV4/32" dev lo
ip link add vrv type bridge
ip addr add 10.77.240.1/24 dev vrv
ip link set vrv up
if [[ -x "$workspace/nft-tool/usr/sbin/nft" ]]; then
  export LD_LIBRARY_PATH="$workspace/nft-tool/usr/lib/x86_64-linux-gnu"
  nft="$workspace/nft-tool/usr/sbin/nft"
else
  nft=$(command -v nft)
fi
for n in 1 2; do
  r=router$n
  c=peer$n
  lan="10.77.$n"
  wan="10.77.240.$((n+1))"
  ip netns add "$r"
  ip netns add "$c"
  ip link add "labout$n" type veth peer name wan
  ip link set wan netns "$r"
  ip link set "labout$n" master vrv
  ip link set "labout$n" up
  ip link add lan type veth peer name eth0
  ip link set lan netns "$r"
  ip link set eth0 netns "$c"
  ip -n "$r" addr add "$wan/24" dev wan
  ip -n "$r" addr add "$lan.1/24" dev lan
  for iface in lo wan lan; do ip -n "$r" link set "$iface" up; done
  ip -n "$r" route add default via 10.77.240.1
  ip -n "$c" addr add "$lan.2/24" dev eth0
  ip -n "$c" link set lo up
  ip -n "$c" link set eth0 up
  ip -n "$c" route add default via "$lan.1"
  ip netns exec "$r" sysctl -q -w net.ipv4.ip_forward=1
  other="10.77.240.$((4-n))"
  # Learn the peer IP before SNAT and remember the translated port after SNAT.
  setup='
    set outgoing_udp {
        type ipv4_addr . inet_service;
        flags dynamic,timeout;
        timeout 180s;
    }
    set translated_udp {
        type ipv4_addr . inet_service;
        flags dynamic,timeout;
        timeout 180s;
    }
    chain track_external {
        type filter hook postrouting priority 110; policy accept;
        oifname "wan" ip protocol udp add @translated_udp { ip daddr . udp sport timeout 180s } counter
    }
    chain map_in {
        type nat hook prerouting priority dstnat; policy accept;
        iifname "wan" ip saddr '"$other"' ip protocol udp ip saddr . udp dport @outgoing_udp counter dnat to '"$lan.2"'
    }
    chain raw_input {
        type filter hook prerouting priority raw; policy accept;
        iifname "wan" ip protocol udp ip saddr . udp dport @outgoing_udp accept
        iifname "wan" ip protocol udp ip saddr . udp dport @translated_udp counter accept
        iifname "wan" ip protocol udp counter drop
    }'
  outgoing='iifname "lan" oifname "wan" ip protocol udp add @outgoing_udp { ip daddr . udp sport timeout 180s } counter accept'
  # Broker traffic keeps the ordinary mapping. Each peer uses a different range.
  low=$((19000+n*1000))
  remap="oifname wan ip daddr $other ip protocol udp counter snat to $wan:$low-$((low+99))"
  ip netns exec "$r" "$nft" -f - <<NFT
table ip rendezvous_lab {
    $setup
    chain input {
        type filter hook input priority filter; policy accept;
        iifname "wan" ip saddr 10.77.240.$((4-n)) ip protocol udp counter
    }
    chain forward {
        iifname "wan" ip saddr 10.77.240.$((4-n)) ip protocol udp counter
        type filter hook forward priority filter; policy drop;
        $outgoing
        iifname "wan" oifname "lan" ip protocol udp ct state established,related counter accept
        iifname "wan" oifname "lan" ip protocol udp ct status dnat counter accept
        iifname "lan" oifname "wan" ip protocol tcp counter accept
        iifname "wan" oifname "lan" ip protocol tcp ct state established,related counter accept
    }
    chain post {
        type nat hook postrouting priority srcnat;
        $remap
        oifname "wan" counter masquerade
    }
}
NFT
  echo "UDP_NAT_TOPOLOGY peer=$lan.2 gateway=$lan.1 mapped_via=$wan"
done
python3 "$workspace/udp-tcp-relay.py" lab "$lab" "$APPTRAVERSE_RENDEZVOUS_REGISTRATION_IPV4" >"$lab/relay-lab.log" 2>&1 &
lab_relay=$!
trap 'kill "$lab_relay" 2>/dev/null || true; wait "$lab_relay" || true' EXIT
sleep 1
pids=()
for n in 1 2; do
  ip netns exec "router$n" python3 "$workspace/socket-capture.py" wan >"$lab/wan$n.log" &
  pids+=("$!")
  ip netns exec "peer$n" python3 "$workspace/socket-capture.py" eth0 >"$lab/peer$n.log" &
  pids+=("$!")
done
sleep 1
rc=0
export run_dir="$lab/clients"
bash "$workspace/mixed-wire.sh" "$workspace" || rc=$?
kill -TERM "${pids[@]}"
for pid in "${pids[@]}"; do wait "$pid"; done
for n in 1 2; do
  echo "ROUTER $n"
  ip netns exec "router$n" "$nft" list table ip rendezvous_lab | grep -E "chain |counter packets"
  for side in wan peer; do
    echo "CAPTURE $side$n"
    awk '{a[$1 " " $2]+=$5} END {for(i in a)print i,a[i]}' "$lab/$side$n.log"
  done
done
python3 "$workspace/both-remap-compare.py" "$lab" "$run_dir"
exit "$rc"
