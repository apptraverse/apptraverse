#!/usr/bin/env python3
"""Run the isolated SwiftUI fixture on the selected iOS simulator."""

import argparse
import json
from pathlib import Path
import plistlib
import re
import shutil
import subprocess


APP_ID = "org.apptraverse.SharedNodeChat.ios.acceptance"
RUNNER_ID = "org.apptraverse.SharedChat.ui-tests.xctrunner"
PROJECT = Path(__file__).with_name("ios_chat_ui") / "SharedChatUi.xcodeproj"


def simctl(action, device, *arguments, timeout=45, **options):
    return subprocess.run(["xcrun", "simctl", action, device, *arguments],
                          text=True, timeout=timeout, **options)


def container(device, bundle, kind):
    query = simctl("get_app_container", device, bundle, kind, capture_output=True)
    return Path(query.stdout.strip()) if query.returncode == 0 else None


def xcodebuild(action, args, *options):
    with (args.out / f"{action}.log").open("wb") as log:
        subprocess.run([
            "xcodebuild", action, "-project", str(PROJECT), "-scheme", "SharedChatUi",
            "-derivedDataPath", str(args.derived_data), "-destination",
            f"platform=iOS Simulator,id={args.device}", "-destination-timeout", "45",
            *options,
        ], stdout=log, stderr=subprocess.STDOUT, check=True, timeout=480)


def find_values(tree, field):
    if isinstance(tree, dict):
        if field in tree:
            yield tree[field]
        for item in tree.values():
            yield from find_values(item, field)
    elif isinstance(tree, list):
        for item in tree:
            yield from find_values(item, field)


def export_attachments(bundle, destination):
    def get(identifier=None):
        arguments = ["--id", identifier] if identifier else []
        result = subprocess.run(["xcrun", "xcresulttool", "get", "--path", str(bundle),
                                 "--format", "json", *arguments], check=True,
                                capture_output=True, text=True, timeout=20)
        return json.loads(result.stdout)

    destination.mkdir()
    for test in find_values(get(), "testsRef"):
        for summary in find_values(get(test["id"]["_value"]), "summaryRef"):
            detail = get(summary["id"]["_value"])
            for entries in find_values(detail, "attachments"):
                for attachment in entries.get("_values", []):
                    if "payloadRef" not in attachment:
                        continue
                    filename = attachment["filename"]["_value"]
                    name = attachment.get("name", {}).get("_value", Path(filename).stem)
                    name = re.sub(r"[^A-Za-z0-9_-]+", "-", name).strip("-") or "attachment"
                    output = destination / f"{name}-{Path(filename).name}"
                    if output.exists():
                        continue
                    subprocess.run([
                        "xcrun", "xcresulttool", "export", "--path", str(bundle),
                        "--id", attachment["payloadRef"]["id"]["_value"],
                        "--type", "file", "--output-path", str(output),
                    ], timeout=20, check=True)


def main(args):
    info = plistlib.loads((args.app / "Info.plist").read_bytes())
    if info["CFBundleIdentifier"] != APP_ID or "ATPushEnvironment" in info:
        raise RuntimeError("Expected the local acceptance bundle with Apple push disabled")
    args.out.mkdir(parents=True, exist_ok=False)
    simctl("bootstatus", args.device, "-b", timeout=240, check=True)
    if any(container(args.device, identifier, "app") for identifier in (APP_ID, RUNNER_ID)):
        raise RuntimeError("An acceptance app or XCTest runner is already installed. Its data was preserved")
    bundle = args.out / "native.xcresult"
    try:
        subprocess.run(["codesign", "--force", "--sign", "-", "--timestamp=none", str(args.app)],
                       check=True, timeout=30)
        simctl("install", args.device, str(args.app), check=True)
        xcodebuild("build-for-testing", args)
        scroll_test = "SharedChatUi/LocalSharedChatUi/testTranscriptScrollBackgroundAndColdRejoin"
        selected_tests = ([f"-only-testing:{scroll_test}"] if args.scroll else
                          ["-only-testing:SharedChatUi/LocalSharedChatUi", f"-skip-testing:{scroll_test}"])
        xcodebuild("test-without-building", args, *selected_tests,
                   "-parallel-testing-enabled", "NO", "-resultBundlePath", str(bundle))
    finally:
        try:
            app_data = container(args.device, APP_ID, "data")
            if app_data:
                profiles = app_data / "Library" / "Application Support" / "AppTraverse" / "SharedNodeChat"
                if profiles.is_dir():
                    shutil.copytree(profiles, args.out / "profiles")
            if (bundle / "Info.plist").exists():
                export_attachments(bundle, args.out / "attachments")
        finally:
            errors = []
            for identifier in (APP_ID, RUNNER_ID):
                try:
                    if container(args.device, identifier, "app"):
                        simctl("uninstall", args.device, identifier, check=True)
                except (subprocess.SubprocessError, OSError) as error:
                    errors.append(f"{identifier}: {error}")
            if errors:
                raise RuntimeError("Simulator cleanup failed for " + ", ".join(errors))
    profiles = args.out / "profiles" / "s0"
    profile = profiles / "client"
    assert (profile / "local" / "user.bin").stat().st_size > 0
    for path in ("user.bin", "transport/user.bin", "transport/sdk"):
        assert not (profile / path).exists(), path
    if args.scroll:
        fixture_checkpoint = profiles / "client-fixture-peer" / "replica" / "local" / "chat-checkpoint" / "user.bin"
        assert fixture_checkpoint.stat().st_size > 0
        local = (profile / "local" / "user.bin").read_bytes()
        assert b"fixture scroll row 18" not in local
    print("PASS native iOS fixture, LOCAL checkpoint, and simulator cleanup")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--device", required=True)
    parser.add_argument("--scroll", action="store_true", help="Run the transcript position scenario")
    for name in ("app", "out", "derived-data"):
        parser.add_argument(f"--{name}", type=lambda path: Path(path).resolve(), required=True)
    main(parser.parse_args())
