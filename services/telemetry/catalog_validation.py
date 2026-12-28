"""Client-side validation for telemetry catalog uploads."""
import hashlib
import json
from pathlib import Path
import re

LIMIT = 4 * 1024 * 1024
DIGEST = re.compile(r"[0-9a-f]{64}")


def read_bounded(path):
    with path.open("rb") as source:
        data = source.read(LIMIT + 1)
    if len(data) > LIMIT:
        raise ValueError(f"{path.name} exceeds 4 MiB")
    return data


def prepare(build_dir):
    return validate(json.loads(read_bounded(build_dir / "build.json")),
                    lambda name: read_bounded(build_dir / "catalogs" / name))


def validate(manifest, read_map):
    build = manifest["build"]
    build_id = build["build_id"]
    spaces = manifest["namespaces"]
    if not DIGEST.fullmatch(build_id) or not isinstance(spaces, list) or not spaces:
        raise ValueError("invalid build manifest")
    maps = {}
    for space in spaces:
        digest = space["catalog_sha256"]
        if not DIGEST.fullmatch(digest):
            raise ValueError("invalid catalog digest")
        name = digest + ".json"
        raw = read_map(name)
        if len(raw) > LIMIT:
            raise ValueError("catalog exceeds 4 MiB")
        if hashlib.sha256(raw).hexdigest() != digest:
            raise ValueError(f"catalog digest mismatch for {name}")
        mapping = json.loads(raw)
        if (mapping["space"] != space["name"]
                or mapping["source_revision"] != build["repositories"][space["repository"]]
                or ("schema_sha256" in space and mapping["schema_sha256"] != space["schema_sha256"])
                or not isinstance(mapping["tags"], list)):
            raise ValueError(f"catalog metadata mismatch for {name}")
        maps[name] = raw
    return build_id, maps
