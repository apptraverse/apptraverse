"""Bounded, resumable Telemetry catalog upload using the diagnostics decoder format."""
import base64
import hashlib
import json
from pathlib import Path
import uuid
import zlib

from telemetry_sdk import CHUNK, MAX_BUNDLE, encode, request, valid_uid

from catalog_validation import read_bounded, validate

MAX_EXPANDED = 24 * 1024 * 1024


def verify(manifest, read_map):
    build_id, maps = validate(manifest, read_map)
    build = dict(manifest["build"])
    del build["build_id"]
    sites = [json.loads(maps[space["catalog_sha256"] + ".json"])["sites"]
             for space in manifest["namespaces"]]
    identity = json.dumps(dict(product=manifest["product"], build=build, sites=sites),
                          ensure_ascii=False, sort_keys=True, separators=(",", ":")).encode()
    if hashlib.sha256(identity).hexdigest() != build_id:
        raise ValueError("build identity mismatch")
    return build_id, maps


def bundle(directory):
    manifest = json.loads(read_bounded(directory / "build.json"))
    build_id, maps = verify(manifest, lambda name: read_bounded(directory / "catalogs" / name))
    payload = json.dumps({"manifest": manifest, "maps": {
        name: base64.b64encode(raw).decode("ascii") for name, raw in maps.items()
    }}, sort_keys=True, separators=(",", ":")).encode()
    if len(payload) > MAX_EXPANDED:
        raise ValueError("catalog bundle too large")
    data = zlib.compress(payload)
    if len(data) > MAX_BUNDLE:
        raise ValueError("compressed catalog bundle too large")
    return build_id, data


def upload(app, directory, exchange):
    build_id, data = bundle(directory)
    return upload_bytes(app, "catalog", data, exchange, build_id)


def upload_bytes(app, operation, data, exchange, build_id=None):
    if not 0 < len(data) <= MAX_BUNDLE:
        raise ValueError("invalid upload size")
    digest = hashlib.sha256(data).hexdigest()
    for offset in range(0, len(data), CHUNK):
        chunk = base64.b64encode(data[offset:offset + CHUNK]).decode("ascii")
        response = exchange(encode(request(app, operation, digest=digest, size=len(data),
                                           offset=offset, data=chunk)))
        status = response["status"]
        if status in {"accepted", "duplicate"}:
            if ((build_id and response.get("build_id") != build_id) or response.get("digest") != digest
                    or not valid_uid(response.get("receipt_id"))):
                raise ValueError("upload receipt mismatch")
            return response
        if status != "continue":
            return response
        if response.get("next_offset") != offset + CHUNK:
            raise ValueError("upload offset mismatch")
    raise ValueError("upload receipt missing")
