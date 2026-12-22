#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 2 ]]; then
  echo "Usage: bash $0 RUNSC BOOK_ORDERS_CLOUD_PROBE" >&2
  exit 2
fi
runsc=$(realpath "$1")
probe=$(realpath "$2")
evidence=$(mktemp -d /tmp/book-orders-alternating.XXXXXX)
mkdir -p "$evidence/state"/{coord,manager,employee}
rootfs="$evidence/rootfs"
mkdir -p "$rootfs"/{dev,etc,proc,qa,sys,tmp}
cp "$probe" "$rootfs/probe"
cp -L --parents /usr/bin/uname /etc/resolv.conf /etc/hosts "$rootfs"
while IFS= read -r library; do
  cp -L --parents "$library" "$rootfs"
done < <(ldd "$probe" /usr/bin/uname |
  awk '$3 ~ /^\// {print $3} $1 ~ /^\// && $2 ~ /^\(/ {print $1}' | sort -u)
echo "Evidence: $evidence"

cleanup() {
  local pid
  for pid in $(jobs -pr); do kill "$pid" 2>/dev/null || true; done
}
trap cleanup EXIT

sandbox() {
  local network=$1
  shift
  timeout 160 "$runsc" --rootless --ignore-cgroups --network="$network" do \
    --cwd / --force-overlay=false --root "$rootfs" --volume "$evidence/state:/qa" "$@"
}

client() {
  local network=$1 stage=$2 profile=$3
  sandbox "$network" /probe "$stage" /qa/coord "/qa/$profile" \
    >"$evidence/$stage.log" 2>&1
}

sandbox none /usr/bin/uname -r | tee "$evidence/kernel.log"
grep -q gvisor "$evidence/kernel.log"

client host manager manager &
manager_pid=$!
client host employee employee &
employee_pid=$!
wait "$manager_pid"
wait "$employee_pid"

client none manager-offline manager
client none employee-offline employee

client host manager-reconnect manager &
manager_pid=$!
for ((i = 0; i < 1200; ++i)); do
  [[ -f "$evidence/state/coord/manager-reconnected" ]] && break
  kill -0 "$manager_pid" 2>/dev/null || break
  sleep 0.1
done
test -f "$evidence/state/coord/manager-reconnected"
client host employee-reconnect employee
wait "$manager_pid"

cat "$evidence/"{manager-offline,employee-offline,manager-reconnect,employee-reconnect}.log
