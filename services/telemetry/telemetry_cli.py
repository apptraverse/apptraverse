"""CLI for the Telemetry journal, native Aether link and local fixture."""
import argparse
import json
import os
import signal
import sqlite3
import sys
from pathlib import Path

from aether_transport import exchange, exchange_frame, link, messages, send
from catalog_upload import upload, upload_bytes
from fixture_receiver import Fixture
from telemetry_sdk import MAX_BUNDLE, MAX_FRAME, Journal, check_request, decode, encode, request, valid_uid


def stop_receiver(_signal, _frame):
    raise SystemExit(0)


def receiver(args):
    if args.link:
        if args.fixture_uid:
            raise ValueError("Aether receiver takes the UID from the SDK")
        if not 1 <= args.registration_port <= 65535:
            raise ValueError("native fixture requires an isolated loopback registration port")
    elif not valid_uid(args.fixture_uid):
        raise ValueError("invalid fixture UID")

    fixture = Fixture(args.database, decode(Path(args.grants).read_bytes()))
    if not args.link:
        response = fixture.handle(args.fixture_uid, sys.stdin.buffer.read(MAX_FRAME + 1))
        if response is None:
            raise ValueError("invalid telemetry request")
        sys.stdout.buffer.write(response)
        return
    serve(args, fixture)


def serve(args, receiver):
    signal.signal(signal.SIGTERM, stop_receiver)
    with link(args.link, args.parent, args.profile, args.registration_port,
              "service", args.registration_key) as process:
        for line in messages(process):
            source, _, payload = line.decode("ascii").partition(" ")
            if source == "UID":
                print("TELEMETRY_UID", payload, flush=True)
                continue
            if not valid_uid(source):
                raise ValueError("invalid SDK source UID")
            response = receiver.handle(source, bytes.fromhex(payload))
            if response is not None:
                send(process, source, response)


def transport_options(parser):
    parser.add_argument("--link")
    parser.add_argument("--parent")
    parser.add_argument("--profile")
    parser.add_argument("--registration-port", type=int, default=0)
    parser.add_argument("--registration-key", help="isolated SDK root public key in lowercase hex")


def main():
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    record = commands.add_parser("record")
    record.add_argument("journal")
    record.add_argument("app")
    record.add_argument("name")
    record.add_argument("data_file")
    inspect = commands.add_parser("journal")
    inspect.add_argument("journal")
    provision = commands.add_parser("uid")
    transport_options(provision)
    provision.add_argument("--role", choices=("service", "client"), default="client")
    provision.add_argument("--timeout", type=float, default=45)
    receive = commands.add_parser("fixture")
    receive.add_argument("database")
    receive.add_argument("grants")
    transport_options(receive)
    receive.add_argument("--fixture-uid")
    catalog = commands.add_parser("catalog-upload")
    transport_options(catalog)
    catalog.add_argument("app")
    catalog.add_argument("build_dir", type=Path)
    catalog.add_argument("--service-uid", required=True)
    catalog.add_argument("--timeout", type=float, default=45)
    for operation in ("log-upload", "logs"):
        command = commands.add_parser(operation)
        transport_options(command)
        command.add_argument("--service-uid", required=True)
        command.add_argument("--timeout", type=float, default=45)
        command.add_argument("app")
        if operation == "log-upload":
            command.add_argument("artifact", type=Path)
        else:
            command.add_argument("digest")
    for operation in ("send", "stats", "event"):
        command = commands.add_parser(operation)
        transport_options(command)
        command.add_argument("--timeout", type=float, default=45)
        mode = command.add_mutually_exclusive_group(required=True)
        mode.add_argument("--service-uid")
        mode.add_argument("--fixture-uid")
        command.add_argument("--database")
        command.add_argument("--grants")
        if operation == "send":
            command.add_argument("journal")
            command.add_argument("event_id")
        else:
            command.add_argument("app")
            if operation == "event":
                command.add_argument("source")
                command.add_argument("event_id")

    args = parser.parse_args()
    if args.command == "fixture":
        receiver(args)
        return 0
    if args.command == "uid":
        with link(args.link, args.parent, args.profile, args.registration_port, args.role, args.registration_key) as process:
            for line in messages(process, args.timeout):
                if line.startswith(b"UID "):
                    print(line[4:].decode("ascii"))
                    return 0
    if args.command == "record":
        print(Journal(args.journal).record(args.app, args.name, decode(Path(args.data_file).read_bytes())))
        return 0
    if args.command == "journal":
        for entry in Journal(args.journal).entries():
            print(json.dumps(entry, ensure_ascii=True, sort_keys=True))
        return 0

    if args.command in ("catalog-upload", "log-upload", "logs"):
        with link(args.link, args.parent, args.profile, args.registration_port,
                  "client", args.registration_key) as process:
            ready = False

            def transfer(frame):
                nonlocal ready
                reply = exchange_frame(process, args.service_uid, frame, args.timeout, ready=ready)
                ready = True
                return reply

            if args.command == "catalog-upload":
                response = upload(args.app, args.build_dir, transfer)
            elif args.command == "log-upload":
                with args.artifact.open("rb") as stream:
                    data = stream.read(MAX_BUNDLE + 1)
                response = upload_bytes(args.app, "log", data, transfer)
            else:
                index = 0
                while True:
                    response = transfer(encode(request(args.app, "logs", digest=args.digest, index=index)))
                    if response["status"] != "ok":
                        break
                    if response.get("index") != index or response.get("digest") != args.digest:
                        raise ValueError("log response mismatch")
                    print(encode(response).decode("ascii"))
                    index += 1
                    if index == response["count"]:
                        return 0
        print(encode(response).decode("ascii"))
        return 0 if response["status"] in {"accepted", "duplicate"} else 3

    journal = Journal(args.journal) if args.command == "send" else None
    if journal:
        frame = journal.frame(args.event_id)
    else:
        fields = {"source": args.source, "event_id": args.event_id} if args.command == "event" else {}
        frame = encode(request(args.app, args.command, **fields))
    check_request(decode(frame))
    if args.fixture_uid:
        if args.link or not valid_uid(args.fixture_uid) or not args.database or not args.grants:
            raise ValueError("fixture mode requires a fixture UID, database and grants")
        fixture = Fixture(args.database, decode(Path(args.grants).read_bytes()))
        response = decode(fixture.handle(args.fixture_uid, frame) or b"")
    else:
        response = exchange(args.link, args.parent, args.profile, args.service_uid, frame,
                            registration_port=args.registration_port, registration_key=args.registration_key,
                            timeout=args.timeout)
    status = response["status"]
    if journal and status in {"accepted", "duplicate"}:
        journal.acknowledge(args.event_id, response)
    print(encode(response).decode("ascii"))
    return 0 if status in {"accepted", "duplicate", "ok"} else 3


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, RecursionError, OverflowError, TypeError, KeyError, AttributeError, sqlite3.Error) as exc:
        print(str(exc), file=sys.stderr)
        sys.exit(1)
