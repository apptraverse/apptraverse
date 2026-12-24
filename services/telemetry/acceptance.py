"""Exercise the CLI locally, or over a separately running loopback Г†ther stack."""
import argparse
import json
import os
import subprocess
import sys
import tempfile
from contextlib import ExitStack, closing
from pathlib import Path

from aether_transport import exchange, messages
from fixture_receiver import Fixture
from telemetry_sdk import Journal, decode, encode, valid_uid

CLI = [sys.executable, str(Path(__file__).with_name("telemetry_cli.py"))]


def run(*args, status=0):
    command = subprocess.run(CLI + list(map(str, args)), capture_output=True, text=True, timeout=65)
    if command.returncode != status:
        raise RuntimeError(f"{args[0]} exit {command.returncode}, expected {status}: {command.stderr}")
    return command.stdout.strip()


def verify(directory, args):
    grants, database = directory / "grants.json", directory / "receiver.sqlite"
    journal, other = directory / "journal.sqlite", directory / "other.sqlite"
    data = directory / "event.json"
    data.write_text('{"result":"ok"}', encoding="utf-8")
    names = ("sender", "reader", "other", "publisher") if args.catalog_dir else ("sender", "reader", "other")
    with ExitStack() as cleanup:
        if args.link:
            def transport(role):
                options = ["--link", args.link, "--parent", args.parent,
                           "--registration-port", args.registration_port,
                           "--profile", directory / role]
                if args.registration_key:
                    options += ["--registration-key", args.registration_key]
                return options

            uids = [run("uid", *transport(role)) for role in names]
        else:
            uids = [f"00000000-0000-4000-8000-{i:012}" for i in range(1, 4)]
        assert len(set(uids)) == len(names) and all(valid_uid(uid) for uid in uids)
        sender, reader, foreign = uids[:3]
        grants.write_text(json.dumps({
            "sample": {"submit": [sender], "read": [reader], "catalog": uids[3:]},
            "different": {"submit": [foreign], "read": [foreign], "catalog": [foreign]},
        }), encoding="utf-8")
        if args.link:
            process = subprocess.Popen(
                CLI + list(map(str, ["fixture", database, grants, *transport("service")])),
                stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, bufsize=0,
            )
            cleanup.callback(process.wait, 10)
            cleanup.callback(process.terminate)
            lines = cleanup.enter_context(closing(messages(process, 55)))
            prefix, _, service_uid = next(lines).decode("ascii").partition(" ")
            assert prefix == "TELEMETRY_UID" and valid_uid(service_uid) and service_uid not in uids
            options = {role: [*transport(role), "--service-uid", service_uid] for role in names}
        else:
            options = {role: ["--fixture-uid", uid, "--database", database, "--grants", grants]
                       for role, uid in zip(names, uids)}

        def call(operation, role, *positionals, status=0):
            return json.loads(run(operation, *options[role], *positionals, status=status))

        if args.catalog_dir:
            import sqlite3
            from catalog_upload import bundle
            from telemetry_sdk import CHUNK

            build_id, data_bytes = bundle(args.catalog_dir)
            assert len(data_bytes) > CHUNK, "use a multi-frame catalog"
            assert call("catalog-upload", "other", "sample", args.catalog_dir, status=3)["status"] == "forbidden"
            assert call("catalog-upload", "sender", "sample", args.catalog_dir, status=3)["status"] == "forbidden"
            with closing(sqlite3.connect(database)) as db:
                for table in ("catalog_parts", "catalog_builds"):
                    assert not db.execute(f"SELECT 1 FROM {table}").fetchone()
            root = Path(str(database) + ".catalogs")
            assert not root.exists()
            accepted = call("catalog-upload", "publisher", "sample", args.catalog_dir)
            assert accepted["status"] == "accepted" and accepted["build_id"] == build_id
            assert valid_uid(accepted["receipt_id"])
            replay = call("catalog-upload", "publisher", "sample", args.catalog_dir)
            assert replay["status"] == "duplicate" and replay["receipt_id"] == accepted["receipt_id"]
            assert call("catalog-upload", "other", "sample", args.catalog_dir, status=3)["status"] == "forbidden"
            manifest = json.loads((args.catalog_dir / "build.json").read_bytes())
            for space in manifest["namespaces"]:
                name = space["catalog_sha256"] + ".json"
                assert (root / "app-sample" / name).read_bytes() == (args.catalog_dir / "catalogs" / name).read_bytes()
            assert not (root / "app-different").exists()
            with closing(sqlite3.connect(database)) as db:
                assert db.execute("SELECT app, build_id FROM catalog_builds").fetchall() == [("sample", build_id)]
                assert not db.execute("SELECT 1 FROM catalog_parts").fetchone()
            print(f"PASS catalog-upload {len(data_bytes)} compressed bytes, exact maps, replay, foreign and sender denied",
                  flush=True)

        event_id = run("record", journal, "sample", "startup", data)
        assert json.loads(run("journal", journal))["receipt"] is None
        receipt = call("send", "sender", journal, event_id)
        assert receipt["status"] == "accepted" and receipt["event_id"] == event_id
        assert json.loads(run("journal", journal))["receipt"] == receipt
        duplicate = call("send", "sender", journal, event_id)
        assert duplicate["status"] == "duplicate" and duplicate["receipt_id"] == receipt["receipt_id"]
        denied = run("record", other, "sample", "startup", data)
        assert call("send", "other", other, denied, status=3)["status"] == "forbidden"
        assert json.loads(run("journal", other))["receipt"] is None
        stats = call("stats", "reader", "sample")
        frame = Journal(journal).frame(event_id)
        event = decode(frame)["event"]
        assert stats["events"] == 1 and stats["event_bytes"] == len(encode(event))
        changed = decode(frame)
        changed["event"]["data"] = {"result": "changed"}
        if args.link:
            rejection = exchange(args.link, args.parent, directory / "sender", service_uid,
                                 encode(changed), registration_port=args.registration_port, registration_key=args.registration_key)
        else:
            fixture = Fixture(database, decode(grants.read_bytes()))
            rejection = decode(fixture.handle(sender, encode(changed)))
            assert fixture.handle(foreign, encode(dict(changed, uid=sender))) is None
        assert rejection["status"] == "conflict"
        assert call("event", "reader", "sample", sender, event_id)["event"]["data"] == {"result": "ok"}
        assert call("stats", "sender", "sample", status=3)["status"] == "forbidden"
        assert call("stats", "other", "sample", status=3)["status"] == "forbidden"
        assert call("event", "other", "sample", sender, event_id, status=3)["status"] == "forbidden"
        assert call("event", "other", "different", sender, event_id, status=3)["status"] == "not_found"
        assert call("stats", "other", "different")["events"] == 0
        foreign_event = run("record", other, "different", "startup", data)
        assert call("send", "other", other, foreign_event)["status"] == "accepted"
        assert call("stats", "other", "different")["events"] == 1
        after = call("stats", "reader", "sample")
        assert after["events"] == stats["events"] and after["event_bytes"] == stats["event_bytes"]
        print("PASS journal, receipt, replay/conflict, scoped usage, event read, foreign write/read denial")



if __name__ == "__main__":
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--link")
    parser.add_argument("--catalog-dir", type=Path)
    parser.add_argument("--parent")
    parser.add_argument("--registration-port", type=int)
    parser.add_argument("--registration-key")
    args = parser.parse_args()
    if args.catalog_dir and not args.link:
        parser.error("catalog acceptance requires the live link")
    if args.link and (not valid_uid(args.parent) or not 1 <= (args.registration_port or 0) <= 65535):
        parser.error("live tests require an isolated loopback registration port and explicit parent UID")
    with tempfile.TemporaryDirectory(prefix="apptraverse-telemetry-") as directory:
        verify(Path(directory), args)
