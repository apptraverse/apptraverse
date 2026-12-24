#!/usr/bin/env python3
"""Install exact decoder catalogs from a build on the diagnostics host."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys
import tempfile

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


def present(path, data):
    try:
        if read_bounded(path) != data:
            raise ValueError(f"existing catalog differs for {path.name}")
    except FileNotFoundError:
        return False
    return True


def install(directory, maps):
    for name, data in maps.items():
        present(directory / name, data)
    added = []
    for name, data in maps.items():
        path = directory / name
        if present(path, data):
            continue
        fd, temporary = tempfile.mkstemp(prefix=".catalog-", dir=directory)
        try:
            with os.fdopen(fd, "wb") as staged:
                # This directory is private to diagnostics operators and the decoder.
                os.fchmod(staged.fileno(), 0o644)
                staged.write(data)
                staged.flush()
                os.fsync(staged.fileno())
            try:
                os.link(temporary, path)
            except FileExistsError:
                if not present(path, data):
                    raise
            else:
                added.append(name)
        finally:
            os.unlink(temporary)
    fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)
    return added


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--catalogs", type=Path, required=True,
                        help="existing private catalog directory used by the decoder")
    args = parser.parse_args()
    try:
        build_id, maps = prepare(args.build_dir)
        added = install(args.catalogs, maps)
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        print(error, file=sys.stderr)
        return 1
    print(json.dumps({"build_id": build_id, "catalogs": sorted(maps), "added": sorted(added)}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
