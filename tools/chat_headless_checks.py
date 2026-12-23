#!/usr/bin/env python3
"""Shared helpers for the desktop chat headless checks."""

from dataclasses import asdict, dataclass
import json
import os
from pathlib import Path
import platform
import signal
import subprocess

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_BUILD = ROOT / "build" / (
    "win64-ninja-msvc-debug" if platform.system() == "Windows" else "linux-x64-ninja-gcc-debug"
)


@dataclass
class Check:
    name: str
    status: str
    detail: str


def binary(build, directory, target, config):
    suffix = ".exe" if platform.system() == "Windows" else ""
    for relative in (Path(directory) / config, Path(directory)):
        candidate = build / relative / (target + suffix)
        if candidate.is_file():
            return candidate
    return None


def run(name, executable, target, command, build, timeout, env=None):
    if executable is None:
        return Check(name, "NOT_RUN", f"Build {target} in {build}")
    private_group = os.name == "posix"
    try:
        with subprocess.Popen(command, cwd=build, env=env, text=True, errors="replace",
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              start_new_session=private_group) as process:
            try:
                output, _ = process.communicate(timeout=timeout)
            except subprocess.TimeoutExpired:
                if private_group:
                    try:
                        os.killpg(process.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                else:
                    process.kill()
                process.communicate()
                return Check(name, "FAIL", f"Timed out after {timeout}s")
            code = process.returncode
    except OSError as error:
        return Check(name, "BLOCKED", str(error))
    status = "PASS" if code == 0 else "FAIL"
    return Check(name, status, output.strip() or f"Exit {code}")


def headless_checks(build, config, timeout):
    build = build.resolve()
    results = []
    for target in ("apptraverse_shared_sync_test", "apptraverse_shared_chat_ram_test"):
        executable = binary(build, "tests", target, config)
        results.append(run(target, executable, target, [str(executable)], build, timeout))

    return results


def exit_code(results):
    if any(row.status == "FAIL" for row in results):
        return 1
    if any(row.status != "PASS" for row in results):
        return 77
    return 0


def report(results, json_out):
    for row in results:
        print(f"[{row.status}] {row.name}: {row.detail}")
    if json_out is not None:
        json_out.parent.mkdir(parents=True, exist_ok=True)
        json_out.write_text(json.dumps([asdict(row) for row in results], indent=2),
                            encoding="utf-8")
