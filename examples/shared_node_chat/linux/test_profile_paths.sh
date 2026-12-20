#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0

if [[ $# != 1 || ! -x "$1" ]]; then
  printf 'Usage: bash %s /path/to/shared_node_chat\n' "$0" >&2
  exit 2
fi
for prerequisite in xvfb-run xauth flock timeout unshare; do
  if ! command -v "$prerequisite" >/dev/null; then
    printf 'Linux chat profile test requires %s\n' "$prerequisite"
    exit 77
  fi
done
if ! unshare -Urn true 2>/dev/null; then
  printf 'Linux chat profile test requires an isolated network namespace\n'
  exit 77
fi

product=$(realpath -- "$1")
scratch=$(mktemp -td shared-chat-s0-profile.XXXXXXXX)
trap 'rm -r -- "$scratch"' EXIT
export HOME="$scratch/home" XDG_DATA_HOME="$scratch/data"
export XDG_CONFIG_HOME="$scratch/config" XDG_CACHE_HOME="$scratch/cache"
export GDK_BACKEND=x11 LC_ALL=C.UTF-8
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$scratch/launch"
cd "$scratch/launch"

xdg_chat="$XDG_DATA_HOME/AppTraverse/SharedNodeChat"
previous_profiles=("$PWD/shared-chat-state" "$xdg_chat/host" "$xdg_chat/client")
for previous in "${previous_profiles[@]}"; do
  mkdir -p "$previous/local" "$previous/transport/sdk"
  printf 'experimental USER %s\n' "$previous" >"$previous/user.bin"
  printf 'experimental LOCAL %s\n' "$previous" >"$previous/local/user.bin"
  printf 'synthetic identity %s\n' "$previous" >"$previous/transport/sdk/identity"
done

snapshot_previous_profiles() {
  find "${previous_profiles[@]}" -print0 | sort -z
  find "${previous_profiles[@]}" -type f -print0 | sort -z | xargs -0 sha256sum
}
snapshot_previous_profiles >"$scratch/previous-before"

unshare -Urn xvfb-run -a bash -s -- "$product" "$xdg_chat/s0" "$scratch/explicit" <<'SH'
set -euo pipefail
product=$1
s0=$2
explicit=$3

check_profile() (
  expected=$1
  shift
  mkdir -p "$expected"
  exec 9>"$expected/.host.lock"
  flock -n 9
  status=0
  output=$(timeout 15s "$product" "$@" 2>&1) || status=$?
  if [[ "$status" != 1 || "$output" != *"could not lock profile '$expected'"* ]]; then
    printf 'Expected the launcher to select %s (exit 1), got %s\n%s\n' \
      "$expected" "$status" "$output" >&2
    exit 1
  fi
  printf 'PASS selected %s\n' "$expected"
)

check_profile "$s0/host" --host --load-only
check_profile "$s0/client" --client --load-only
check_profile "$explicit" --profile "$explicit" --host --load-only
SH

snapshot_previous_profiles >"$scratch/previous-after"
cmp "$scratch/previous-before" "$scratch/previous-after"
printf 'PASS previous working-directory and XDG profiles retained their files and contents\n'
