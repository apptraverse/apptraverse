# SPDX-License-Identifier: Apache-2.0
"""One acceptance matrix for the local driver and an explicit private Æther root."""
import argparse
import concurrent.futures
import contextlib
import pathlib
import subprocess
import tempfile
import uuid


def uid():
    return str(uuid.uuid4())


def invoke(exe, *args, frame=None, timeout=170):
    return subprocess.run(
        [exe, *map(str, args)], input=frame, text=True, capture_output=True,
        timeout=timeout, check=False,
    )


class Local:
    def __init__(self, exe, directory):
        self.exe = exe
        self.db = directory / "state.db"

    def identity(self):
        return uid()

    def enroll(self, actor):
        invoke(self.exe, "enroll", self.db, actor).check_returncode()

    def request(self, actor, frame):
        return invoke(self.exe, "request", self.db, actor, frame=frame)

    def restart(self):
        # Every local request opens and closes a fresh store process.
        pass


class Live:
    def __init__(self, exe, directory, parent, loopback):
        self.exe = exe
        self.loopback = loopback
        self.directory = directory
        self.parent = parent
        self.db = directory / "state.db"
        self.profiles = {}
        self.service = None
        self.service_uid = None

    def identity(self):
        profile = self.directory / uid()
        result = invoke(self.exe, *self.loopback, "identity", profile, self.parent)
        result.check_returncode()
        actor = result.stdout.strip().splitlines()[-1]
        uuid.UUID(actor)
        assert actor not in self.profiles, "identities must be distinct"
        self.profiles[actor] = profile
        return actor

    def enroll(self, actor):
        invoke(self.exe, "enroll", self.db, actor).check_returncode()

    def request(self, actor, frame):
        return invoke(self.exe, *self.loopback, "request", self.profiles[actor], self.parent,
                      self.service_uid, frame=frame)

    def restart(self):
        self.close()
        self.service = subprocess.Popen(
            [self.exe, *self.loopback, "serve", str(self.directory / "endpoint"),
             self.parent, str(self.db)], text=True, stdout=subprocess.PIPE,
        )
        for line in self.service.stdout:
            if line.startswith("STATE_COPY_UID "):
                actor = line.split()[1]
                uuid.UUID(actor)
                assert actor not in self.profiles
                assert self.service_uid in (None, actor), "service UID changed after restart"
                self.service_uid = actor
                return
        raise RuntimeError("State Copy exited before reporting readiness")

    def close(self):
        if self.service is None:
            return
        if self.service.poll() is None:
            self.service.terminate()
        try:
            self.service.wait(timeout=10)
        except subprocess.TimeoutExpired:
            self.service.kill()
            self.service.wait()
        self.service.stdout.close()
        self.service = None


def accept(backend):
    app, app_b, alice, stranger = (backend.identity() for _ in range(4))
    backend.enroll(app)
    backend.enroll(app_b)
    backend.restart()
    tree, root, child, sibling, copied = (uid() for _ in range(5))

    def check(actor, expected, *fields):
        request_id = uid()
        prefix = f"SC1\t{request_id}\t"
        result = backend.request(actor, prefix + "\t".join(fields) + "\n")
        actual = result.stdout.rstrip("\r\n")
        valid_codes = {0, 3} if expected != "OK" and not expected.startswith("OK\t") else {0}
        assert result.returncode in valid_codes and actual == prefix + expected, (
            fields[0], expected[:80], actual[:125], result.returncode, result.stderr[:200]
        )

    check(stranger, "DENIED", "ALLOW", app, stranger)
    check(alice, "DENIED", "CREATE", app, tree)
    check(app, "OK", "ALLOW", app, alice)
    check(app_b, "OK", "ALLOW", app_b, alice)
    check(app_b, "OK", "ALLOW", app_b, stranger)
    check(alice, "OK", "CREATE", app, tree)
    check(alice, "CONFLICT", "CREATE", app, tree)
    check(alice, "OK", "CREATE", app_b, tree)
    check(alice, "MISSING", "ADD", app, tree, uid(), child, "ff")
    check(alice, "BAD_REQUEST", "ADD", app, tree, "", root, "fg")
    check(alice, "OK", "ADD", app, tree, "", root, "00ff08")
    check(alice, "OK", "ADD", app, tree, root, child, "0102")
    check(alice, "OK", "ADD", app, tree, "", sibling, "")
    check(alice, "OK", "ADD", app_b, tree, "", root, "a0")
    check(alice, "OK\ta0", "GET", app_b, tree, root)
    check(stranger, "DENIED", "GET", app, tree, root)
    check(stranger, "DENIED", "GET", app_b, tree, root)
    check(app, "DENIED", "GET", app, tree, root)
    check(app_b, "DENIED", "USAGE", app, alice)
    check(app, "OK\t1\t3\t5\t0\t0", "USAGE", app, alice)
    check(app_b, "OK\t1\t1\t1\t1\t1", "USAGE", app_b, alice)
    print("PASS application authorization, payload isolation and application-scoped usage")

    # The second device has no UID at the start of the scenario.
    target = backend.identity()
    check(alice, "DENIED", "SHARE", app, tree, root, target)
    check(app, "OK", "ALLOW", app, target)
    check(alice, "OK", "SHARE", app, tree, root, target)
    check(target, "OK\t00ff08", "GET", app, tree, root)
    check(target, "DENIED", "GET", app, tree, child)
    check(target, "DENIED", "LIST", app, tree, "")
    check(target, "DENIED", "COPY", app, tree, copied)
    check(target, "DENIED", "DELETE", app, tree, root)
    check(target, "DENIED", "SHARE", app, tree, root, stranger)
    check(alice, "OK", "UNSHARE", app, tree, root, target)
    check(target, "DENIED", "GET", app, tree, root)
    check(alice, "OK", "SHARE", app, tree, "", target)
    backend.restart()
    nodes = sorted([(root, ""), (child, root), (sibling, "")])
    listing = [f"{node}:{parent}" for node, parent in nodes]
    check(target, "OK\t" + "\t".join(listing), "LIST", app, tree, "")
    check(target, "OK\t" + "\t".join(listing[1:]), "LIST", app, tree, nodes[0][0])
    check(target, "OK\t0102", "GET", app, tree, child)
    check(target, "OK", "COPY", app, tree, copied)
    check(alice, "OK", "UNSHARE", app, tree, "", target)
    check(target, "DENIED", "GET", app, tree, child)
    check(target, "OK\t0102", "GET", app, copied, child)
    check(target, "OK\t", "GET", app, copied, sibling)
    check(app, "OK\t1\t3\t5\t4\t7", "USAGE", app, target)
    print("PASS node-only access, grant revocation, restart and second-device copy")

    check(alice, "OK", "SHARE", app, tree, child, target)
    check(alice, "OK", "SHARE", app, tree, "", target)
    check(app, "OK", "REVOKE", app, target)
    check(target, "DENIED", "GET", app, copied, child)
    check(app, "OK", "ALLOW", app, target)
    check(target, "DENIED", "GET", app, tree, child)
    check(alice, "OK", "SHARE", app, tree, child, target)
    check(alice, "OK", "DELETE", app, tree, root)
    check(target, "DENIED", "GET", app, tree, child)
    check(alice, "MISSING", "GET", app, tree, child)
    check(alice, "OK", "ADD", app, tree, "", child, "ff")
    check(target, "DENIED", "GET", app, tree, child)
    check(alice, "OK", "DELETE", app, tree, "")
    check(alice, "DENIED", "GET", app, tree, sibling)
    check(target, "OK\t0102", "GET", app, copied, child)
    check(target, "OK", "DELETE", app, copied, "")
    backend.restart()
    check(app, "OK\t0\t0\t0\t5\t9", "USAGE", app, target)
    check(app_b, "OK\t1\t1\t1\t1\t1", "USAGE", app_b, alice)
    check(alice, "OK\ta0", "GET", app_b, tree, root)
    print("PASS membership revocation, subtree cleanup, independent copy and durable counters")


def crash_recovery(backend):
    app, client, tree, node = (uid() for _ in range(4))
    backend.enroll(app)

    def frame(*fields):
        return f"SC1\t{uid()}\t" + "\t".join(fields)

    allowed = frame("ALLOW", app, client)
    assert backend.request(app, allowed + "\n").stdout.strip() == allowed[:41] + "OK"
    with subprocess.Popen(
        [backend.exe, "session", str(backend.db), client],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
    ) as process:
        try:
            for request in (frame("CREATE", app, tree), frame("ADD", app, tree, "", node, "00ff")):
                process.stdin.write(request + "\n")
                process.stdin.flush()
                assert process.stdout.readline().strip() == request[:41] + "OK"
            assert pathlib.Path(str(backend.db) + "-wal").stat().st_size > 0
        finally:
            process.kill()
    get = frame("GET", app, tree, node)
    assert backend.request(client, get + "\n").stdout.strip() == get[:41] + "OK\t00ff"
    print("PASS committed WAL recovered after killing the writer process")


def replay(backend):
    app, client, tree, node = (uid() for _ in range(4))
    backend.enroll(app)

    def frame(*fields):
        return f"SC1\t{uid()}\t" + "\t".join(fields)

    def admin(command, expected):
        request = frame(command, app, client)
        result = backend.request(app, request + "\n")
        assert result.stdout.rstrip("\r\n") == request[:41] + expected

    admin("ALLOW", "OK")
    with subprocess.Popen(
        [backend.exe, "session", str(backend.db), client],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
    ) as process:
        def check(request, expected):
            process.stdin.write(request + "\n")
            process.stdin.flush()
            assert process.stdout.readline().rstrip("\r\n") == request[:41] + expected

        create = frame("CREATE", app, tree)
        check(create, "OK")
        check(create, "OK")
        check(create[:41] + "CREATE\t" + app + "\t" + uid(), "CONFLICT")
        check(frame("ADD", app, tree, "", node, "cafe"), "OK")
        get = frame("GET", app, tree, node)
        check(get, "OK\tcafe")
        check(get, "OK\tcafe")
        admin("USAGE", "OK\t1\t1\t2\t1\t2")
        admin("REVOKE", "OK")
        check(get, "DENIED")
    print("PASS replay preserves mutation results, counts one GET and rechecks revocation")


def simultaneous_create(backend):
    app, alice, bob, tree = (uid() for _ in range(4))
    backend.enroll(app)
    for client in (alice, bob):
        result = backend.request(app, f"SC1\t{uid()}\tALLOW\t{app}\t{client}\n")
        assert result.stdout.endswith("\tOK\n")

    def create(client):
        result = backend.request(client, f"SC1\t{uid()}\tCREATE\t{app}\t{tree}\n")
        return result.stdout.strip().split("\t")[-1]

    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as executor:
        assert sorted(executor.map(create, (alice, bob))) == ["CONFLICT", "OK"]
    print("PASS concurrent creation commits one owner")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=lambda path: str(pathlib.Path(path).resolve()))
    parser.add_argument("--private-parent", type=str)
    parser.add_argument("--profile-root", type=pathlib.Path)
    parser.add_argument("--loopback-port", type=int)
    parser.add_argument("--root-key-file", type=pathlib.Path)
    args = parser.parse_args()
    loopback = []
    if args.loopback_port is not None or args.root_key_file is not None:
        if not args.private_parent or not args.loopback_port or not args.root_key_file:
            parser.error("loopback requires --private-parent, --loopback-port and --root-key-file")
        loopback = ["--loopback", str(args.loopback_port), args.root_key_file.read_text().strip()]
    if args.private_parent and args.profile_root is None:
        parser.error("live execution requires a private root and a new --profile-root directory")
    if args.private_parent:
        args.profile_root.mkdir(mode=0o700, parents=True, exist_ok=False)
        backend = Live(args.exe, args.profile_root, args.private_parent, loopback)
        with contextlib.closing(backend):
            accept(backend)
    else:
        with tempfile.TemporaryDirectory(prefix="state-copy-") as directory:
            backend = Local(args.exe, pathlib.Path(directory))
            accept(backend)
            crash_recovery(backend)
            simultaneous_create(backend)
            replay(backend)


if __name__ == "__main__":
    main()
