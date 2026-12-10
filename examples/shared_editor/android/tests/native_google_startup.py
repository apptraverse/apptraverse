"""Real APK/native-USER smoke. Never invokes Google or enters credentials."""
import argparse
import base64
import json
from pathlib import Path
import re
import subprocess
import time
import uuid
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--adb", required=True)
parser.add_argument("--serial", required=True)
parser.add_argument("--apk", type=Path, required=True)
parser.add_argument("--fixture", type=Path, required=True, help="Native pre-account S0 user.bin")
parser.add_argument("--evidence", type=Path, required=True)
parser.add_argument("--install", action="store_true", help="Replace APK while retaining existing profiles")
parser.add_argument("--startup-timeout", type=float, default=60,
                    help="Explicit cold-start bound; elapsed startup is recorded")
options = parser.parse_args()
package = "com.apptraverse.sharededitor"
profile = "google-native-" + uuid.uuid4().hex[:12]


def adb(*arguments, **kwargs):
    return subprocess.run([options.adb, "-s", options.serial, *arguments],
                          capture_output=True, check=True, timeout=45, **kwargs).stdout


def tree():
    raw = adb("exec-out", "uiautomator", "dump", "/dev/tty")
    end = raw.find(b"</hierarchy>")
    return ET.fromstring(raw[:end + 12]) if end >= 0 else ET.Element("empty")


def find(text, timeout=30):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        for node in tree().iter("node"):
            if node.get("package") == package and node.get("text", "").casefold() == text.casefold():
                return node
        time.sleep(0.5)
    raise RuntimeError("Expected isolated editor control was not published: " + ascii(text))


def tap(node):
    left, top, right, bottom = map(int, re.findall(r"\d+", node.attrib["bounds"]))
    assert right > left and bottom > top
    adb("shell", "input", "tap", str((left + right) // 2), str((top + bottom) // 2))


def launch():
    adb("shell", "am", "start", "-W", "-n", package + "/.MainActivity",
        "--es", "profile", profile, "--es", "name", "NativeGoogleStartup")


if options.install:
    adb("install", "-r", str(options.apk.resolve()))
adb("shell", "am", "force-stop", package)
directory = "files/" + profile + "/replica"
adb("shell", "run-as", package, "mkdir", "-p", directory)
seed = options.fixture.read_bytes()
assert seed
adb("shell", "-T", "run-as " + package + " sh -c 'base64 -d > " + directory + "/user.bin'",
    input=base64.b64encode(seed) + b"\n")
assert adb("exec-out", "run-as", package, "cat", directory + "/user.bin") == seed
before = "legacy \U0001f30d"
started = time.monotonic()
launch()
google = find("Sign in with Google", options.startup_timeout)
startup_seconds = time.monotonic() - started
print("Native initial projection after %.2fs" % startup_seconds, flush=True)
assert google.get("enabled") == "true" and google.get("clickable") == "true"
# Check the provider action exists but never invoke it or any authentication UI.
tap(find(before))
adb("shell", "input", "keyevent", "KEYCODE_MOVE_END")
adb("shell", "input", "text", "G")
find(before + "G")
adb("shell", "input", "keyevent", "KEYCODE_BACK")
tap(find("Undo"))
find(before)
tap(find("Redo"))
find(before + "G")
adb("shell", "input", "keyevent", "KEYCODE_HOME")
time.sleep(1)
adb("shell", "am", "force-stop", package)
started = time.monotonic()
launch()
find(before + "G", options.startup_timeout)
cold_seconds = time.monotonic() - started
find("Sign in with Google")
evidence = {"profile": profile, "api": adb("shell", "getprop", "ro.build.version.sdk").decode().strip(),
            "startup": True, "google_control_visible": True, "google_invoked": False,
            "unicode_edit": True, "undo": True, "redo": True, "cold_restore": True,
            "startup_seconds": round(startup_seconds, 2), "cold_startup_seconds": round(cold_seconds, 2),
            "interactive_google_consent": "NOT RUN"}
options.evidence.parent.mkdir(parents=True, exist_ok=True)
options.evidence.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
print("PASS native APK startup, Google control, Unicode edit/Undo/Redo and cold USER restore; no Google login")
