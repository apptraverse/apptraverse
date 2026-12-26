#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Public CLI for the Managed Hosting v1 API."""

import argparse
import base64
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import uuid
from pathlib import Path

MAX_PACKAGE = 128 * 1024 * 1024
CHUNK = 512 * 1024


def encode(nonce, request):
    return nonce + json.dumps(request, separators=(",", ":")).encode("utf-8")


def decode(nonce, reply):
    if not reply.startswith(nonce):
        raise ValueError("missing matching response")
    result = json.loads(reply[len(nonce):])
    if not isinstance(result, dict):
        raise ValueError("invalid response")
    return result


def upload(args, connection):
    with args.package.open("rb") as source, tempfile.TemporaryFile() as envelope:
        package = source
        if args.op == "upload-binary":
            size = source.seek(0, 2)
            if not 0 < size < MAX_PACKAGE:
                raise ValueError("invalid worker size")
            source.seek(0)
            manifest = {
                "schema": 2, "release": "direct",
                "files": [{"name": "worker", "size": size, "kind": "executable", "platform": "linux-x64"}],
                "sharedNode": {"executable": "worker", "stateVersion": 1,
                               "compatibleStateVersions": [1], "stateStorage": "ipc",
                               "alwaysOn": True, "idleSeconds": 30,
                               "resources": {"cpuMillis": 500, "memoryBytes": 134217728,
                                             "diskBytes": 1048576, "pids": 64}},
            }
            header = json.dumps(manifest, separators=(",", ":")).encode()
            envelope.write(len(header).to_bytes(4, "little") + header)
            shutil.copyfileobj(source, envelope)
            envelope.seek(0)
            package = envelope
        digest = hashlib.file_digest(package, "sha256").hexdigest()
        size = package.seek(0, 2)
        if not 4 < size <= MAX_PACKAGE:
            raise ValueError("invalid package size")
        with subprocess.Popen([args.gateway, "stream", *connection], stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE) as gateway:
            def exchange(op, **fields):
                nonce = uuid.uuid4().hex.encode("ascii")
                request = {"op": op, "app": args.app, "sha256": digest, "size": size, **fields}
                gateway.stdin.write(encode(nonce, request) + b"\n")
                gateway.stdin.flush()
                return decode(nonce, gateway.stdout.readline(4097))

            offset = 0
            while offset < size:
                package.seek(offset)
                block = package.read(min(CHUNK, size - offset))
                if not block:
                    raise ValueError("package changed during upload")
                reply = exchange("upload-chunk", offset=offset,
                                 data=base64.b64encode(block).decode("ascii"))
                if "error" in reply:
                    return reply
                acknowledged = reply.get("offset")
                if type(acknowledged) is not int or not offset + len(block) <= acknowledged <= size:
                    raise ValueError("invalid upload offset")
                offset = acknowledged
            return exchange("upload-finish")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--gateway", default="apptraverse_hosting_aether")
    parser.add_argument("--profile", required=True)
    parser.add_argument("--root-uid", required=True)
    parser.add_argument("--service-uid")
    parser.add_argument("--app")
    parser.add_argument("--request-id", default=uuid.uuid4().hex)
    commands = parser.add_subparsers(dest="op", required=True)
    commands.add_parser("identity")
    commands.add_parser("workspace-create")
    commands.add_parser("workspace-status")
    grant = commands.add_parser("workspace-grant")
    grant.add_argument("subject")
    grant.add_argument("role", choices=("uploader", "operator", "viewer"))
    commands.add_parser("workspace-revoke").add_argument("subject")
    commands.add_parser("upload-binary").add_argument("package", type=Path)
    commands.add_parser("upload").add_argument("package", type=Path)
    deploy = commands.add_parser("deploy")
    deploy.add_argument("version")
    deploy.add_argument("--instances", required=True, type=int)
    deploy.add_argument("--distribution-uid", help="Æther UID of the Distribution service holding this version")
    for op in ("status", "scale", "stop", "restart"):
        command = commands.add_parser(op)
        command.add_argument("deployment")
        if op == "scale":
            command.add_argument("--instances", required=True, type=int)
    args = parser.parse_args()
    if args.op == "identity":
        return subprocess.call([args.gateway, "identity", args.profile, args.root_uid])
    if not (args.app and args.service_uid):
        parser.error("--app and --service-uid are required for service commands")
    if not re.fullmatch(r"[0-9a-f]{32}", args.request_id):
        parser.error("--request-id must contain 32 lowercase hexadecimal digits")
    request = {"op": args.op, "app": args.app}
    for key in ("version", "deployment", "instances", "subject", "role"):
        if hasattr(args, key):
            request[key] = getattr(args, key)
    if getattr(args, "distribution_uid", None):
        request.update(op="deploy-from-distribution", distribution_uid=args.distribution_uid)
    nonce = args.request_id.encode("ascii")
    connection = [args.profile, args.root_uid, args.service_uid]
    try:
        if args.op in ("upload", "upload-binary"):
            result = upload(args, connection)
        else:
            reply = subprocess.run([args.gateway, "request", *connection],
                                   input=encode(nonce, request), stdout=subprocess.PIPE,
                                   check=True).stdout
            result = decode(nonce, reply)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Request {args.request_id}: {error}", file=sys.stderr)
        return 1
    print(json.dumps(result))
    return 3 if "error" in result else 0


if __name__ == "__main__":
    sys.exit(main())
