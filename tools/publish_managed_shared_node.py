#!/usr/bin/env python3
"""Publish a managed Shared Node release using the AppTraverse HTTPS API."""

from __future__ import annotations

import argparse
from contextlib import ExitStack, closing
from http.client import HTTPSConnection, HTTPException
import json
import os
from pathlib import Path
import re
import ssl
from urllib.parse import urlsplit


MEDIA_TYPE = "application/vnd.apptraverse.publication"
ARTIFACT_NAME = r"[A-Za-z0-9][A-Za-z0-9._-]{0,127}"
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


def upload_body(encoded, artifacts):
    yield len(encoded).to_bytes(4, "little") + encoded
    for artifact, remaining in artifacts:
        while remaining:
            block = artifact.read(min(remaining, COPY_BLOCK))
            if not block:
                raise ValueError("Artifact was truncated during publication")
            remaining -= len(block)
            yield block


def publish(args):
    endpoint = urlsplit(args.endpoint)
    if (endpoint.scheme != "https" or not endpoint.hostname or endpoint.username is not None or
            endpoint.password is not None or endpoint.query or endpoint.fragment):
        raise ValueError("Endpoint must be an absolute HTTPS URL without credentials, a query, or a fragment")
    if not re.fullmatch(r"[a-z][a-z0-9-]{0,47}", args.app):
        raise ValueError("Invalid application ID")
    token = os.environ.get("APPTRAVERSE_PUBLISH_TOKEN", "")
    if not re.fullmatch(r"[A-Za-z0-9._~-]{32,256}", token):
        raise ValueError("Set APPTRAVERSE_PUBLISH_TOKEN to the application publication token")

    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    directory = (args.artifacts or args.manifest.parent).resolve(strict=True)
    context = ssl.create_default_context(cafile=args.ca_certificate)
    url = f"{endpoint.path.rstrip('/')}/v1/apps/{args.app}/publications"
    with ExitStack() as stack:
        artifacts = open_artifacts(manifest, directory, stack)
        encoded = json.dumps(manifest, separators=(",", ":")).encode("utf-8")
        size = 4 + len(encoded) + sum(length for _, length in artifacts)
        if len(encoded) > MAX_MANIFEST_BYTES or size > MAX_REQUEST_BYTES:
            raise ValueError("Publication exceeds the manifest or upload size limit")
        connection = stack.enter_context(closing(HTTPSConnection(endpoint.hostname, endpoint.port,
                                                                 context=context, timeout=900)))
        connection.request("POST", url, body=upload_body(encoded, artifacts), headers={
            "Content-Type": MEDIA_TYPE,
            "Content-Length": str(size),
            "Authorization": f"Bearer {token}",
        })
        response = connection.getresponse()
        result = json.loads(response.read(65536))
        if response.status != 201:
            detail = result.get("error", "") if isinstance(result, dict) else ""
            raise ValueError(f"Publisher returned HTTP {response.status} {detail}".rstrip())
        if result != {"application": args.app, "release": manifest.get("release")}:
            raise ValueError("Publisher returned an unexpected publication receipt")
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--endpoint", required=True, help="HTTPS base URL of the Distribution Service")
    parser.add_argument("--app", required=True, help="Application ID")
    parser.add_argument("--manifest", required=True, type=Path, help="Managed release JSON manifest")
    parser.add_argument("--artifacts", type=Path, help="Artifact directory, defaults to the manifest's directory")
    parser.add_argument("--ca-certificate", type=Path, help="Optional CA certificate PEM")
    try:
        print(json.dumps(publish(parser.parse_args())))
    except (ValueError, OSError, HTTPException) as error:
        parser.exit(1, f"Publication failed: {error}\n")


if __name__ == "__main__":
    main()
