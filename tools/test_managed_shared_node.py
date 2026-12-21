"""Run a native checkpoint and offline-client smoke test for the managed chat."""

import argparse
from collections import defaultdict, deque
from pathlib import Path
import os
import select
import struct
import subprocess
import tempfile
import time


HOST, ALICE, BOB = (f"00000000-0000-0000-0000-{i:012d}".encode() for i in (1, 2, 3))
UINT = struct.Struct("<I")
REVISION = struct.Struct("<Q")
STATE_IPC = "APPTRAVERSE_MANAGED_STATE_IPC"


def frame(body):
    return UINT.pack(len(body)) + body


def read_exactly(stream, size):
    result = bytearray()
    deadline = time.monotonic() + 10
    while len(result) < size:
        ready, _, _ = select.select([stream], [], [], max(0, deadline - time.monotonic()))
        if not ready:
            raise TimeoutError("Managed worker reply timed out")
        chunk = os.read(stream.fileno(), size - len(result))
        if not chunk:
            raise EOFError("Managed worker closed its reply pipe")
        result.extend(chunk)
    return bytes(result)


class Worker:
    def __init__(self, executable, work, uid, inbox, checkpoint, args, *, state_ipc=True):
        self.uid = uid
        self.inbox = inbox
        self.checkpoint = checkpoint
        self.state_ipc = state_ipc
        self.revision = 0
        self.log = work.with_suffix(".log")
        env = {**os.environ, "APPTRAVERSE_MANAGED_WORK": str(work)}
        if state_ipc:
            env[STATE_IPC] = "1"
            work.write_text("The managed worker has no writable work directory.\n", encoding="utf-8")
        else:
            env.pop(STATE_IPC, None)
        with self.log.open("wb") as stderr:
            self.process = subprocess.Popen(
                [executable, *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=stderr, env=env,
            )

    def __enter__(self):
        try:
            self.request(b"I" + self.uid + self.checkpoint, b"R")
        except BaseException:
            self.__exit__(None, None, None)
            raise
        return self

    def __exit__(self, *_):
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait(timeout=5)
        self.process.stdin.close()
        self.process.stdout.close()

    def request(self, body, response=b"C", *, commit=True):
        self.process.stdin.write(frame(body))
        self.process.stdin.flush()
        size, = UINT.unpack(read_exactly(self.process.stdout, UINT.size))
        assert 5 <= size <= 40 * 1024 * 1024
        reply = read_exactly(self.process.stdout, size)
        assert reply[:1] == response
        state_size, = UINT.unpack_from(reply, 1)
        assert 0 < state_size <= 32 * 1024 * 1024
        offset = 5 + state_size
        assert offset <= len(reply)
        self.checkpoint = reply[5:offset]
        if response == b"R":
            assert offset == len(reply), "Worker made outgoing packets available before activation"
        while offset < len(reply):
            target = reply[offset:offset + 36]
            amount, = UINT.unpack_from(reply, offset + 36)
            offset += 40
            assert 0 < amount <= 1024 * 1024 and offset + amount <= len(reply)
            # Each client only has a route to the trusted managed room.
            if self.uid == HOST or target == HOST:
                self.inbox[target].append((self.uid, reply[offset:offset + amount]))
            offset += amount
        self.revision += 1
        if self.state_ipc and commit:
            self.confirm(self.revision)

    def confirm(self, revision):
        self.process.stdin.write(frame(b"A" + REVISION.pack(revision)))
        self.process.stdin.flush()

    def tick(self):
        pending = self.inbox[self.uid]
        for _ in range(len(pending)):
            source, packet = pending.popleft()
            self.request(b"D" + source + packet)
        self.request(b"T")

    def stop(self):
        self.request(b"Q")
        assert self.process.wait(timeout=5) == 0, self.log.read_text()
        return self.checkpoint


def drive_until(host, client, *lines):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        host.tick()
        client.tick()
        transcript = client.log.read_text()
        if all(line in transcript for line in lines):
            return
    raise AssertionError(client.log.read_text())


def run(executable, directory, upgraded=None, legacy=None):
    inbox = defaultdict(deque)

    def launch(name, uid, state=b"", *args, binary=None):
        return Worker(binary or executable, directory / name, uid, inbox, state, args,
                      state_ipc=legacy is None or binary != legacy)

    with launch("host-first", HOST, binary=legacy) as host:
        with launch("alice-first", ALICE, b"", "--join", HOST.decode(),
                    "--name", "Alice", "--send", "Hello Bob", binary=legacy) as alice:
            drive_until(host, alice, "CHAT_SENT")
            alice_state = alice.stop()
            host.tick()
        host_state = host.stop()

    reaction = ("--react-to", "Hello Bob", "--reaction", "like") if upgraded else ()
    reaction_sent = ("CHAT_REACTION_SENT",) if upgraded else ()
    legacy_reaction = ('"Liked a message [',) if upgraded else ()
    with launch("host-restored", HOST, host_state, binary=legacy or upgraded) as host:
        with launch("bob", BOB, b"", "--join", HOST.decode(), "--name", "Bob",
                    "--send", "Hello Alice", *reaction, binary=upgraded) as bob:
            drive_until(host, bob, '"Hello Bob"', "CHAT_SENT", *reaction_sent)
            bob.stop()
            host.tick()
        host_state = host.stop()
        inbox[ALICE].clear()  # Lose transport buffers while Alice is offline.
    with launch("host-after-bob", HOST, host_state, binary=upgraded) as host:
        with launch("alice-restored", ALICE, alice_state, "--join", HOST.decode(),
                    "--name", "Alice") as alice:
            drive_until(host, alice, f'CHAT_MESSAGE "{BOB.decode()}" "Hello Alice"', *legacy_reaction)
            alice_state = alice.stop()
        if upgraded:
            with launch("alice-upgraded", ALICE, alice_state, "--join", HOST.decode(),
                        "--name", "Alice", binary=upgraded) as alice:
                drive_until(host, alice, f'CHAT_REACTION "{BOB.decode()}" "Hello Bob" "like"')
                alice.stop()
        host_state = host.stop()

    wrong_uid = subprocess.run(
        [executable], input=frame(b"I" + BOB + host_state), capture_output=True, timeout=10,
        env={**os.environ, "APPTRAVERSE_MANAGED_WORK": str(directory / "wrong-uid")},
    )
    assert wrong_uid.returncode != 0 and not wrong_uid.stdout, wrong_uid

    with launch("wrong-receipt", HOST, host_state) as host:
        host.request(b"T", commit=False)
        host.confirm(host.revision + 1)
        assert host.process.wait(timeout=5) != 0, host.log.read_text()

    with Worker(executable, directory / "legacy-transport", HOST, inbox, host_state, (),
                state_ipc=False) as host:
        host.stop()
    assert not (directory / "legacy-transport").exists()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("--worker-v2", type=Path, help="also test the compatible chat upgrade and reaction")
    parser.add_argument("--legacy-worker", type=Path, help="prepare the old room and client checkpoints with a pre-relay binary")
    arguments = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="managed-chat-test-") as directory:
        upgraded = arguments.worker_v2.resolve(strict=True) if arguments.worker_v2 else None
        legacy = arguments.legacy_worker.resolve(strict=True) if arguments.legacy_worker else None
        run(arguments.worker.resolve(strict=True), Path(directory), upgraded, legacy)
    print("Managed chat restore, disjoint clients, UID binding, and state IPC receipts passed")
    if upgraded:
        print("Managed chat v2 upgrade, v1 readback, and v2 reaction passed")
    if legacy:
        print("Managed chat recovered retained messages from pre-relay room and client checkpoints")
