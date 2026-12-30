"""Exercise the real worker over the Hosting protocol with isolated identities."""
import asyncio
import hashlib
import sqlite3
import sys
import tempfile
import time
import uuid
from pathlib import Path

from counter_accounts import exchange
from protocol import Session


def uid():
    return str(uuid.uuid4())


class Fixture:
    def __init__(self, directory):
        self.endpoint = uid()
        self.config = {"database": str(directory / "accounts.sqlite"), "service_uid": self.endpoint}
        self.db = sqlite3.connect(self.config["database"])
        self.db.execute("""CREATE TABLE guest_logins(
            ticket TEXT PRIMARY KEY, uid TEXT, profile TEXT, expires INTEGER, used INTEGER)""")
        self.state = b""
        self.hosts = {}
        self.outgoing = []

    async def start(self):
        process = await asyncio.create_subprocess_exec(
            sys.argv[1], stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
        self.session = Session(process, 15, state_ipc=True)
        await self.turn(b"I", self.endpoint.encode() + self.state)

    async def turn(self, op=b"T", data=b""):
        session = self.session
        self.state, packets = await session.exchange(op, data, b"R" if op == b"I" else b"C")
        self.outgoing.extend(packets)
        for key in session.channels:
            session.bindings[key] = (self.hosts.setdefault(key, uid()), "R")
        if session.account:
            session.profile = await exchange(self.config, self.endpoint, *session.account)
        await session.confirm_commit()

    async def request(self, peer, message):
        self.outgoing.clear()
        await self.turn(b"D", peer.encode() + b"GC2 " + message.encode())
        # A newly bound UID is followed by explicit inbox rules and a receipt.
        await self.turn()
        await self.turn()
        await self.turn()
        return [payload.decode()[4:] for key, to, payload in self.outgoing if not key and to == peer]

    async def register(self, *peers):
        for peer in peers:
            await self.turn(b"E", self.endpoint.encode() + b"0 child " + peer.encode())

    async def ready(self, peer, room):
        await self.request(peer, "ready " + room[5:])
        assert any(key and to == peer for key, to, _ in self.outgoing)

    async def stop(self):
        await self.turn(b"Q")
        await self.session.close()
        assert self.session.process.returncode == 0

    def ticket(self, peer, profile, ttl=120):
        code = uuid.uuid4().hex + uuid.uuid4().hex
        with self.db:
            self.db.execute("INSERT INTO guest_logins VALUES(?,?,?,?,0)",
                            (hashlib.sha256(code.encode()).hexdigest(), peer, profile,
                             int(time.time()) + ttl))
        return code


async def run(f):
    a, b, c, d, e, g = [uid() for _ in range(6)]
    await f.start()
    assert await f.request(b, "join " + a) == ["denied"]
    await f.register(a, b, c, d, e, g)
    assert await f.request(b, "join " + b) == ["denied"]
    first, = await f.request(a, "share")
    assert first.startswith("room ")
    await f.ready(a, first)
    assert await f.request(a, "share") == [first]
    assert len(f.session.channels) == 1
    assert any(not key and to == a and payload == b"GC2 " + first.encode()
               for key, to, payload in f.outgoing)
    assert await f.request(b, "join " + a) == [first]
    await f.ready(b, first)
    third, fourth = uid(), uid()
    await f.register(third, fourth)
    for peer, target in [(third, b), (fourth, a)]:
        assert await f.request(peer, "join " + target) == [first]
        await f.ready(peer, first)
    key, = f.session.channels
    participants = {a, b, third, fourth, first.split()[1]}
    assert set(f.session.rules[key]) == participants
    for receiver, senders in f.session.rules[key].items():
        assert set(senders) == participants - {receiver}
    print("PASS four members, one SharedNode and all five inbox rule sets")
    second, = await f.request(d, "join " + c)
    assert second.startswith("room ") and first.split()[1] != second.split()[1]
    await f.ready(c, second)
    await f.ready(d, second)
    assert {frozenset(m) for m in f.session.channels.values()} == {
        frozenset((a, b, third, fourth)), frozenset((c, d))}
    assert await f.request(d, "prepare-leave " + first[5:] + " 1") == ["denied"]
    await f.stop()
    await f.start()
    assert await f.request(a, "resume") == [first]
    assert await f.request(c, "resume") == [second]
    print("PASS two independent SharedNodes, stable UIDs and checkpoint restart")
    address = first[5:]
    assert await f.request(b, "prepare-leave " + address + " 24") == ["prepared " + address + " 24"]
    request = "leave " + address + " 0 24"
    left = "left " + address + " 24"
    assert await f.request(b, request) == [left]
    assert await f.request(b, request) == [left]
    assert await f.request(b, "resume") == ["idle"]
    assert await f.request(a, "resume") == [first]
    print("PASS leave, duplicate delivery and revocation")
    code = f.ticket(e, "test-profile")
    assert await f.request(g, "login " + code) == ["denied"]
    assert await f.request(g, "login " + f.ticket(g, "test-profile", -1)) == ["denied"]
    room, = await f.request(e, "login " + code)
    assert room.startswith("room ")
    await f.ready(e, room)
    assert await f.request(g, "login " + f.ticket(g, "test-profile")) == [room]
    await f.ready(g, room)
    assert await f.request(e, "leave " + room[5:] + " 0 25") == ["left " + room[5:] + " 25"]
    assert await f.request(e, "login " + code) == ["denied"]
    await f.stop()
    print("PASS UID-bound one-use Accounts tickets and automatic room selection")

if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        fixture = Fixture(Path(directory))
        try:
            asyncio.run(run(fixture))
        finally:
            fixture.db.close()
