#!/usr/bin/env python3
"""Actual GTK scroll Events, cold restore, and USER-only import with dormant LOCAL."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("exe", type=Path)
    parser.add_argument("--profile-root", type=Path)
    args = parser.parse_args()
    root = args.profile_root or Path(tempfile.mkdtemp(prefix="apptraverse-gtk-scroll-"))
    root.mkdir(parents=True, exist_ok=True)
    a, b = root / "device-a", root / "imported-user"
    a.mkdir(); b.mkdir()

    def phase(profile, mode, marker=None):
        command = [str(args.exe.resolve()), "--state-dir", str(profile),
                   "--session-automation", mode]
        result = subprocess.run(command, capture_output=True, text=True, timeout=90)
        output = result.stdout + result.stderr
        (root / (mode + "-" + profile.name + ".log")).write_text(output)
        print(output, end="")
        assert result.returncode == 0, (command, result.returncode)
        assert (profile / "user.bin").is_file() and (profile / "local/user.bin").is_file()
        if marker:
            match = re.search(r"^" + marker + r" (\d+) (\d+) (-?\d+)$", output, re.MULTILINE)
            assert match, marker
            return tuple(map(int, match.groups()))

    saved = phase(a, "list_scroll_save", "WINDOW_CATALOG_GTK_SCROLL_SAVED")
    assert saved[1] > 0 and saved[2] == 8
    original_user = (a / "user.bin").read_bytes()
    cold = phase(a, "list_scroll_cold", "WINDOW_CATALOG_GTK_SCROLL_COLD")
    assert cold == saved
    assert (a / "user.bin").read_bytes() == original_user, "native scrolling/cold wrote portable USER"
    phase(b, "list_scroll_small")
    imported_user = (b / "user.bin").read_bytes()
    local = (a / "local/user.bin").read_bytes()
    shutil.copyfile(b / "user.bin", a / "user.bin")
    assert (a / "local/user.bin").read_bytes() == local, "USER transfer replaced recipient LOCAL"
    missing = phase(a, "list_scroll_missing_cold", "WINDOW_CATALOG_GTK_SCROLL_MISSING_PRESERVED")
    assert missing == (saved[0], saved[1], -1)
    assert (a / "user.bin").read_bytes() == imported_user, "missing-row fallback wrote portable USER"
    (a / "user.bin").write_bytes(original_user)
    returned = phase(a, "list_scroll_cold", "WINDOW_CATALOG_GTK_SCROLL_COLD")
    assert returned == saved, "dormant LOCAL anchor did not restore when its USER row returned"
    print("PASS GTK native scroll/offset, quiet selection/layout, cold restore, USER-only import and dormant LOCAL anchor")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
