#!/usr/bin/env python3
"""Exercise the native SharedNode Chat fixture with private, temporary profiles."""

import argparse
import asyncio
from collections import Counter
import json
import os
from pathlib import Path
import shutil


HOST_ID = "00000000-0000-4000-8000-000000000001"
PROBE = "fixture UI: Привет 🌍 你好"
REPLY = "fixture peer: Здравствуйте 🌎 世界"
DRAFT = "fixture unsent draft"


class NativeChat:
    def __init__(self, args, role, profile_name=None, light_environment=False):
        self.executable = args.exe
        self.out = args.out
        self.timeout = args.timeout
        self.role = role
        self.profile = self.out / (profile_name or role)
        self.light_environment = light_environment
        self.state = {}

    async def __aenter__(self):
        environment = os.environ.copy()
        environment.pop("APPTRAVERSE_PUSH_SERVICE_UID", None)
        if self.light_environment:
            environment["APPTRAVERSE_CHAT_ACCEPTANCE_APPEARANCE"] = "light"
        self.process = await asyncio.create_subprocess_exec(
            self.executable, f"--{self.role}", "--load-only", "--profile",
            self.profile, "--name", f"Fixture {self.role}",
            stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.STDOUT, env=environment,
        )
        self.reader = asyncio.create_task(self.read())
        return self

    async def __aexit__(self, exc_type, *_):
        try:
            if self.process.returncode is None:
                await self.command("quit")
            status = await asyncio.wait_for(self.process.wait(), 90)
            if exc_type is None and status != 0:
                raise RuntimeError(f"Native fixture exited {status}")
        finally:
            if self.process.returncode is None:
                self.process.kill()
                await self.process.wait()
            await self.reader

    async def read(self):
        path = self.out / f"{self.profile.name}-{self.process.pid}.log"
        with path.open("w", encoding="utf-8", buffering=1) as log:
            async for data in self.process.stdout:
                line = data.decode("utf-8", errors="replace")
                log.write(line)
                if line.startswith("CHATUI "):
                    self.state = json.loads(line[7:])

    async def command(self, action, **values):
        wire = json.dumps(dict(action=action, **values), ensure_ascii=False)
        self.process.stdin.write((wire + "\n").encode())
        await self.process.stdin.drain()

    async def wait(self, label, condition):
        loop = asyncio.get_running_loop()
        next_snapshot = loop.time()
        async with asyncio.timeout(self.timeout):
            while not condition(self.state):
                if self.process.returncode is not None:
                    raise RuntimeError(f"{label}: fixture exited {self.process.returncode}")
                if loop.time() >= next_snapshot:
                    await self.command("snapshot")
                    next_snapshot = loop.time() + 1
                try:
                    await asyncio.sleep(0.10)
                except asyncio.CancelledError:
                    print(f"{label}: last native state {self.state}", flush=True)
                    raise
        print(f"PASS {label}", flush=True)

    async def capture(self, name, screenshot):
        (self.out / f"{name}.json").write_text(
            json.dumps(self.state, ensure_ascii=False, indent=2) + "\n",
            encoding="utf-8",
        )
        if screenshot:
            path = self.out / f"{name}.png"
            await self.command("screenshot", path=str(path))
            await self.wait(f"{name} native screenshot", lambda _: path.exists())

    def verify_local_profile(self):
        assert (self.profile / "local" / "user.bin").stat().st_size > 0
        for path in ("user.bin", "transport/user.bin", "transport/sdk"):
            assert not (self.profile / path).exists(), path


def controls(state, role):
    host_ids = {"chat.uid", "chat.copy"}
    client_ids = {"chat.invite", "chat.join"}
    shared_ids = {"chat.participants", "chat.messages", "chat.input", "chat.send", "chat.status"}
    expected = (host_ids if role == "host" else client_ids) | shared_ids
    all_ids = host_ids | client_ids | shared_ids
    nodes = state["accessibility_content"]
    content_ids = Counter(node["id"] for node in nodes if node["id"] in all_ids)
    assert content_ids == Counter(expected), (content_ids, expected)
    visible_windows = state["accessibility_windows"]
    assert len(visible_windows) == 1, visible_windows
    whole_window = Counter(node["id"] for node in visible_windows[0]["controls"]
                           if node["id"] in all_ids)
    assert whole_window == content_ids, (whole_window, content_ids)
    return {node["id"]: node["frame"] for node in nodes}


def verify_composition(state, role):
    frames = controls(state, role)
    assert state["accessibility_windows"][0]["title"] == state["title"]
    label_indexes = (1, 3, 5, 6, 7) if role == "host" else (2, 4, 5, 6, 7)
    for index in label_indexes:
        label = state["labels"][index]
        assert label in state["visible_strings"], label
    room = frames["chat.copy" if role == "host" else "chat.join"]
    people, history, field, send, status = tuple(frames["chat." + name] for name in
                                                  ("participants", "messages", "input", "send", "status"))
    assert all(width > 0 and height > 0 for _, _, width, height in
               (room, people, history, field, send, status)), frames
    assert room[1] > history[1] > field[1] > status[1], frames
    assert people[0] < history[0] and history[0] <= field[0] < send[0], frames
    print(f"PASS {role} composition, labels and control ownership", flush=True)


def draft_text(state):
    return next((control["text"] for control in state.get("controls", [])
                 if control["id"] == 107), None)


def draft_is_visible(state):
    return draft_text(state) == DRAFT and DRAFT in state.get("visible_strings", [])


async def main(args):
    if args.exe.name != "apptraverse_shared_chat_macos_local_acceptance":
        raise RuntimeError("Expected the local macOS acceptance executable")
    args.out.mkdir(parents=True, exist_ok=False)
    if args.record_only:
        for role in ("client", "host"):
            async with NativeChat(args, role) as chat:
                await chat.wait(f"{role} initial native window", lambda state:
                                state.get("ready") and state.get("window_frame"))
                await chat.capture(f"{role}-baseline", args.screenshots)
        return

    async with NativeChat(args, "client") as client:
        await client.wait("client with Join and disabled Send before entry",
                          lambda state: state.get("ready") and state.get("join_enabled")
                          and not state.get("send_enabled"))
        await client.capture("client-before-join", args.screenshots)
        client_before_join = client.state
        await client.command("join", text=HOST_ID)
        await client.wait("native Join admits the in-process peer", lambda state:
                          state.get("in_room") and state.get("send_enabled")
                          and not state.get("join_enabled") and len(state["participants"]) == 2)
        await client.command("send", text=PROBE)
        await client.wait("native conversation renders outbound Unicode and inbound reply", lambda state:
                          all(any(text in entry for entry in state.get("visible_strings", []))
                              for text in (PROBE, REPLY)))
        await client.capture("client-conversation", args.screenshots)
        messages = client.state["messages"]
        await client.command("draft", text=DRAFT)
        await client.wait("native input renders the unsent model draft", draft_is_visible)
        await client.command("hide")
        await client.wait("AppKit hides the fixture application", lambda state: state.get("application_hidden"))
        await client.command("show")
        await client.wait("native draft and conversation survive hide and unhide", lambda state:
                          state.get("application_hidden") is False and draft_is_visible(state)
                          and state.get("messages") == messages)
        await client.capture("client-draft-after-unhide", args.screenshots)

    async with NativeChat(args, "host") as host:
        await host.wait("host with Copy and Send", lambda state: state.get("in_room")
                        and state.get("role_ready") and state.get("send_enabled"))
        await host.capture("host-room", args.screenshots)
        host_room = host.state
        if args.copy:
            await host.command("copy")
            await host.wait("native Copy receives clipboard feedback", lambda state:
                            state.get("status") in ("Aether ID copied", "Aether ID скопирован"))
        await host.command("appearance", mode="dark")
        await host.command("snapshot")
        await host.wait("dark native appearance", lambda state: state.get("dark_appearance"))
        await host.capture("host-dark", args.screenshots)
        before = host.state["window_frame"]
        await host.command("resize")
        await host.wait("native resize", lambda state: state["window_frame"][2] > before[2] + 20)
        resized = host.state["window_frame"]
        await host.capture("host-resized", args.screenshots)
    host.verify_local_profile()
    client.verify_local_profile()

    async with NativeChat(args, "host") as restarted:
        await restarted.wait("cold reopen restores native window frame", lambda state:
                             state.get("ready") and all(abs(a - b) <= 3 for a, b in
                                 zip(state.get("window_frame", (0, 0, 0, 0)), resized)))
        await restarted.capture("host-cold-reopen", args.screenshots)
    async with NativeChat(args, "client") as restarted:
        await restarted.wait("cold client starts with an empty draft and conversation", lambda state:
                             state.get("ready") and state.get("join_enabled")
                             and not state["in_room"] and not state["messages"]
                             and draft_text(state) == "" and DRAFT not in state.get("visible_strings", []))
        await restarted.capture("client-cold-empty", args.screenshots)
    restarted.verify_local_profile()

    if args.local_seed_profile:
        source = args.local_seed_profile / "local" / "user.bin"
        seeded = NativeChat(args, "client", profile_name="dark-local-seed",
                            light_environment=True)
        local = seeded.profile / "local"
        local.mkdir(parents=True)
        shutil.copyfile(source, local / "user.bin")
        async with seeded:
            await seeded.wait("cold native window applies restored dark LOCAL over light baseline",
                              lambda state: state.get("theme") == 2 and state.get("dark_appearance")
                              and state.get("application_dark_appearance") is False)
            await seeded.capture("restored-dark-local", args.screenshots)

    verify_composition(client_before_join, "client")
    verify_composition(host_room, "host")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=lambda path: Path(path).resolve(), required=True)
    parser.add_argument("--out", type=lambda path: Path(path).resolve(), required=True)
    parser.add_argument("--screenshots", action="store_true")
    parser.add_argument("--record-only", action="store_true")
    parser.add_argument("--timeout", type=int, default=120, metavar="SECONDS",
                        help="Time per native observation on a loaded host (default: 120)")
    parser.add_argument("--local-seed-profile", type=lambda path: Path(path).resolve())
    parser.add_argument("--copy", action="store_true", help="Write the synthetic host ID to the system clipboard")
    args = parser.parse_args()
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    asyncio.run(main(args))
