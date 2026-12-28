"""CLI for the Telemetry journal, native Aether client link."""
import argparse
import json
import os
import sqlite3
import sys
from pathlib import Path

from aether_transport import exchange, exchange_frame, link, messages
from telemetry_sdk import MAX_BUNDLE, Client, Journal, decode, encode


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
    for kind in ("log", "metric"):
        item = commands.add_parser(kind)
        item.add_argument("journal")
        item.add_argument("app")
        if kind == "log":
            item.add_argument("message")
        else:
            item.add_argument("name")
            item.add_argument("value", type=json.loads)
    inspect = commands.add_parser("journal")
    inspect.add_argument("journal")
    provision = commands.add_parser("uid")
    transport_options(provision)
    provision.add_argument("--timeout", type=float, default=45)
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
    for operation in ("send", "stats", "event", "records", "metrics"):
        command = commands.add_parser(operation)
        transport_options(command)
        command.add_argument("--timeout", type=float, default=45)
        command.add_argument("--service-uid", required=True)
        if operation == "send":
            command.add_argument("journal")
            command.add_argument("event_id")
        else:
            command.add_argument("app")
            if operation == "event":
                command.add_argument("source")
                command.add_argument("event_id")

            if operation == "records":
                command.add_argument("kind", choices=("log", "metric"))
            if operation in ("records", "metrics"):
                command.add_argument("--after", type=int, default=0)

    args = parser.parse_args()
    if args.command == "uid":
        with link(args.link, args.parent, args.profile, args.registration_port, "client", args.registration_key) as process:
            for line in messages(process, args.timeout):
                if line.startswith(b"UID "):
                    print(line[4:].decode("ascii"))
                    return 0
    if args.command == "record":
        print(Journal(args.journal).record(args.app, args.name, decode(Path(args.data_file).read_bytes())))
        return 0
    if args.command == "log":
        print(Journal(args.journal).log(args.app, args.message))
        return 0
    if args.command == "metric":
        print(Journal(args.journal).metric(args.app, args.name, args.value))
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

            client = Client(args.app, transfer)
            if args.command == "catalog-upload":
                response = client.upload_catalog(args.build_dir)
            elif args.command == "log-upload":
                with args.artifact.open("rb") as stream:
                    data = stream.read(MAX_BUNDLE + 1)
                response = client.upload_log(data)
            else:
                index = 0
                while True:
                    response = client.logs(args.digest, index)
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
    app = decode(journal.frame(args.event_id))["app"] if journal else args.app

    def transfer(frame):
        return exchange(args.link, args.parent, args.profile, args.service_uid, frame,
                        registration_port=args.registration_port, registration_key=args.registration_key,
                        timeout=args.timeout)

    client = Client(app, transfer)
    if journal:
        response = client.send(journal, args.event_id)
    elif args.command == "stats":
        response = client.stats()
    elif args.command == "event":
        response = client.event(args.source, args.event_id)
    else:
        response = client.records("metric" if args.command == "metrics" else args.kind, args.after)
    status = response["status"]
    print(encode(response).decode("ascii"))
    return 0 if status in {"accepted", "duplicate", "ok"} else 3


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, RecursionError, OverflowError, TypeError, KeyError, AttributeError, sqlite3.Error) as exc:
        print(str(exc), file=sys.stderr)
        sys.exit(1)
