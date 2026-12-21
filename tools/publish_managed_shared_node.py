#!/usr/bin/env python3
"""Prepare or publish a managed Shared Node release using HTTPS or Aethernet."""

from __future__ import annotations

import argparse
from contextlib import ExitStack, closing
import hashlib
from http.client import HTTPSConnection, HTTPException
import json
import os
from pathlib import Path
import re
import ssl
import subprocess
import tempfile
from urllib.parse import urlsplit


MEDIA_TYPE = "application/vnd.apptraverse.publication"
ARTIFACT_NAME = r"[A-Za-z0-9][A-Za-z0-9._-]{0,127}"
RELEASE_NAME = r"[A-Za-z0-9][A-Za-z0-9._-]{0,63}"
MAX_FILE_BYTES = 256 * 1024 * 1024
MAX_REQUEST_BYTES = 512 * 1024 * 1024
MAX_MANIFEST_BYTES = 16 * 1024
COPY_BLOCK = 1024 * 1024


def open_artifacts(manifest, directory, stack):
    if not isinstance(manifest, dict) or type(manifest.get("schema")) is not int or manifest["schema"] != 2:
        raise ValueError("Manifest must use managed publication schema 2")
    files = manifest.get("files")
    if not isinstance(files, list) or not 1 <= len(files) <= 128:
        raise ValueError("Manifest must contain between 1 and 128 artifacts")
    names, opened = {"manifest.json"}, []
    for artifact in files:
        name = artifact.get("name") if isinstance(artifact, dict) else None
        if (not isinstance(name, str) or not re.fullmatch(ARTIFACT_NAME, name) or
                name.endswith(".") or name.casefold() in names):
            raise ValueError("Invalid or repeated artifact name")
        names.add(name.casefold())
        path = (directory / name).resolve(strict=True)
        if not path.is_relative_to(directory) or not path.is_file():
            raise ValueError(f"Artifact is outside the artifact directory or is not a file: {name}")
        file = stack.enter_context(path.open("rb"))
        size = os.fstat(file.fileno()).st_size
        if not 1 <= size <= MAX_FILE_BYTES or ("size" in artifact and artifact["size"] != size):
            raise ValueError(f"Invalid or mismatched artifact size: {name}")
        artifact["size"] = size
        opened.append((file, size))
    return opened


def release_name(manifest):
    release = manifest.get("release") if isinstance(manifest, dict) and manifest.get("schema") == 2 else None
    if not isinstance(release, str) or not re.fullmatch(RELEASE_NAME, release) or release.endswith("."):
        raise ValueError("Manifest needs a valid managed release ID")
    return release


def encode_envelope(args, stack):
    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    release = release_name(manifest)
    directory = (args.artifacts or args.manifest.parent).resolve(strict=True)
    artifacts = open_artifacts(manifest, directory, stack)
    encoded = json.dumps(manifest, separators=(",", ":")).encode("utf-8")
    size = 4 + len(encoded) + sum(length for _, length in artifacts)
    if len(encoded) > MAX_MANIFEST_BYTES or size > MAX_REQUEST_BYTES:
        raise ValueError("Publication exceeds the manifest or upload size limit")
    return release, size, upload_body(encoded, artifacts)


def upload_body(encoded, artifacts):
    yield len(encoded).to_bytes(4, "little") + encoded
    for artifact, remaining in artifacts:
        while remaining:
            block = artifact.read(min(remaining, COPY_BLOCK))
            if not block:
                raise ValueError("Artifact was truncated during publication")
            remaining -= len(block)
            yield block


def publish_https(args):
    endpoint = urlsplit(args.endpoint)
    if (endpoint.scheme != "https" or not endpoint.hostname or endpoint.username is not None or
            endpoint.password is not None or endpoint.query or endpoint.fragment):
        raise ValueError("Endpoint must be an absolute HTTPS URL without credentials, a query, or a fragment")
    token = os.environ.get("APPTRAVERSE_PUBLISH_TOKEN", "")
    if not re.fullmatch(r"[A-Za-z0-9._~-]{32,256}", token):
        raise ValueError("Set APPTRAVERSE_PUBLISH_TOKEN to the application publication token")

    context = ssl.create_default_context(cafile=args.ca_certificate)
    url = f"{endpoint.path.rstrip('/')}/v1/apps/{args.app}/publications"
    with ExitStack() as stack:
        release, size, body = encode_envelope(args, stack)
        connection = stack.enter_context(closing(HTTPSConnection(endpoint.hostname, endpoint.port,
                                                                 context=context, timeout=900)))
        connection.request("POST", url, body=body, headers={
            "Content-Type": MEDIA_TYPE,
            "Content-Length": str(size),
            "Authorization": f"Bearer {token}",
        })
        response = connection.getresponse()
        result = json.loads(response.read(65536))
        if response.status != 201:
            detail = result.get("error", "") if isinstance(result, dict) else ""
            raise ValueError(f"Publisher returned HTTP {response.status} {detail}".rstrip())
        if result != {"application": args.app, "release": release}:
            raise ValueError("Publisher returned an unexpected publication receipt")
        return result


def write_envelope(args, destination):
    digest = hashlib.sha256()
    with ExitStack() as stack:
        release, _, body = encode_envelope(args, stack)
        fd = os.open(destination, os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0), 0o600)
        try:
            with os.fdopen(fd, "wb") as output:
                for block in body:
                    digest.update(block)
                    output.write(block)
                output.flush()
                os.fsync(output.fileno())
        except BaseException:
            destination.unlink(missing_ok=True)
            raise
    return release, digest.hexdigest()


def inspect_envelope(path):
    with path.open("rb") as source:
        size = os.fstat(source.fileno()).st_size
        length = int.from_bytes(source.read(4), "little")
        if size > MAX_REQUEST_BYTES or not 1 <= length <= min(MAX_MANIFEST_BYTES, size - 4):
            raise ValueError("Invalid prepared publication envelope")
        release = release_name(json.loads(source.read(length)))
        source.seek(0)
        return release, hashlib.file_digest(source, "sha256").hexdigest()


def native_json(command):
    result = subprocess.run(command, check=False, stdout=subprocess.PIPE, encoding="utf-8", errors="replace")
    if result.returncode:
        raise ValueError(f"Aethernet distribution client exited with status {result.returncode}")
    lines = result.stdout.splitlines()
    if not lines:
        raise ValueError("Aethernet distribution client returned no receipt")
    return json.loads(lines[-1])


def publish_aether(args):
    if not args.profile or not args.email:
        raise ValueError("Aethernet publication needs --profile and --email")
    native = [str(args.aether_cli)]
    if args.registration_parent:
        native += ["--registration-parent", args.registration_parent]
    discovered = native_json([*native, "distribution-discover", args.discovery_uid, args.profile, "distribution"])
    if (not isinstance(discovered, list) or not discovered or any(not isinstance(entry, dict) or
            entry.get("service") != "distribution" or not isinstance(entry.get("uid"), str) for entry in discovered)):
        raise ValueError("Discovery UID returned no matching distribution service")
    endpoints = {entry["uid"] for entry in discovered}
    if args.distribution_uid and args.distribution_uid not in endpoints:
        raise ValueError("Discovery UID did not advertise the pinned distribution service")
    if not args.distribution_uid and len(endpoints) != 1:
        raise ValueError("Multiple distribution services advertised. Select a stable --distribution-uid for publication")
    if args.password_file:
        native += ["--password-file", str(args.password_file)]
    endpoint = args.distribution_uid or next(iter(endpoints))
    with tempfile.TemporaryDirectory(prefix="apptraverse-publish-") as folder:
        if args.envelope:
            envelope = args.envelope.resolve(strict=True)
            release, digest = inspect_envelope(envelope)
        else:
            envelope = Path(folder) / "publication.atp"
            release, digest = write_envelope(args, envelope)
        command = [*native, endpoint, args.profile, args.app, args.email,
                   "distribution-publish-managed", release, digest, str(envelope)]
        if args.beta_check:
            command.append(args.beta_check)
        result = native_json(command)
    if result != {"application": args.app, "release": release}:
        raise ValueError("Publisher returned an unexpected publication receipt")
    return result


def publish(args):
    if not re.fullmatch(r"[a-z][a-z0-9-]{0,47}", args.app):
        raise ValueError("Invalid application ID")
    if args.discovery_uid:
        return publish_aether(args)
    if args.envelope or args.beta_check:
        raise ValueError("Prepared input envelopes and beta payment checks are for Aethernet publication")
    if args.prepare_envelope:
        release, digest = write_envelope(args, args.prepare_envelope)
        return {"application": args.app, "release": release, "sha256": digest}
    return publish_https(args)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    destination = parser.add_mutually_exclusive_group(required=True)
    destination.add_argument("--endpoint", help="HTTPS base URL of the Distribution Service")
    destination.add_argument("--discovery-uid", help="Trusted Aethernet discovery endpoint UID")
    destination.add_argument("--prepare-envelope", type=Path, help="Write the exact publication body and print its SHA-256")
    parser.add_argument("--app", required=True, help="Application ID")
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--manifest", type=Path, help="Managed release JSON manifest")
    source.add_argument("--envelope", type=Path, help="Exact output of an earlier --prepare-envelope for Aethernet")
    parser.add_argument("--artifacts", type=Path, help="Artifact directory, defaults to the manifest's directory")
    parser.add_argument("--ca-certificate", type=Path, help="Optional CA certificate PEM")
    parser.add_argument("--aether-cli", default="simplenote_cli", help="Path or command name of native distribution CLI")
    parser.add_argument("--distribution-uid", help="Pin an advertised distribution service for writes and retries")
    parser.add_argument("--profile", help="Persistent native publisher profile and UID")
    parser.add_argument("--email", help="Publisher account email")
    parser.add_argument("--password-file", type=Path, help="Private account password input for native CLI")
    parser.add_argument("--registration-parent", help="Optional Aethernet registration parent UID")
    parser.add_argument("--beta-check", help="Optional beta payment check bound to payer UID and envelope")
    try:
        print(json.dumps(publish(parser.parse_args())))
    except (ValueError, OSError, HTTPException) as error:
        parser.exit(1, f"Publication failed: {error}\n")


if __name__ == "__main__":
    main()
