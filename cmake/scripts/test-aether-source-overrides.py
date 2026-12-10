#!/usr/bin/env python3
"""Check the real default/x86 patch chain and CMake source guards offline.

Reads existing Git object databases; all archives, CMake scripts and evidence
are written to a fresh directory under .artifacts. No build/cache is reconfigured.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile


def tree_digest(tree: Path) -> str:
    digest = hashlib.sha256()
    for path in sorted(tree.rglob("*")):
        if path.is_file():
            digest.update(path.relative_to(tree).as_posix().encode("utf-8") + b"\0")
            digest.update(hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-git-dir", type=Path, required=True)
    parser.add_argument("--x86-source-git-dir", type=Path, required=True)
    parser.add_argument("--bash", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    out = root / ".artifacts" / "aether-source-overrides" / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    out.mkdir(parents=True, exist_ok=False)
    bash = args.bash or (Path(r"C:\Program Files\Git\bin\bash.exe") if sys.platform == "win32" else Path(shutil.which("bash") or "bash"))
    env = dict(os.environ, PYTHON=Path(sys.executable).as_posix())
    log = out / "checks.jsonl"
    checked = 0

    def run(command: list[str], expected: int = 0, contains: str = "") -> str:
        nonlocal checked
        result = subprocess.run(command, cwd=out, env=env, capture_output=True, text=True)
        output = result.stdout + result.stderr
        with log.open("a", encoding="utf-8") as stream:
            stream.write(json.dumps(dict(command=command, exit_code=result.returncode, output=output)) + "\n")
        if (result.returncode != 0) != (expected != 0) or contains not in output:
            raise RuntimeError(f"Unexpected command result: {command}\n{output}")
        checked += 1
        return output

    harness = out / "inspect.cmake"
    harness.write_text(
        f'include([=[{root.as_posix()}/cmake/aether_version.cmake]=])\n'
        'file(WRITE "${OUTPUT}" "${APPTRAVERSE_AETHER_OBJECTS_GIT_TAG}\\n${CPM_aether-objects_SOURCE}\\n${FETCHCONTENT_SOURCE_DIR_AETHER-OBJECTS}\\n${APPTRAVERSE_AETHER_OBJECTS_PATCHES}\\n")\n',
        encoding="utf-8")
    results = {}
    for variant, git_dir in (("default", args.source_git_dir), ("x86", args.x86_source_git_dir)):
        variant_out = out / variant
        run([str(bash), (root / "cmake/scripts/verify-aether-patch-chain.sh").as_posix(),
             "--variant", variant, "--source-git-dir", git_dir.resolve().as_posix(),
             "--output-root", variant_out.as_posix()], contains="full patch chain OK")
        manifests = list(variant_out.glob("*/result.json"))
        if len(manifests) != 1:
            raise RuntimeError("Expected exactly one verifier result")
        metadata = json.loads(manifests[0].read_text(encoding="utf-8"))
        if metadata["result"] != "PASS" or metadata["variant"] != variant:
            raise RuntimeError("Wrong verified variant")
        patched = Path(metadata["tree"]).resolve()
        pristine = out / f"{variant}-pristine"
        pristine.mkdir()
        with tarfile.open(manifests[0].parent / "pristine.tar") as archive:
            for entry in archive.getmembers():
                if not (pristine / entry.name).resolve().is_relative_to(pristine):
                    raise RuntimeError("Archive path escapes snapshot")
            archive.extractall(pristine)
        baseline = {str(path): tree_digest(path) for path in (patched, pristine)}
        result_file = out / f"{variant}-selection.txt"
        prefix = ["cmake", f"-DOUTPUT={result_file.as_posix()}",
                  f"-DAPPTRAVERSE_CHAT_IPV4_MINIMUM={'ON' if variant == 'x86' else 'OFF'}"]

        def check(defines: list[str], expected: int = 0, error: str = "") -> list[str]:
            run([*prefix, *defines, "-P", str(harness)], expected, error)
            return result_file.read_text(encoding="utf-8").splitlines() if not expected else []

        selected = check([])
        if selected[0] != metadata["pin"] or not selected[3].endswith("obj-id-thread-safe-v1.patch"):
            raise RuntimeError("CMake and Bash verifier selected different pin/patches")
        cpm = "-DCPM_aether-objects_SOURCE="
        fetch = "-DFETCHCONTENT_SOURCE_DIR_AETHER-OBJECTS="
        for defines in ([cpm + patched.as_posix()], [fetch + patched.as_posix()],
                        [cpm + patched.as_posix(), fetch + (patched / "src/..").as_posix()]):
            selected = check(defines)
            if selected[0] != metadata["pin"] or selected[1:3] != [patched.as_posix()] * 2 or selected[3]:
                raise RuntimeError("Prepared source not normalized/selected without repatching")
        for override in (cpm, fetch):
            check([override + pristine.as_posix()], 1, "obj-id-thread-safe-v1")
        check([cpm + patched.as_posix(), fetch + pristine.as_posix()], 1, "same caller-owned directory")
        for path in (patched, pristine):
            if tree_digest(path) != baseline[str(path)]:
                raise RuntimeError("Validation modified caller-owned source")
        results[variant] = dict(pin=metadata["pin"], patched=str(patched), pristine=str(pristine))
    if results["default"]["pin"] == results["x86"]["pin"]:
        raise RuntimeError("Default/x86 pins were not distinguished")
    (out / "result.json").write_text(json.dumps(dict(result="PASS", checks=checked, variants=results), indent=2) + "\n", encoding="utf-8")
    print(f"PASS {checked} commands: Bash default/x86 + CMake CPM/FetchContent/combined/pristine/mismatch; snapshots unchanged\nEvidence: {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
