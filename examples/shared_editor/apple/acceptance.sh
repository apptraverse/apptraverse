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
wait_snapshot() {
  local file="$1"
  for ((attempt=0;attempt<90;attempt++)); do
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
  ctest --test-dir "$build" -R '^apptraverse_shared_editor_ui_model_test$' --output-on-failure | tee "$output/macos-model.txt"
  app="$build/examples/shared_editor/apple/shared_editor.app"
  profile="$output/macos-profile"; mkdir -p "$profile"
  "$app/Contents/MacOS/shared_editor" --host --name MacAcceptance --profile "$profile" \
    --capture-ui "$profile/ui.json" >"$output/macos.log" 2>&1 &
  editor_pid=$!
  trap 'kill -TERM "$editor_pid" 2>/dev/null || true' EXIT
  wait_snapshot "$profile/ui.json"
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
  cleanup() {
    # Copy evidence before uninstall, on both success and failure.
    if [[ -n "$container" && -f "$container/Documents/editor-acceptance/ui.json" ]]; then
      cp "$container/Documents/editor-acceptance/ui.json" "$output/ios-ui.json"
    fi
    xcrun simctl io "$simulator" screenshot "$output/ios-final.png" 2>/dev/null || true
    xcrun simctl uninstall "$simulator" "$bundle" 2>/dev/null || true
    xcrun simctl shutdown "$simulator" 2>/dev/null || true
    xcrun simctl delete "$simulator" 2>/dev/null || true
  }
  trap cleanup EXIT
  xcrun simctl boot "$simulator"; xcrun simctl bootstatus "$simulator" -b
  xcrun simctl install "$simulator" "$app"
  container="$(xcrun simctl get_app_container "$simulator" "$bundle" data)"
  profile="$container/Documents/editor-acceptance"; mkdir -p "$profile"
  xcrun simctl launch "$simulator" "$bundle" --host --name IosAcceptance --profile "$profile" \
    --capture-ui "$profile/ui.json" | tee "$output/ios-launch.txt"
  wait_snapshot "$profile/ui.json"
  sleep 2
else
  echo 'Usage: acceptance.sh macos|ios [OUTPUT]' >&2; exit 2
fi
python3 - "$output/$platform-evidence.json" "$platform" <<'PY'
import json,pathlib,sys
pathlib.Path(sys.argv[1]).write_text(json.dumps(dict(platform=sys.argv[2],scope="actual SwiftUI app launch and loaded UI projection",result="PASS",native_typing="NOT RUN",remote_peers="NOT RUN",upgrades="NOT RUN"),indent=2))
PY
