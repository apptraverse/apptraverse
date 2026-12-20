#!/usr/bin/env bash
set -euo pipefail

profile=$(mktemp -d "${TMPDIR:-/tmp}/calendar-tray-test.XXXXXXXX")
cleanup() {
  for process in "${calendar:-}" "${panel:-}" "${wm:-}"; do
    if [[ -n "$process" ]]; then
      kill -TERM "$process" 2>/dev/null || true
      wait "$process" 2>/dev/null || true
    fi
  done
  rm -rf -- "$profile"
}
trap cleanup EXIT
export XDG_DATA_HOME="$profile/data" XDG_STATE_HOME="$profile/state" GDK_BACKEND=x11
export APPTRAVERSE_CALENDAR_FIXTURE_ACTION_FILE="$profile/action"
export APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE="$profile/observation"
unset APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE
"$3" >"$profile/wm" 2>&1 & wm=$!
"$2" >"$profile/panel" 2>&1 & panel=$!
for ((attempt=0; attempt<100; ++attempt)); do
  if grep -qx ready "$profile/panel"; then break; fi
  sleep 0.05
done
grep -qx ready "$profile/panel"
"$1" >"$profile/log" 2>&1 & calendar=$!

observe() {
  local file="$profile/observation" attempt
  for ((attempt=0; attempt<150; ++attempt)); do
    if grep -qx "tray-available=$1" "$file" 2>/dev/null &&
       grep -qx "main-requested=$2" "$file" &&
       grep -qx "main-visible=$2" "$file" &&
       grep -qx "header-menu=$3" "$file"; then return 0; fi
    kill -0 "$calendar" 2>/dev/null || break
    sleep 0.05
  done
  cat "$profile/log" "$file" >&2
  return 1
}

observe true true false
printf hide-main >"$profile/action"
observe true false false
sleep 1.5
kill -0 "$wm"
observe true false false
kill -TERM "$panel"
wait "$panel" || true
panel=
observe false true true
kill -TERM "$calendar"
wait "$calendar"
calendar=
