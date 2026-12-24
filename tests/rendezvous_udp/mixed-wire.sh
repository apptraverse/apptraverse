#!/usr/bin/env bash
set -euo pipefail
workspace=$1
cli="$workspace/isolated/rendezvous-sdk-wire"
[[ -x "$cli" ]]
run=$run_dir
mkdir "$run"
echo "UDP_EVIDENCE $run"
mkdir "$run/broker"
broker=
passive=
cleanup() {
  [[ -z $passive ]] || { kill -TERM "$passive" 2>/dev/null || true; wait "$passive" || true; }
  [[ -z $broker ]] || { kill -TERM "$broker" 2>/dev/null || true; wait "$broker" || true; }
}
trap cleanup EXIT
wait_field() {
  local file=$1 pattern=$2 pid=$3 value=
  for ((j=0; j<90; j++)); do
    if [[ -f $file ]]; then
      value=$(sed -n "$pattern" "$file")
      if [[ -n $value ]]; then printf '%s\n' "$value"; return; fi
    fi
    kill -0 "$pid" || return 1
    sleep 1
  done
  return 1
}
(cd "$run/broker"; exec "$cli" serve 46131 0) >"$run/broker.log" 2>&1 &
broker=$!
rv=$(wait_field "$run/broker.log" 's/^RENDEZVOUS_READY uid=\([^ ]*\).*$/\1/p' "$broker")
status=0
for mode in standard dual; do
  echo "TRIAL $mode"
  mkdir "$run/$mode-a" "$run/$mode-b"
  (cd "$run/$mode-b"; exec ip netns exec peer2 env LD_PRELOAD="$workspace/isolated/socket-rx.so" "$cli" peer "$rv" 10.77.240.1 46131 "$mode" - 180) >"$run/$mode-b.log" 2>&1 &
  passive=$!
  peer=$(wait_field "$run/$mode-b.log" 's/^PEER_READY uid=\([^ ]*\).*$/\1/p' "$passive")
  result=0
  (cd "$run/$mode-a"; ip netns exec peer1 env LD_PRELOAD="$workspace/isolated/socket-rx.so" "$cli" peer "$rv" 10.77.240.1 46131 "$mode" "$peer" 45) >"$run/$mode-a.log" 2>&1 || result=$?
  grep -v ^SOCKET_RX "$run/$mode-a.log"
  echo "MODE_EXIT $mode $result"
  if [[ $result != 0 ]]; then status=$result; fi
  kill -TERM "$passive"
  wait "$passive" || status=$?
  passive=
  grep -v ^SOCKET_RX "$run/$mode-b.log"
  if ! grep -Eq "^PUNCH_OK mode=$mode replies=20 cloud_before=0 cloud_after=0 hole=20 " "$run/$mode-a.log" ||
     ! grep -Eq '^ECHO_RESULT .*cloud=0 hole=20$' "$run/$mode-b.log"; then
    status=1
  fi

done
kill -TERM "$broker"
wait "$broker"
broker=
cat "$run/broker.log"
exit "$status"
