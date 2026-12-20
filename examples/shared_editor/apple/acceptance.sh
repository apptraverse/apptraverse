#!/usr/bin/env bash
# Opt-in actual SwiftUI app launch/projection smoke. No claim of native typing,
# remote peers or upgrades: those require the corresponding interactive matrix.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../../.." && pwd)"
platform="${1:-macos}"
output="${2:-$repo/artifacts/shared-editor-apple}"
mkdir -p "$output"
output="$(cd "$output" && pwd)"
export CPM_SOURCE_CACHE="${CPM_SOURCE_CACHE:-$repo/build/editor-apple-cpm}"
common=(-G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_POLICY_VERSION_MINIMUM=3.5
  -DAPPTRAVERSE_BUILD_SHARED_EDITOR=ON -DAPPTRAVERSE_BUILD_AETHER_LINK=ON
  -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DAPPTRAVERSE_BUILD_LEGACY_EXAMPLES=OFF
  -DAE_NO_DEBUG_LOG=ON)
startup_failure() {
  # Never upload SDK output or full Apple crash reports. Extract only bounded
  # exit/exception categories and an exact allowlist of known SDK startup errors.
  python3 - "$output/$platform-startup.json" "${1:-}" "${2:-unknown}" "${profile:-}" "${3:-}" <<'PY'
import json,pathlib,re,sys
value=dict(result="FAIL",stage="native-application-startup",exit_status=sys.argv[3])
allowed=["A telemetry participant requires an initialized process owner",
"A process already has a telemetry owner; use TelemetryOwner(false) for additional AetherApp contexts",
"The telemetry owner must outlive all participant AetherApp contexts",
"Telemetry checkpoint or backend initialization failed"]
try:
    text=pathlib.Path(sys.argv[2]).read_text(errors="replace")[-65536:]
    value["reason"]=next((reason for reason in allowed if reason in text),"No loaded UI projection")
    stages={"bridge-start-entered","profile-directory-failed","profile-lock-open-failed","profile-lock-busy","bridge-initialized","bridge-starting","session-start-requested","model-thread-entered","ui-backing-ready","model-root-loaded","collector-ready","services-started","model-initial-published","publication-wake","ui-recording-started","ui-recording-durable","ui-recording-failed","mirror-applied","capture-written","capture-write-failed"}
    value["startup_stages"]=list(dict.fromkeys(stage for stage in re.findall(r"EditorStartup ([a-z-]+)",text) if stage in stages))
except OSError:value["reason"]="No loaded UI projection"
if sys.argv[4]:
    profile=pathlib.Path(sys.argv[4]);value["profile_files"]={name:(profile/name).is_file() for name in (".editor.lock","editor-session.lock","replica/user.bin","replica/local/checkpoint/user.bin","local/installed.bin","ui/local/user.bin","ui/user.bin","local/debug/ingress-0.atd","local/debug/ingress-1.atd","local/debug/ingress-2.atd","local/debug/ingress-3.atd")}
try:
    sample=pathlib.Path(sys.argv[5]).read_text(errors="replace")[:1048576]
    value["sample_frame_tokens"]=[token for token in ("ATEditorBridge","ApplyPublication","ProcessTelemetryOwner","AetherApp","RunClientLocalApplicationModelSession","ModelRuntime","dispatch","pthread","future","SwiftUI","RunLoop") if token in sample]
except OSError:pass
reports=pathlib.Path.home()/"Library/Logs/DiagnosticReports"
for report in sorted(reports.glob("shared_editor*.ips"),key=lambda p:p.stat().st_mtime,reverse=True)[:1]:
    try:
        raw=report.read_text()[:16777216]; decoder=json.JSONDecoder(); first,end=decoder.raw_decode(raw)
        data=decoder.raw_decode(raw[end:].lstrip())[0]
        for key in ("exception","termination"):
            for field in ("type","signal","namespace","code"):
                item=data.get(key,{}).get(field)
                if isinstance(item,int) or isinstance(item,str) and re.fullmatch(r"[A-Za-z0-9_ -]{1,80}",item):
                    value[key+"_"+field]=item
    except (OSError,ValueError,TypeError):pass
pathlib.Path(sys.argv[1]).write_text(json.dumps(value,indent=2))
print(json.dumps(value))
PY
}
wait_snapshot() {
  local file="$1"
  for ((attempt=0;attempt<90;attempt++)); do
    if [[ -n "${2:-}" ]] && ! kill -0 "$2" 2>/dev/null; then
      echo 'Native editor exited before its first loaded projection' >&2; return 1
    fi
    if python3 - "$file" <<'PY'
import json, pathlib, sys
p=pathlib.Path(sys.argv[1])
try:
    v=json.loads(p.read_text())
    sys.exit(0 if v.get('loaded') else 1)
except (OSError, ValueError): sys.exit(1)
PY
    then return; fi
    sleep 1
  done
  echo "No loaded UI projection: $file" >&2; return 1
}
if [[ "$platform" == macos ]]; then
  build="$repo/build/shared-editor-macos"
  cmake -S "$repo" -B "$build" "${common[@]}" -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
    -DCMAKE_OSX_SYSROOT="$(xcrun --sdk macosx --show-sdk-path)" \
    -DAPPTRAVERSE_EDITOR_BUNDLE_IDENTIFIER=org.apptraverse.SharedNodeEditor.acceptance.macos
  cmake --build "$build" --target shared_editor apptraverse_shared_editor_ui_model_test --parallel 2
  ctest --test-dir "$build" -C Debug --no-tests=error -R '^apptraverse_shared_editor_ui_model_test$' --output-on-failure | tee "$output/macos-model.txt"
  app="$build/examples/shared_editor/apple/shared_editor.app"
  profile="$output/macos-profile"; mkdir -p "$profile"
  "$app/Contents/MacOS/shared_editor" --host --name MacAcceptance --profile "$profile" \
    --capture-ui "$profile/ui.json" >"$output/macos.log" 2>&1 &
  editor_pid=$!
  mac_cleanup() {
    local result=$? code=unknown
    if ! kill -0 "$editor_pid" 2>/dev/null; then
      if wait "$editor_pid"; then code=0; else code=$?; fi
    fi
    if [[ "$result" != 0 ]]; then
      sample="$output/macos-sample-private.txt"
      if kill -0 "$editor_pid" 2>/dev/null; then /usr/bin/sample "$editor_pid" 1 1 -file "$sample" >/dev/null 2>&1 || true; fi
      startup_failure "$output/macos.log" "$code" "$sample" || true
      rm -f -- "$sample"
    fi
    kill -TERM "$editor_pid" 2>/dev/null || true
  }
  trap mac_cleanup EXIT
  wait_snapshot "$profile/ui.json" "$editor_pid"
  cp "$profile/ui.json" "$output/macos-ui.json"
  sleep 2
  screencapture -x "$output/macos.png"
  kill -TERM "$editor_pid"; wait "$editor_pid" || true; trap - EXIT
elif [[ "$platform" == ios ]]; then
  build="$repo/build/shared-editor-ios"
  sdk="$(xcrun --sdk iphonesimulator --show-sdk-path)"
  architecture="$(uname -m)"
  cmake -S "$repo" -B "$build" "${common[@]}" -DBUILD_TESTING=OFF \
    -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$sdk" -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
    -DCMAKE_OSX_ARCHITECTURES="$architecture" -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO \
    -DAPPTRAVERSE_EDITOR_BUNDLE_IDENTIFIER=org.apptraverse.SharedNodeEditor.acceptance.ios
  cmake --build "$build" --target shared_editor --parallel 2
  app="$build/examples/shared_editor/apple/shared_editor.app"
  bundle=org.apptraverse.SharedNodeEditor.acceptance.ios
  runtime="$(xcrun simctl list runtimes -j | python3 -c 'import json,sys; a=[r["identifier"] for r in json.load(sys.stdin)["runtimes"] if r["isAvailable"] and "iOS-18" in r["identifier"]]; print(a[-1] if a else "")')"
  [[ -n "$runtime" ]] || { echo 'iOS 18 simulator unavailable' >&2; exit 2; }
  simulator="$(xcrun simctl create SharedEditorAcceptance com.apple.CoreSimulator.SimDeviceType.iPhone-16 "$runtime")"
  container=""
  ios_console_pid=""
  cleanup() {
    local result=$?
    if [[ "$result" != 0 ]]; then startup_failure "$output/ios.log" unknown || true; fi
    # Copy evidence before uninstall, on both success and failure.
    if [[ -n "$container" && -f "$container/Documents/editor-acceptance/ui.json" ]]; then
      cp "$container/Documents/editor-acceptance/ui.json" "$output/ios-ui.json"
    fi
    xcrun simctl io "$simulator" screenshot "$output/ios-final.png" 2>/dev/null || true
    xcrun simctl terminate "$simulator" "$bundle" 2>/dev/null || true
    if [[ -n "$ios_console_pid" ]]; then kill -TERM "$ios_console_pid" 2>/dev/null || true; fi
    xcrun simctl uninstall "$simulator" "$bundle" 2>/dev/null || true
    xcrun simctl shutdown "$simulator" 2>/dev/null || true
    xcrun simctl delete "$simulator" 2>/dev/null || true
  }
  trap cleanup EXIT
  xcrun simctl boot "$simulator"; xcrun simctl bootstatus "$simulator" -b
  xcrun simctl install "$simulator" "$app"
  container="$(xcrun simctl get_app_container "$simulator" "$bundle" data)"
  profile="$container/Documents/editor-acceptance"; mkdir -p "$profile"
  xcrun simctl launch --console "$simulator" "$bundle" --host --name IosAcceptance --profile "$profile" \
    --capture-ui "$profile/ui.json" >"$output/ios.log" 2>&1 &
  ios_console_pid=$!
  printf '%s\n' 'Started actual simulator app with private console capture' >"$output/ios-launch.txt"
  wait_snapshot "$profile/ui.json" "$ios_console_pid"
  sleep 2
else
  echo 'Usage: acceptance.sh macos|ios [OUTPUT]' >&2; exit 2
fi
python3 - "$output/$platform-evidence.json" "$platform" <<'PY'
import json,pathlib,sys
pathlib.Path(sys.argv[1]).write_text(json.dumps(dict(platform=sys.argv[2],scope="actual SwiftUI app launch and loaded UI projection",result="PASS",native_typing="NOT RUN",remote_peers="NOT RUN",upgrades="NOT RUN"),indent=2))
PY
