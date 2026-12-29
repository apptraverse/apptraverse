#!/usr/bin/env python3
"""Offline wire fixture for hosting.py. No service, accounts, profiles or network."""
import base64
import hashlib
import json
from pathlib import Path
import sys


def reply(nonce, result):
    sys.stdout.buffer.write(nonce + json.dumps(result).encode() + b"\n")
    sys.stdout.buffer.flush()


def main():
    mode, marker, root, service = sys.argv[1:]
    if (marker, root, service) != ("offline", "11111111-1111-1111-1111-111111111111",
                                   "22222222-2222-2222-2222-222222222222"):
        raise ValueError("offline fixture requires synthetic input")
    package = Path("worker.pkg").read_bytes()
    digest = hashlib.sha256(package).hexdigest()
    version = "v-" + digest[:62]
    deployment = "d-" + "0" * 32
    offset = 0
    for line in sys.stdin.buffer:
        nonce, request = line[:32], json.loads(line[32:])
        if len(nonce) != 32 or request["app"] != "demo-b8d37331c3af46769ae8ab5ef53acd61":
            raise ValueError("wrong application or nonce")
        op = request["op"]
        if mode == "stream":
            if request["size"] != len(package) or request["sha256"] != digest:
                raise ValueError("wrong upload metadata")
            if op == "upload-chunk":
                data = base64.b64decode(request["data"], validate=True)
                if request["offset"] != offset or not 0 < len(data) <= 16384:
                    raise ValueError("wrong chunk boundaries")
                if data != package[offset:offset + len(data)]:
                    raise ValueError("wrong package contents")
                offset += len(data)
                reply(nonce, {"offset": offset})
                continue
            if op != "upload-finish" or offset != len(package):
                raise ValueError("incomplete upload")
            reply(nonce, {"version": version})
        elif mode == "request" and op == "deploy":
            if request["version"] != version or request["instances"] != 1:
                raise ValueError("wrong deploy request")
            reply(nonce, {"deployment": deployment, "desired": 1, "generation": 1})
        elif mode == "request" and op == "status":
            if request["deployment"] != deployment:
                raise ValueError("wrong deployment")
            reply(nonce, {"deployment": deployment, "version": version, "state": "starting",
                          "service_uid": "33333333-3333-4333-8333-333333333333",
                          "desired": 1, "running": 0, "generation": 1, "runtime_seconds": 0})
        else:
            raise ValueError("offline fixture accepts only upload, deploy and status")
        return
    raise ValueError("missing final request")


if __name__ == "__main__":
    main()
