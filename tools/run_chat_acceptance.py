#!/usr/bin/env python3
"""Report observed desktop headless checks and name the remaining platform runs."""

import argparse
from pathlib import Path
import platform

from chat_headless_checks import DEFAULT_BUILD, Check, headless_checks, exit_code, report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--config", default="Debug")
    parser.add_argument("--timeout-sec", type=int, default=120)
    parser.add_argument("--json-out", type=Path)
    parser.add_argument("--desktop-only", action="store_true")
    args = parser.parse_args()

    desktop = headless_checks(args.build_dir, args.config, args.timeout_sec)
    if args.desktop_only:
        report(desktop, args.json_out)
        return exit_code(desktop)
    system = platform.system()
    other_desktops = [name for name in ("Windows", "Linux", "macOS")
                      if name != system]
    other = [Check(name, "NOT_RUN", "Requires the appropriate native host and fixture")
             for name in other_desktops]
    other.extend([
        Check("Web", "NOT_RUN", "Run the browser's local peer fixture"),
        Check("Android", "NOT_RUN", "Run the device or emulator instrumentation"),
        Check("iOS", "NOT_RUN", "Run the SwiftUI device or simulator fixture"),
    ])
    report(desktop + other, args.json_out)
    return exit_code(desktop + other)


if __name__ == "__main__":
    raise SystemExit(main())
