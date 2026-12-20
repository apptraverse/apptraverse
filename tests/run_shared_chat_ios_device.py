#!/usr/bin/env python3
"""Sign and exercise the socket-free SharedNode Chat fixture on a physical iPhone."""

import argparse
from datetime import datetime, timezone
from fnmatch import fnmatchcase
import hashlib
import json
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import sys
import tempfile

from run_shared_chat_ios_local import APP_ID, RUNNER_ID, find_values


KEYBOARD_TEST = "testKeyboardDeliveryBackgroundAndColdRestart"
SCROLL_TEST = "testTranscriptScrollBackgroundAndColdRejoin"


class FixtureError(RuntimeError):
    pass


def run(label, command, *, timeout=45, log=None, redact=()):
    def save(output):
        if log is not None:
            text = (output or b"").decode("utf-8", errors="replace")
            for value in sorted({value for value in redact if value}, key=len, reverse=True):
                text = re.sub(re.escape(value), "<redacted>", text, flags=re.IGNORECASE)
            log.write_text(text, encoding="utf-8")

    try:
        result = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT if log else subprocess.PIPE,
                                timeout=timeout)
    except subprocess.TimeoutExpired as error:
        save(error.stdout)
        raise FixtureError(f"{label} timed out") from None
    save(result.stdout)
    if result.returncode:
        raise FixtureError(f"{label} failed with status {result.returncode}")
    return result.stdout


def core(scratch, label, *arguments, timeout=45):
    response = scratch / "coredevice.json"
    response.unlink(missing_ok=True)
    run(label, ["xcrun", "devicectl", *arguments, "--quiet", "--timeout", str(timeout),
                "--json-output", str(response)], timeout=timeout + 10)
    return json.loads(response.read_bytes())["result"]


def select_device(scratch, selector):
    devices = core(scratch, "List CoreDevice destinations", "list", "devices")["devices"]
    candidates = []
    for device in devices:
        hardware = device["hardwareProperties"]
        connection = device["connectionProperties"]
        kind = hardware.get("productType") or hardware.get("deviceType", "")
        wired = connection.get("transportType", "").lower() in {"wired", "usb"}
        tunnel = connection.get("tunnelState", "").lower()
        if (hardware.get("platform", "").lower() != "ios" or
                not kind.lower().startswith("iphone") or
                hardware.get("reality", "physical").lower() != "physical" or
                connection.get("pairingState", "").lower() != "paired" or
                (tunnel != "connected" and not (wired and tunnel == "disconnected"))):
            continue
        selectors = {device["identifier"], hardware["udid"], device["deviceProperties"]["name"]}
        if selector is None:
            if not wired:
                continue
        elif selector.casefold() not in {value.casefold() for value in selectors}:
            continue
        candidates.append(device)
    if len(candidates) != 1:
        raise FixtureError("Expected one reachable USB iPhone or an unambiguous --device selector")
    device = candidates[0]
    # The paired USB record often has an idle tunnel. Request device details
    # first so CoreDevice establishes the connection without an install.
    if device["connectionProperties"]["tunnelState"].lower() == "disconnected":
        details = core(scratch, "Connect paired USB iPhone", "device", "info", "details",
                       "--device", device["identifier"])
        if details.get("connectionProperties", {}).get("tunnelState", "").lower() != "connected":
            raise FixtureError("CoreDevice could not connect to the paired USB iPhone")
    return device


def physical_bundle(app, bundle_id):
    info = plistlib.loads((app / "Info.plist").read_bytes())
    if (info.get("CFBundleIdentifier") != bundle_id or
            info.get("CFBundleSupportedPlatforms") != ["iPhoneOS"] or
            "ATPushEnvironment" in info):
        raise FixtureError("Expected the named iPhoneOS fixture bundle with Apple push disabled")
    name = info["CFBundleExecutable"]
    if Path(name).name != name:
        raise FixtureError("Invalid fixture executable name")
    executable = app / name
    archs = run("Read fixture architectures", ["xcrun", "lipo", "-archs", str(executable)]).split()
    version = run("Read fixture platform", ["xcrun", "vtool", "-arch", "arm64",
                                            "-show-build", str(executable)])
    platforms = re.findall(rb"^\s*platform\s+(\S+)", version, re.MULTILINE)
    # Xcode's own arm64 XCTest launcher still uses the legacy iPhoneOS command.
    legacy_ios = not platforms and re.search(
        rb"^\s*cmd\s+LC_VERSION_MIN_IPHONEOS\s*$", version, re.MULTILINE) is not None
    if archs != [b"arm64"] or not (legacy_ios or [value.lower() for value in platforms] == [b"ios"]):
        raise FixtureError("Expected a physical arm64 iPhoneOS executable")


def ui_runner(xctestrun):
    plan = plistlib.loads(xctestrun.read_bytes())
    if "TestConfigurations" in plan:
        candidates = [target for configuration in plan["TestConfigurations"]
                      for target in configuration["TestTargets"]]
    else:
        candidates = [target for name, target in plan.items() if not name.startswith("__")]
    if len(candidates) != 1:
        raise FixtureError("Expected one SharedChatUi target in the XCTest plan")
    target = candidates[0]
    if (target.get("BlueprintName") != "SharedChatUi" or
            not target.get("IsUITestBundle") or target.get("UITargetAppPath") or
            target.get("UITargetAppBundleIdentifier") not in {None, "", APP_ID} or
            target.get("TestHostBundleIdentifier") != RUNNER_ID):
        raise FixtureError("Expected the bundle-ID-driven SharedChatUi acceptance runner")

    def expand(value, host=None):
        value = value.replace("__TESTROOT__", str(xctestrun.parent))
        if host is not None:
            value = value.replace("__TESTHOST__", str(host))
        path = Path(value)
        if not path.is_absolute():
            raise FixtureError("Could not resolve a local XCTest fixture path")
        return path.resolve()

    runner = expand(target["TestHostPath"])
    bundle = expand(target["TestBundlePath"], runner)
    dependencies = {expand(path, runner) for path in target.get("DependentProductPaths", [])}
    if (runner.suffix != ".app" or not bundle.is_relative_to(runner) or not bundle.is_dir() or
            bundle.name != "SharedChatUi.xctest" or not dependencies <= {runner, bundle}):
        raise FixtureError("The XCTest plan contains another installable product")
    physical_bundle(runner, RUNNER_ID)
    return runner


def profile_metadata(path):
    return plistlib.loads(run("Read development provisioning metadata",
                             ["security", "cms", "-D", "-i", str(path)]))


def entitlement_permitted(value, allowed):
    if isinstance(value, str) and isinstance(allowed, str):
        return fnmatchcase(value, allowed)
    if isinstance(value, list) and isinstance(allowed, list):
        return all(any(entitlement_permitted(item, entry) for entry in allowed) for item in value)
    return type(value) is type(allowed) and value == allowed


def check_profile(profile, entitlements, bundle_id, udid):
    allowed = profile["Entitlements"]
    team = entitlements.get("com.apple.developer.team-identifier")
    app_id = entitlements.get("application-identifier", "")
    prefix, _, suffix = app_id.partition(".")
    if (profile["ExpirationDate"].replace(tzinfo=timezone.utc) <= datetime.now(timezone.utc) or
            udid.casefold() not in {entry.casefold() for entry in profile.get("ProvisionedDevices", [])} or
            team not in profile.get("TeamIdentifier", []) or prefix not in profile.get("ApplicationIdentifierPrefix", []) or
            suffix != bundle_id or entitlements.get("get-task-allow") is not True or
            allowed.get("get-task-allow") is not True or "aps-environment" in entitlements or
            any(key not in allowed or not entitlement_permitted(value, allowed[key])
                for key, value in entitlements.items())):
        raise FixtureError("Development provisioning does not match the fixture, entitlements or selected device")


def verify_signature(app):
    run("Verify fixture code signature", ["codesign", "--verify", "--deep", "--strict", str(app)])
    return plistlib.loads(run("Read signed fixture entitlements", [
        "codesign", "-d", "--entitlements", ":-", "--xml", str(app),
    ]))


def executable_digest(bundle):
    executable = plistlib.loads((bundle / "Info.plist").read_bytes())["CFBundleExecutable"]
    with (bundle / executable).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def stage_app(app, scratch, profile_path, entitlements_path, profile, entitlements, redact):
    identities = run("Read local code-signing identity metadata", [
        "security", "find-identity", "-v", "-p", "codesigning",
    ]).decode("utf-8", errors="replace")
    matches = re.findall(r'^\s*\d+\)\s+([0-9A-F]{40})\s+"([^"]+)"', identities, re.MULTILINE | re.IGNORECASE)
    redact.update(value for match in matches for value in match)
    fingerprints = {hashlib.sha1(cert).hexdigest().upper() for cert in profile["DeveloperCertificates"]}
    identity = next((fingerprint for fingerprint, _ in matches if fingerprint.upper() in fingerprints), None)
    if identity is None:
        raise FixtureError("No valid local code-signing identity matches the supplied development profile")
    if any(path.is_symlink() or path.suffix in {".app", ".appex"} for path in app.rglob("*")):
        raise FixtureError("Expected a standalone acceptance bundle without embedded apps or symbolic links")
    staged = scratch / "SharedNode Chat Acceptance.app"
    shutil.copytree(app, staged)
    shutil.copyfile(profile_path, staged / "embedded.mobileprovision")
    run("Sign the staged acceptance app", ["codesign", "--force", "--sign", identity,
        "--timestamp=none", "--entitlements", str(entitlements_path), str(staged)])
    if verify_signature(staged) != entitlements:
        raise FixtureError("The staged app signature does not contain the supplied entitlements")
    return staged


def installed_fixtures(scratch, device):
    apps = core(scratch, "Check fixture installations", "device", "info", "apps",
                "--device", device, "--include-all-apps")["apps"]
    return {app.get("bundleIdentifier") or app["bundleID"] for app in apps} & {APP_ID, RUNNER_ID}


def installed_by_attempt(scratch, device, evidence):
    # A failed CLI process can leave a successful CoreDevice receipt. Acquiring
    # that receipt is safer than treating a bundle ID alone as proof of ownership.
    try:
        receipt = json.loads((scratch / "coredevice.json").read_bytes())
        if (receipt["info"].get("outcome") == "success" and
                any(APP_ID in find_values(receipt["result"], field)
                    for field in ("bundleID", "bundleIdentifier"))):
            return True
    except (OSError, ValueError, KeyError):
        pass
    try:
        if APP_ID in installed_fixtures(scratch, device):
            evidence["cleanup"] = "an unconfirmed installation was preserved"
        else:
            evidence["cleanup"] = "no acceptance installation found"
    except (FixtureError, OSError, ValueError, KeyError):
        pass
    return False


def verify_result(bundle, method):
    def get(identifier=None):
        options = ["--id", identifier] if identifier else []
        return json.loads(run("Read XCTest result", ["xcrun", "xcresulttool", "get",
                              "--path", str(bundle), "--format", "json", *options]))

    for tests in find_values(get(), "testsRef"):
        summary = get(tests["id"]["_value"])
        statuses = [status.get("_value") for status in find_values(summary, "testStatus")]
        names = {entry.get("_value", "").split("/")[-1].rstrip("()")
                 for entry in find_values(summary, "identifier")}
        if statuses == ["Success"] and method in names:
            return
    raise FixtureError("XCResult does not record the selected fixture test")


def capture_profile(scratch, device, out):
    profile = "Library/Application Support/AppTraverse/SharedNodeChat/s0/client"
    domain = ("--domain-type", "appDataContainer", "--domain-identifier", APP_ID)
    result = core(scratch, "List synthetic fixture profile", "device", "info", "files", "--device", device,
                  "--username", "mobile", *domain, "--subdirectory", profile)
    names = {entry["name"].rstrip("/") for entry in result["files"]}
    if (names & {"user.bin", "transport/user.bin", "transport/sdk"}
            or any(name.startswith("transport/sdk/") for name in names)):
        raise FixtureError("The fixture persisted USER or SDK state")

    local_name = "local/user.bin"
    if local_name not in names:
        raise FixtureError("The fixture profile lacks a LOCAL checkpoint")
    local = out / "client-profile" / local_name
    local.parent.mkdir(parents=True)
    core(scratch, "Export synthetic fixture profile", "device", "copy", "from", "--device", device,
         "--user", "mobile", *domain, "--source", f"{profile}/{local_name}", "--destination", str(local))
    if not local.is_file() or not local.stat().st_size:
        raise FixtureError("The exported fixture profile lacks a LOCAL checkpoint")


def execute(args, scratch, evidence):
    physical_bundle(args.app, APP_ID)
    runner = ui_runner(args.xctestrun)
    profile_path = scratch / "acceptance.mobileprovision"
    entitlements_path = scratch / "acceptance.xcent"
    shutil.copyfile(args.profile, profile_path)
    shutil.copyfile(args.entitlements, entitlements_path)
    profile = profile_metadata(profile_path)
    entitlements = plistlib.loads(entitlements_path.read_bytes())
    runner_profile = profile_metadata(runner / "embedded.mobileprovision")
    runner_entitlements = verify_signature(runner)
    selected = select_device(scratch, args.device)
    device, hardware = selected["identifier"], selected["hardwareProperties"]
    udid = hardware["udid"]
    check_profile(profile, entitlements, APP_ID, udid)
    check_profile(runner_profile, runner_entitlements, RUNNER_ID, udid)
    redact = {device, udid, args.device or "", selected["deviceProperties"]["name"],
              device.replace("-", ""), udid.replace("-", ""),
              str(hardware.get("ecid", "")), hardware.get("serialNumber", ""),
              entitlements["com.apple.developer.team-identifier"],
              runner_entitlements["com.apple.developer.team-identifier"]}
    staged = stage_app(args.app, scratch, profile_path, entitlements_path, profile, entitlements, redact)
    evidence["signed_executable_sha256"] = {
        "app": executable_digest(staged),
        "runner": executable_digest(runner),
        "test_bundle": executable_digest(runner / "PlugIns" / "SharedChatUi.xctest"),
    }
    if installed_fixtures(scratch, device):
        raise FixtureError("An acceptance app or XCTest runner is already installed. Its data was preserved")

    owned = set()
    try:
        evidence["cleanup"] = "unverified after attempted installation"
        try:
            core(scratch, "Install the staged acceptance app", "device", "install", "app",
                 "--device", device, str(staged), timeout=90)
        except (FixtureError, OSError, ValueError, KeyError):
            if installed_by_attempt(scratch, device, evidence):
                owned.add(APP_ID)
            raise
        owned.add(APP_ID)
        if installed_fixtures(scratch, device) != {APP_ID}:
            raise FixtureError("The staged acceptance app is missing or the runner is already installed")
        bundle = args.out / "native.xcresult"
        owned.add(RUNNER_ID)  # Xcode can leave its runner installed after a test failure.
        evidence["xctest"] = "failed"
        method = SCROLL_TEST if args.scroll else KEYBOARD_TEST
        run("Run the physical iPhone acceptance test", ["xcodebuild", "test-without-building",
            "-xctestrun", str(args.xctestrun), "-destination", f"platform=iOS,id={udid}",
            "-destination-timeout", "45", "-parallel-testing-enabled", "NO",
            f"-only-testing:SharedChatUi/LocalSharedChatUi/{method}", "-resultBundlePath", str(bundle)],
            timeout=600, log=args.out / "xctest.log", redact=redact)
        verify_result(bundle, method)
        evidence["xctest"] = "passed"
        evidence["profile"] = "unverified"
        capture_profile(scratch, device, args.out)
        evidence["profile"] = "LOCAL checkpoint present, USER and SDK state absent"
    finally:
        if APP_ID in owned and evidence["profile"] == "not collected":
            try:
                capture_profile(scratch, device, args.out)
                evidence["profile"] = "LOCAL checkpoint present, USER and SDK state absent"
            except (FixtureError, OSError, ValueError, KeyError):
                evidence["profile"] = "unverified"
        if owned:
            evidence["cleanup"] = "unverified"
            try:
                pending = installed_fixtures(scratch, device) & owned
                for identifier in sorted(pending):
                    try:
                        core(scratch, "Remove an installation from this run", "device", "uninstall", "app",
                             "--device", device, identifier)
                    except (FixtureError, OSError, ValueError, KeyError):
                        pass  # Verify removal below and make an attempt for both bundles.
                if not (installed_fixtures(scratch, device) & owned):
                    evidence["cleanup"] = "complete"
            except (FixtureError, OSError, ValueError, KeyError):
                pass
    if evidence["cleanup"] != "complete":
        raise FixtureError("Could not verify cleanup of this run's installations")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--device", help="Exact ID, UDID or iPhone name (default: the sole reachable USB iPhone)")
    parser.add_argument("--scroll", action="store_true", help="Run the transcript scroll scenario with a fresh installation")
    for name, description in (
        ("app", "arm64 iPhoneOS acceptance .app"),
        ("profile", "matching development .mobileprovision"),
        ("entitlements", "matching acceptance .xcent"),
        ("xctestrun", "physical XCTest plan with its locally signed runner"),
        ("out", "new private evidence directory"),
    ):
        parser.add_argument(f"--{name}", type=lambda path: Path(path).resolve(), required=True, help=description)
    args = parser.parse_args()
    evidence = {"scenario": "scroll" if args.scroll else "keyboard and draft", "xctest": "not run",
                "profile": "not collected", "cleanup": "not required"}
    try:
        args.out.mkdir(parents=True, mode=0o700, exist_ok=False)
        with tempfile.TemporaryDirectory(prefix="staging-", dir=args.out) as scratch:
            try:
                execute(args, Path(scratch), evidence)
            finally:
                (args.out / "result.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    except FixtureError as error:
        print(f"FAIL {error}", file=sys.stderr)
        return 1
    except FileExistsError:
        print("FAIL The evidence directory must be new or a fixture input collided with staging", file=sys.stderr)
        return 1
    except (OSError, ValueError, KeyError, TypeError, plistlib.InvalidFileException):
        print("FAIL Could not read a required fixture input or tool result", file=sys.stderr)
        return 1
    print(f"PASS physical iPhone {evidence['scenario']}, LOCAL isolation, and fixture cleanup")
    return 0


if __name__ == "__main__":
    sys.exit(main())
