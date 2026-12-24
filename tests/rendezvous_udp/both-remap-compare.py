"""Match ingress captures to successful socket reads without storing payloads."""

from collections import Counter
from pathlib import Path
import re
import sys


def capture(path):
    counts = Counter()
    for line in path.read_text().splitlines():
        src, dst, size, tag, count = line.split()
        counts[src, dst.split(":")[1], size, tag] += int(count)
    return counts


def socket_reads(path):
    counts = Counter()
    for line in path.read_text().splitlines():
        match = re.fullmatch(r"SOCKET_RX (\S+) local_port=(\d+) bytes=(\d+) tag=(\w+)", line)
        if match:
            counts[match.groups()] += 1
    return counts


def compare(lab, run, mode, client, role):
    print("CLIENT", mode, client)
    wan = capture(lab / f"wan{client}.log")
    lan = capture(lab / f"peer{client}.log")
    received = socket_reads(run / f"{mode}-{role}.log")
    # A translated WAN destination can differ from the local socket port.
    local = {(src, size, tag): port for src, port, size, tag in lan}
    mapped = Counter()
    for (src, port, size, tag), count in wan.items():
        mapped[src, local.get((src, size, tag), port), size, tag] += count

    broker_ip = "10.77.240.1:"
    peer_ip = f"10.77.240.{4-client}:"
    ports = {k[1] for k in received if k[0].startswith(broker_ip)}
    for kind, ip in [("broker", broker_ip), ("peer", peer_ip)]:
        keys = {
            k for k in mapped.keys() | lan.keys() | received.keys()
            if k[0].startswith(ip) and k[1] in ports
        }
        print(kind, "WAN", sum(mapped[k] for k in keys),
              "LAN", sum(lan[k] for k in keys),
              "recvfrom", sum(received[k] for k in keys),
              "matched_all", sum(min(mapped[k], lan[k], received[k]) for k in keys))
        for src, port in sorted({k[:2] for k in keys}):
            matching = [k for k in keys if k[:2] == (src, port)]
            print(" ", src, "->", port, "WAN/LAN/socket",
                  *(sum(c[k] for k in matching) for c in (mapped, lan, received)))

    # Each peer must actually send from its forced range, distinct from
    # the source ports observed by the broker.
    low = 21000 if client == 1 else 20000
    remapped = any(
        src.startswith(peer_ip) and low <= int(src.split(":")[1]) < low + 100
        and port in ports and count > 0
        for (src, port, _, _), count in mapped.items()
    )
    if not remapped:
        raise SystemExit(f"{mode} client {client} lacks peer port translation evidence")


if __name__ == "__main__":
    lab, run = map(Path, sys.argv[1:3])
    for mode in ("standard", "dual"):
        for client, role in [(1, "a"), (2, "b")]:
            compare(lab, run, mode, client, role)
