#!/usr/bin/env python3
"""Build, exercise and publish a managed chat starter release."""

import argparse
import filecmp
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


PROJECT = Path(__file__).resolve().parent
WORKERS = {"v1": "starter_room_v1", "v2": "starter_room_v2"}
CLIENT = "starter_chat"
ARTIFACT_NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,127}")
RELEASE_ID = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,63}")


def positive_integer(text):
    try:
        result = int(text)
    except ValueError as error:
        raise argparse.ArgumentTypeError("expected a positive job count") from error
    if result <= 0:
        raise argparse.ArgumentTypeError("expected a positive job count")
    return result


def release_id(text):
    if not RELEASE_ID.fullmatch(text) or text.endswith("."):
        raise argparse.ArgumentTypeError("expected a release ID with up to 64 letters, digits, dots, underscores or hyphens")
    return text


def run(command):
    subprocess.run(command, cwd=PROJECT, check=True)


def same_bundle(staging, existing):
    if existing.is_symlink() or not existing.is_dir():
        return False
    files = {file.name for file in staging.iterdir()}
    if {file.name for file in existing.iterdir()} != files:
        return False
    return all((existing / name).is_file() and not (existing / name).is_symlink()
               and filecmp.cmp(staging / name, existing / name, shallow=False) for name in files)


def package(build, release, room_variant, extra_clients=()):
    manifest = json.loads((PROJECT / "managed-release.json").read_text(encoding="utf-8"))
    manifest["release"] = release
    if manifest["sharedNode"].get("alwaysOn") is not True:
        raise ValueError("The managed chat starter requires sharedNode.alwaysOn to be true")
    executable = manifest["sharedNode"]["executable"]
    if not any(entry["name"] == executable and entry["kind"] == "executable" for entry in manifest["files"]):
        raise ValueError("The managed executable must be declared in the release manifest")
    manifest["files"].append({"name": "starter-chat", "kind": "client", "platform": "linux-x64"})
    binaries = {executable: build / "bin" / WORKERS[room_variant],
                "starter-chat": build / "bin" / CLIENT}
    for spec in extra_clients:
        label, equals, source = spec.partition("=")
        platform, colon, name = label.partition(":")
        if not equals or not colon or not RELEASE_ID.fullmatch(platform) or not ARTIFACT_NAME.fullmatch(name):
            raise ValueError("Use --client PLATFORM:ARTIFACT=PATH")
        manifest["files"].append({"name": name, "kind": "client", "platform": platform})
        binaries[name] = Path(source).resolve(strict=True)
    releases = build / "releases"
    releases.mkdir(parents=True, exist_ok=True)
    destination = releases / release
    with tempfile.TemporaryDirectory(prefix=".prepare-", dir=releases) as temporary:
        staging = Path(temporary) / "release"
        staging.mkdir()
        names = {"manifest.json"}
        for artifact in manifest["files"]:
            name = artifact["name"]
            if not ARTIFACT_NAME.fullmatch(name) or name.endswith(".") or name.casefold() in names:
                raise ValueError(f"Invalid or repeated release artifact {name!r}")
            names.add(name.casefold())
            shutil.copy2(binaries.get(name, PROJECT / name), staging / name)
        (staging / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        if not destination.exists() and not destination.is_symlink():
            try:
                staging.rename(destination)
                return destination
            except OSError:
                if not destination.exists() and not destination.is_symlink():
                    raise
        if not same_bundle(staging, destination):
            raise ValueError(f"Prepared release {release} already exists with different contents in {destination}")
    return destination


def prepare(args):
    build = args.build_dir.resolve()
    run(["cmake", "-S", PROJECT, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Debug", *args.cmake_arg])
    run(["cmake", "--build", build, "--parallel", str(args.jobs), "--target", *WORKERS.values(), CLIENT])
    run([sys.executable, PROJECT / "tools/test_managed_shared_node.py", build / "bin" / WORKERS["v1"],
         "--worker-v2", build / "bin" / WORKERS["v2"]])
    variant = args.room_variant or ("v1" if args.release == "v1" else "v2")
    print(package(build, args.release, variant, args.client))


def publish(args):
    bundle = args.build_dir.resolve() / "releases" / args.release
    manifest = bundle / "manifest.json"
    if bundle.is_symlink() or manifest.is_symlink() or not manifest.is_file():
        raise ValueError(f"Prepare release {args.release} before publishing")
    if json.loads(manifest.read_text(encoding="utf-8"))["release"] != args.release:
        raise ValueError("Prepared manifest does not match the requested release")
    command = [sys.executable, PROJECT / "tools/publish_managed_shared_node.py", "--app", args.app,
               "--manifest", manifest, "--artifacts", bundle]
    for option, value in (
        ("endpoint", args.endpoint), ("ca-certificate", args.ca_certificate), ("discovery-uid", args.discovery_uid),
        ("distribution-uid", args.distribution_uid), ("aether-cli", args.aether_cli), ("profile", args.profile),
        ("email", args.email), ("password-file", args.password_file), ("registration-parent", args.registration_parent),
        ("beta-check", args.beta_check),
    ):
        if value:
            command.extend((f"--{option}", str(value)))
    run(command)


def hosting(args):
    from tools.publish_managed_shared_node import native_json

    cli = [args.aether_cli]
    if args.registration_parent:
        cli += ["--registration-parent", args.registration_parent]
    advertised = native_json([*cli, "distribution-discover", args.discovery_uid, args.profile, "hosting"])
    endpoints = {entry["uid"] for entry in advertised if entry.get("service") == "hosting"}
    if args.hosting_uid:
        if args.hosting_uid not in endpoints:
            raise ValueError("The requested hosting UID was not advertised")
        endpoint = args.hosting_uid
    elif len(endpoints) == 1:
        endpoint = next(iter(endpoints))
    else:
        raise ValueError("Expected one hosting service. Pin an advertised UID with --hosting-uid")
    if args.password_file:
        cli += ["--password-file", args.password_file]
    command = [*cli, endpoint, args.profile, args.app, args.email, f"hosting-{args.command}", args.deployment]
    if args.command == "deploy":
        command += [args.release, str(args.replicas), args.spread, *args.peer]
    result = native_json(command)
    if result.get("app") != args.app or result.get("deployment") != args.deployment:
        raise ValueError("Hosting response does not match the requested deployment")
    print(json.dumps(result))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    prepare_parser = commands.add_parser("prepare", help="build, test and package a local release")
    publish_parser = commands.add_parser("publish", help="upload an already prepared release")
    for action in (prepare_parser, publish_parser):
        action.add_argument("release", type=release_id)
        action.add_argument("--build-dir", type=Path, default=PROJECT / "build")
    prepare_parser.add_argument("--cmake-arg", action="append", default=[],
                                help="extra CMake configuration argument (use --cmake-arg=-DNAME=VALUE)")
    prepare_parser.add_argument("--jobs", type=positive_integer, default=2)
    prepare_parser.add_argument("--client", action="append", default=[], metavar="PLATFORM:ARTIFACT=PATH",
                                help="include an existing platform build in the same release")
    prepare_parser.add_argument("--room-variant", choices=WORKERS,
                                help="room build to package, defaults to v1 for release v1 and v2 otherwise")
    prepare_parser.set_defaults(action=prepare)
    destination = publish_parser.add_mutually_exclusive_group(required=True)
    destination.add_argument("--endpoint")
    destination.add_argument("--discovery-uid")
    publish_parser.add_argument("--app", required=True)
    publish_parser.add_argument("--ca-certificate", type=Path)
    for option in ("distribution-uid", "aether-cli", "profile", "email", "password-file",
                   "registration-parent", "beta-check"):
        publish_parser.add_argument(f"--{option}")
    publish_parser.set_defaults(action=publish)
    deploy_parser = commands.add_parser("deploy", help="request deployment from the advertised hosting service")
    status_parser = commands.add_parser("status", help="read deployment status from the advertised hosting service")
    for action in (deploy_parser, status_parser):
        action.add_argument("deployment")
        action.add_argument("--app", required=True)
        action.add_argument("--discovery-uid", required=True)
        action.add_argument("--profile", required=True)
        action.add_argument("--email", required=True)
        action.add_argument("--aether-cli", default="simplenote_cli")
        for option in ("hosting-uid", "password-file", "registration-parent"):
            action.add_argument(f"--{option}")
        action.set_defaults(action=hosting)
    deploy_parser.add_argument("--release", required=True, type=release_id)
    deploy_parser.add_argument("--replicas", type=int, choices=range(1, 17), default=2)
    deploy_parser.add_argument("--spread", choices=("site", "region", "continent"), default="site")
    deploy_parser.add_argument("--peer", action="append", default=[], metavar="UID")
    args = parser.parse_args()
    try:
        args.action(args)
    except subprocess.CalledProcessError as error:
        parser.exit(1, f"{Path(error.cmd[0]).name} exited with code {error.returncode}\n")
    except (KeyError, OSError, TypeError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
