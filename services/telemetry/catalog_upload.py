"""Bounded, resumable Telemetry catalog upload using the diagnostics decoder format."""
import base64
import hashlib
import json
from pathlib import Path
import sys
import uuid
import zlib

from telemetry_sdk import CHUNK, MAX_BUNDLE, encode, request, valid_uid

# Share the existing diagnostics importer with the CLI and fixture.
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "release_diagnostics" / "collector"))
from import_catalogs import install, read_bounded, validate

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


def unpack(data):
    decoder = zlib.decompressobj()
    raw = decoder.decompress(data, MAX_EXPANDED + 1)
    if len(raw) > MAX_EXPANDED or not decoder.eof or decoder.unused_data:
        raise ValueError("invalid catalog bundle")
    payload = json.loads(raw)
    manifest, encoded = payload["manifest"], payload["maps"]
    build_id, maps = verify(manifest, lambda name: base64.b64decode(encoded[name], validate=True))
    if set(encoded) != set(maps):
        raise ValueError("unexpected catalog files")
    return build_id, manifest, maps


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


def init_store(db):
    db.execute("""CREATE TABLE IF NOT EXISTS catalog_parts (
        app TEXT, source TEXT, digest TEXT, size INTEGER, offset INTEGER, chunk BLOB,
        PRIMARY KEY(app, source, digest, offset)
    )""")
    db.execute("""CREATE TABLE IF NOT EXISTS catalog_builds (
        app TEXT, build_id TEXT, digest TEXT, manifest TEXT, receipt TEXT,
        PRIMARY KEY(app, build_id), UNIQUE(app, digest)
    )""")


def receive(db, root, source, value, *, require_product=False):
    app, digest = value["app"], value["digest"]
    db.execute("BEGIN IMMEDIATE")
    previous = db.execute("SELECT build_id, receipt FROM catalog_builds WHERE app=? AND digest=?",
                          (app, digest)).fetchone()
    if previous:
        return dict(status="duplicate", digest=digest, build_id=previous[0], receipt_id=previous[1])

    data = stage(db, "catalog_parts", source, value)
    if isinstance(data, dict):
        return data
    try:
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError("bundle digest mismatch")
        build_id, manifest, maps = unpack(data)
    except (ValueError, TypeError, KeyError, AttributeError, RecursionError, OverflowError, zlib.error):
        return dict(status="invalid_catalog")
    if require_product and manifest.get("product") != app:
        return dict(status="forbidden")
    if db.execute("SELECT 1 FROM catalog_builds WHERE app=? AND build_id=?", (app, build_id)).fetchone():
        return dict(status="conflict")
    target = root / ("app-" + app)
    target.mkdir(parents=True, exist_ok=True, mode=0o700)
    install(target, maps)
    receipt = str(uuid.uuid4())
    db.execute("INSERT INTO catalog_builds VALUES (?, ?, ?, ?, ?)",
               (app, build_id, digest, json.dumps(manifest), receipt))
    return dict(status="accepted", digest=digest, build_id=build_id, receipt_id=receipt)


def stage(db, table, source, value):
    """Store ordered chunks in a caller-selected private table inside a transaction."""
    if table not in {"catalog_parts", "log_parts"}:
        raise ValueError("invalid upload table")
    app, digest, size, offset = (value[k] for k in ("app", "digest", "size", "offset"))
    key = (app, source, digest)
    chunk = base64.b64decode(value["data"], validate=True)
    row = db.execute(f"""SELECT size, chunk FROM {table}
                        WHERE app=? AND source=? AND digest=? AND offset=?""", (*key, offset)).fetchone()
    if row and row != (size, chunk):
        return dict(status="conflict")
    if not row:
        length, expected = db.execute(f"""SELECT COALESCE(SUM(length(chunk)),0), MAX(size)
            FROM {table} WHERE app=? AND source=? AND digest=?""", key).fetchone()
        if offset != length or (expected is not None and expected != size):
            return dict(status="conflict")
        db.execute(f"INSERT INTO {table} VALUES (?, ?, ?, ?, ?, ?)", (*key, size, offset, chunk))
    next_offset = offset + len(chunk)
    if next_offset < size:
        return dict(status="continue", next_offset=next_offset)

    data = b"".join(part for (part,) in db.execute(f"""SELECT chunk FROM {table}
        WHERE app=? AND source=? AND digest=? ORDER BY offset""", key))
    db.execute(f"DELETE FROM {table} WHERE app=? AND source=? AND digest=?", key)
    return data
