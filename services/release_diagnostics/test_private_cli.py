"""Explicit executable credential-input acceptance; no network context."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cli", required=True)
    a = p.parse_args()
    parent = Path(tempfile.gettempdir()).resolve()
    root = Path(tempfile.mkdtemp(prefix="release-cli-private-", dir=parent)).resolve()
    secret = "isolated-private-password-value"
    env = dict(os.environ)
    env.pop("SIMPLENOTE_PASSWORD", None)
    def run(arguments, stdin=None, expected=0):
        result = subprocess.run([a.cli] + arguments + ["--check-private-input"], input=stdin,
            text=True, capture_output=True, env=env)
        assert result.returncode == expected, result.stderr
        assert secret not in result.stdout + result.stderr
        if expected == 0:
            assert result.stdout.strip() == "PRIVATE_INPUT_PASS"
    try:
        path = root / "password"
        path.write_text(secret + "\n", encoding="utf-8")
        path.chmod(0o600)
        run(["--password-file", str(path)])
        run(["--password-stdin"], secret + "\n")
        run(["--password-stdin"], "", 3)
        if os.name != "nt":
            path.chmod(0o644)
            run(["--password-file", str(path)], expected=3)
        env["SIMPLENOTE_PASSWORD"] = secret
        run([])
        print("PASS release CLI private file/stdin/compat-env, empty/public file rejection, no secret output")
    finally:
        assert root.is_absolute() and root.parent == parent and root.name.startswith("release-cli-private-")
        shutil.rmtree(root)


if __name__ == "__main__":
    main()
