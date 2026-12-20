#!/usr/bin/env python3
"""Check real AppKit zoom, LOCAL cold replay and the saved normal rectangle."""
import argparse
import asyncio
import json
from pathlib import Path
from run_shared_chat_macos_local import NativeChat


def close_frame(actual, expected):
    return len(actual) == 4 and all(abs(a - b) <= 2 for a, b in zip(actual, expected))


async def main(args):
    args.out.mkdir(parents=True, exist_ok=True)
    profile = args.out / "zoom-host"
    if profile.exists():
        raise RuntimeError("Zoom acceptance requires a fresh private output/profile")
    async with NativeChat(args, "host", "zoom-host") as app:
        await app.wait("zoom fixture ready", lambda s: s.get("ready") and "window_frame" in s)
        initial = app.state["window_frame"]
        await app.command("normal-frame")
        await app.wait("normal frame changed", lambda s: s.get("window_frame", initial) != initial
                       and s.get("native_zoomed") is False and s.get("windowMaximized") is False)
        normal = app.state["window_frame"]
        await app.command("zoom")
        await app.wait("native zoom published to LOCAL", lambda s:
                       s.get("native_zoomed") is True and s.get("windowMaximized") is True)
        await app.command("checkpoint")
        await app.wait("zoom checkpoint", lambda _: app.checkpoint == "PASS")
        assert (profile / "local" / "user.bin").stat().st_size > 0
        (args.out / "zoomed.json").write_text(json.dumps(app.state, indent=2) + "\n")
    async with NativeChat(args, "host", "zoom-host") as app:
        await app.wait("cold native zoom replay", lambda s:
                       s.get("native_zoomed") is True and s.get("windowMaximized") is True)
        await app.command("zoom")
        await app.wait("unzoom restores saved normal frame", lambda s:
                       s.get("native_zoomed") is False and s.get("windowMaximized") is False
                       and close_frame(s.get("window_frame", []), normal))
        await app.command("checkpoint")
        await app.wait("unzoom checkpoint", lambda _: app.checkpoint == "PASS")
        (args.out / "unzoomed.json").write_text(json.dumps(app.state, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--timeout", type=float, default=90)
    asyncio.run(main(parser.parse_args()))
