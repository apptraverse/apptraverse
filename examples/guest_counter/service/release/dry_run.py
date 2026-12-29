"""Check packaging and the real Hosting CLI against a local protocol fixture."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SDK = Path(sys.argv[1]).resolve()
RUNTIME = Path(sys.argv[2]).resolve()
APP = "demo-b8d37331c3af46769ae8ab5ef53acd61"


def run(folder, tool, *arguments):
    result = subprocess.run([sys.executable, "-B", SDK / "tools" / tool, *arguments],
                            cwd=folder, check=True, capture_output=True, text=True)
    return json.loads(result.stdout)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("sdk", type=Path)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("worker", type=Path)
    parser.add_argument("--client", type=Path)
    args = parser.parse_args()
    sys.path.insert(0, str(RUNTIME / "services/update_lifecycle"))
    from managed_publication import artifact_sizes, validate_executable
    validate_executable(args.worker)
    manifest = HERE / ("manifest-with-client.json" if args.client else "manifest.json")
    with tempfile.TemporaryDirectory(dir=HERE) as temp:
        folder = Path(temp)
        shutil.copyfile(args.worker, folder / "counter_managed")
        if args.client:
            shutil.copyfile(args.client, folder / "GuestCounter.exe")
        receipt = run(folder, "publish_managed_shared_node.py", "--app", APP, "--manifest",
                      manifest, "--artifacts", folder, "--prepare-envelope", "worker.pkg")
        envelope = (folder / "worker.pkg").read_bytes()
        header_size = int.from_bytes(envelope[:4], "little")
        header = json.loads(envelope[4:4 + header_size])
        sizes = artifact_sizes(header, 128 * 1024**2)
        if not header["sharedNode"]["alwaysOn"] or header["sharedNode"]["stateStorage"] != "ipc":
            raise ValueError("incorrect managed mode")
        if len(envelope) > 128 * 1024**2 or not 0 < header_size <= 16 * 1024:
            raise ValueError("envelope exceeds Hosting limits")
        digest = hashlib.sha256(envelope).hexdigest()
        if receipt != {"application": APP, "release": header["release"], "sha256": digest}:
            raise ValueError("wrong package receipt")
        offset = 4 + header_size
        for name, size in sizes.items():
            if envelope[offset:offset + size] != (folder / name).read_bytes():
                raise ValueError("artifact mismatch")
            offset += size
        if offset != len(envelope):
            raise ValueError("unexpected envelope bytes")
        print(json.dumps({"artifacts": sizes, "envelope_bytes": offset, "sha256": digest}))
        gateway = folder / "gateway"
        if sys.platform == "win32":
            gateway = gateway.with_suffix(".cmd")
            gateway.write_text(f'@echo off\n"{sys.executable}" -B "{HERE / "gateway.py"}" %*\n')
        else:
            gateway.write_text((HERE / "gateway.py").read_text(encoding="utf8"), encoding="utf8")
            gateway.chmod(0o700)
        options = ("--gateway", gateway, "--profile", "offline", "--root-uid",
                   "11111111-1111-1111-1111-111111111111", "--service-uid",
                   "22222222-2222-2222-2222-222222222222", "--app", APP)
        tool = "managed_hosting/hosting.py"
        uploaded = run(folder, tool, *options, "upload", "worker.pkg")
        deployed = run(folder, tool, *options, "deploy", uploaded["version"], "--instances", "1")
        status = run(folder, tool, *options, "status", deployed["deployment"])
        if status["service_uid"] != "33333333-3333-4333-8333-333333333333":
            raise ValueError("wrong application service UID")
        if status["version"] != "v-" + digest[:62] or status["deployment"] != deployed["deployment"]:
            raise ValueError("wrong status receipt")
        print(json.dumps({"mode": "offline fixture", "commands": ["upload", "deploy", "status"],
                          "version": status["version"], "instances": status["desired"]}))


if __name__ == "__main__":
    main()
