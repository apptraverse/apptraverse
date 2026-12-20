#!/usr/bin/env python3
"""Run the supported desktop chat checks with local peers."""

import argparse
from dataclasses import asdict, dataclass
import json
import os
from pathlib import Path
import platform
import shutil
import signal
import subprocess
import tempfile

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


def desktop_checks(build, config, timeout):
    build = build.resolve()
    results = []
    for target in ("apptraverse_shared_sync_test", "apptraverse_shared_chat_ram_test"):
        executable = binary(build, "tests", target, config)
        results.append(run(target, executable, target, [str(executable)], build, timeout))

    system = platform.system()
    if system == "Windows":
        target = "apptraverse_shared_chat_win32_local_test"
        directory = "examples/shared_node_chat"
    elif system == "Linux":
        target = "apptraverse_shared_chat_linux_native_test"
        directory = "examples/shared_node_chat/linux"
    else:
        return results + [Check("native desktop", "NOT_RUN",
                                f"Use the dedicated {system} runner")]

    executable = binary(build, directory, target, config)
    if not executable:
        return results + [Check(target, "NOT_RUN", f"Build {target} in {build}")]
    with tempfile.TemporaryDirectory(prefix="shared-chat-smoke-") as path:
        command = [str(executable), str(Path(path) / "profile")]
        env = os.environ.copy()
        env.pop("APPTRAVERSE_PUSH_SERVICE_UID", None)
        if system == "Linux":
            tools = ("dbus-run-session", "openbox", "xvfb-run", "xdotool")
            missing = [name for name in tools if shutil.which(name) is None]
            if missing:
                detail = "Missing native fixture dependencies: " + ", ".join(missing)
                return results + [Check(target, "BLOCKED", detail)]
            env["GDK_BACKEND"] = "x11"
            command = [
                "dbus-run-session", "--", "xvfb-run", "-a", "-s", "-screen 0 1280x850x24",
                "sh", "-c",
                'openbox >"$3" 2>&1 & wm=$!; trap \'kill "$wm" 2>/dev/null || true\' EXIT; "$1" "$2"',
                "fixture", *command, str(Path(path) / "openbox.log"),
            ]
        results.append(run(target, executable, target, command, build, timeout, env))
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--config", default="Debug")
    parser.add_argument("--timeout-sec", type=int, default=120)
    parser.add_argument("--json-out", type=Path)
    args = parser.parse_args()
    results = desktop_checks(args.build_dir, args.config, args.timeout_sec)
    report(results, args.json_out)
    return exit_code(results)


if __name__ == "__main__":
    raise SystemExit(main())
