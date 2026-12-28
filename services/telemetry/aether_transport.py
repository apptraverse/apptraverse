"""Linux SDK transport for AppTraverse Telemetry v1."""
import math
import os
import selectors
import subprocess
import time
from contextlib import contextmanager

from telemetry_sdk import MAX_FRAME, PROTOCOL, check_request, decode, valid_uid


@contextmanager
def link(executable, parent, profile, registration_port, role, registration_key=None):
    if not executable or not profile or not valid_uid(parent):
        raise ValueError("Aether requires an executable, profile and nonzero parent UID")
    if not isinstance(registration_port, int) or not 0 <= registration_port <= 65535:
        raise ValueError("invalid Aether registration port")
    with subprocess.Popen(
        [executable, parent, profile, role, str(registration_port), registration_key or "-"],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0,
    ) as process:
        try:
            yield process
        finally:
            process.stdin.close()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


def messages(process, timeout=None, idle_interval=None):
    """Read bounded lines without buffering ahead of the selector."""
    pending = bytearray()
    deadline = time.monotonic() + timeout if timeout is not None else None
    with selectors.DefaultSelector() as selector:
        selector.register(process.stdout, selectors.EVENT_READ)
        while True:
            remaining = None if deadline is None else max(0, deadline - time.monotonic())
            if remaining == 0:
                raise ValueError("Aether response timed out")
            wait = min(remaining, idle_interval) if idle_interval is not None else remaining
            if not selector.select(wait):
                if idle_interval is not None and time.monotonic() < deadline:
                    yield None
                    continue
                raise ValueError("Aether response timed out")
            chunk = os.read(process.stdout.fileno(), 4096)
            if not chunk:
                raise ValueError("Aether link exited")
            pending.extend(chunk)
            while (newline := pending.find(b"\n")) >= 0:
                line = bytes(pending[:newline])
                del pending[:newline + 1]
                if len(line) > 37 + MAX_FRAME * 2:
                    raise ValueError("invalid Aether link output")
                yield line
            if len(pending) > 37 + MAX_FRAME * 2:
                raise ValueError("invalid Aether link output")


def send(process, peer, frame, *, timeout=5):
    line = memoryview(peer.encode("ascii") + b" " + frame.hex().encode("ascii") + b"\n")
    pipe = process.stdin.fileno()
    os.set_blocking(pipe, False)
    deadline = time.monotonic() + timeout
    with selectors.DefaultSelector() as selector:
        selector.register(pipe, selectors.EVENT_WRITE)
        while line:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not selector.select(remaining):
                raise ValueError("Aether link input timed out")
            try:
                count = os.write(pipe, line)
            except BlockingIOError:
                continue
            line = line[count:]


def exchange(executable, parent, profile, service_uid, frame, *, registration_port=0, registration_key=None, timeout=45):
    """Return a correlated reply from the configured authenticated SDK peer."""
    with link(executable, parent, profile, registration_port, "client", registration_key) as process:
        return exchange_frame(process, service_uid, frame, timeout)


def exchange_frame(process, service_uid, frame, timeout, *, ready=False):
    if not math.isfinite(timeout) or timeout <= 0:
        raise ValueError("timeout must be a positive finite number")
    if not valid_uid(service_uid):
        raise ValueError("invalid service UID")
    original = decode(frame)
    check_request(original)
    if ready:
        send(process, service_uid, frame)
    for line in messages(process, timeout, idle_interval=3):
        if line is None:
            if ready:
                send(process, service_uid, frame)
            continue
        if line.startswith(b"UID "):
            ready = True
            send(process, service_uid, frame)
            continue
        source, _, payload = line.partition(b" ")
        if source != service_uid.encode("ascii"):
            continue
        try:
            value = decode(bytes.fromhex(payload.decode("ascii")))
        except (ValueError, RecursionError):
            continue
        if (isinstance(value, dict) and value.get("protocol") == PROTOCOL
                and value.get("request_id") == original["request_id"]
                and value.get("app") == original["app"]):
            return value
    raise ValueError("Aether link closed")
