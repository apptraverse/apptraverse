"""Process-level typed registration-supply packaging fixture; no real registration."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pack", required=True)
    parser.add_argument("--inspect", required=True)
    parser.add_argument("--assets", required=True)
    args = parser.parse_args()
    parent = Path(tempfile.gettempdir()).resolve()
    root = Path(tempfile.mkdtemp(prefix="shared-editor-deployment-", dir=parent)).resolve()
    assert root.is_absolute() and root.parent == parent and root.name.startswith("shared-editor-deployment-")
    first = "10000000-0000-0000-0000-000000000001"
    second = "10000000-0000-0000-0000-000000000002"
    config = root / "registration.json"
    store = root / "store"

    def settings(app, uid):
        config.write_text(json.dumps({"schema": 1, "application": app,
            "configured": True, "generation": 1, "parent_uid": uid}, separators=(",", ":")), encoding="utf-8")

    def pack(through, expected=0):
        result = subprocess.run([args.pack, "--store", str(store), "--assets", args.assets,
            "--through", str(through), "--registration-config", str(config)], capture_output=True, text=True)
        assert result.returncode == expected, result.stderr

    def inspect(release, uid):
        path = store / "apps/app-shared-editor/images" / ("R" + str(release)) / "supply.bin"
        subprocess.run([args.inspect, "--inspect-deployment", str(path), uid], check=True)
        return path.read_bytes()

    try:
        settings("foreign-app", first)
        pack(0, 2)
        assert not store.exists()
        settings("shared-editor", "00000000-0000-0000-0000-000000000000")
        pack(0, 2)
        settings("shared-editor", first)
        pack(0)
        original = inspect(0, first)
        settings("shared-editor", second)
        pack(1)
        assert inspect(0, first) == original
        newer = inspect(1, second)
        settings("shared-editor", first)
        pack(1)  # Retry never rewrites previously published immutable releases.
        assert inspect(1, second) == newer
        pack(2)
        newest = inspect(2, first)
        catalog_path = store / "apps/app-shared-editor/catalog.bin"
        catalog = catalog_path.read_bytes()
        pack(0)
        assert inspect(2, first) == newest and catalog_path.read_bytes() == catalog
        print("PASS registration metadata scope/UID validation, native supply, rotation/new release, immutable retry/through-prefix")
    finally:
        assert root.is_absolute() and root.parent == parent and root.name.startswith("shared-editor-deployment-")
        shutil.rmtree(root)


if __name__ == "__main__":
    main()
