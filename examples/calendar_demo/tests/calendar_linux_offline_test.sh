#!/usr/bin/env bash
set -euo pipefail

fixture=$1
profile=$(mktemp -d "${TMPDIR:-/tmp}/calendar-offline-test.XXXXXXXX")
pid=
cleanup() {
  if [[ -n "$pid" ]]; then
    kill -TERM "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
  fi
  rm -rf -- "$profile"
}
trap cleanup EXIT

export XDG_DATA_HOME="$profile/data"
export XDG_STATE_HOME="$profile/state"
export APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE="$profile/offline"
export APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE="$profile/observation"
export APPTRAVERSE_CALENDAR_FIXTURE_ACTION_FILE="$profile/action"
unset APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE
export GDK_BACKEND=x11

start_calendar() {
  : >"$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE"
  "$fixture" >"$profile/calendar.log" 2>&1 &
  pid=$!
}

stop_calendar() {
  kill -TERM "$pid"
  wait "$pid"
  pid=
}

await_calendar() {
  local status=$1 attempt
  for ((attempt=0; attempt<160; ++attempt)); do
    if grep -q "^$status" "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE" &&
       grep -qx 'rows=24' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE" &&
       grep -q '^clock=..' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE" &&
       grep -qx 'widget-scrollbars-disabled=true' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE" &&
       grep -qx 'widget-scrollbars=false' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE" &&
       grep -qx 'widget-text-fits=true' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE"; then
      return 0
    fi
    if ! kill -0 "$pid" 2>/dev/null; then break; fi
    sleep 0.1
  done
  printf 'Did not observe %s and 24 mounted rows\n' "$status" >&2
  cat "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE" "$profile/calendar.log" >&2
  return 1
}

start_calendar
await_calendar 'status=Google Calendar connected'
observation=$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE
await_dropdown_names() {
  local language=$1 theme=$2 horizon=$3 events=$4 title=$5 attempt
  for ((attempt=0; attempt<80; ++attempt)); do
    if grep -Fqx "header-title=$title" "$observation" &&
       grep -Fqx "dropdown-name-108=$language" "$observation" &&
       grep -Fqx "dropdown-name-109=$theme" "$observation" &&
       grep -Fqx "dropdown-name-110=$horizon" "$observation" &&
       grep -Fqx "dropdown-name-111=$events" "$observation"; then
      return 0
    fi
    sleep 0.05
  done
  printf 'Calendar dropdown accessible names did not match the active language\n' >&2
  cat "$observation" >&2
  return 1
}

await_dropdown_names Language Theme Horizon Events 'Google Calendar'
printf language-ru >"$APPTRAVERSE_CALENDAR_FIXTURE_ACTION_FILE"
await_dropdown_names Язык Тема Период События 'Календарь Google'
printf language-en >"$APPTRAVERSE_CALENDAR_FIXTURE_ACTION_FILE"
await_dropdown_names Language Theme Horizon Events 'Google Calendar'

if grep -qx 'tray-available=false' "$observation"; then
  grep -qx 'header-menu=true' "$observation"
  printf hide-main >"$APPTRAVERSE_CALENDAR_FIXTURE_ACTION_FILE"
  for visible in false true; do
    for ((attempt=0; attempt<80; ++attempt)); do
      if grep -qx "main-requested=$visible" "$observation" &&
         grep -qx "main-visible=$visible" "$observation"; then break; fi
      sleep 0.05
    done
    grep -qx "main-requested=$visible" "$observation"
    grep -qx "main-visible=$visible" "$observation"
  done
else
  grep -qx 'header-menu=false' "$observation"
fi
printf scroll >"$APPTRAVERSE_CALENDAR_FIXTURE_ACTION_FILE"
for ((attempt=0; attempt<80; ++attempt)); do
  if grep -qx 'top-row=4' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE"; then break; fi
  sleep 0.1
done
grep -qx 'top-row=4' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE"
saved_offset=$(sed -n 's/^scroll-offset=//p' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE")
sleep 3
grep -qx "scroll-offset=$saved_offset" "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE"
stop_calendar
test -s "$XDG_DATA_HOME/AppTraverse/CalendarS0/user.bin"
test -s "$XDG_STATE_HOME/AppTraverse/CalendarS0/local/user.bin"

touch "$APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE"
start_calendar
await_calendar 'status=Offline. Last synced'
for ((attempt=0; attempt<80; ++attempt)); do
  if grep -qx 'top-row=4' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE"; then break; fi
  sleep 0.1
done
grep -qx 'top-row=4' "$APPTRAVERSE_CALENDAR_FIXTURE_OBSERVATION_FILE"
rm -- "$APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE"
kill -USR1 "$pid"
await_calendar 'status=Google Calendar connected'
stop_calendar

printf 'GTK calendar restored 24 USER rows offline, retained native scrolling, and synchronized after the outage\n'
