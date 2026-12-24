"""Shared authenticated request dispatch for the Telemetry receiver."""
import sqlite3
import uuid
from contextlib import closing
from pathlib import Path

import catalog_upload

from telemetry_sdk import PROTOCOL, check_request, decode, encode, valid_name, valid_uid


class TelemetryReceiver:
    require_product = False

    def __init__(self, path, grants):
        if not isinstance(grants, dict):
            raise ValueError("invalid receiver grants")
        for app, roles in grants.items():
            if (not valid_name(app) or not isinstance(roles, dict)
                    or not {"submit", "read"} <= set(roles) <= {"submit", "read", "catalog"}):
                raise ValueError("invalid receiver grants")
            for peers in roles.values():
                if not isinstance(peers, list) or not all(valid_uid(peer) for peer in peers):
                    raise ValueError("invalid receiver UID")
        self.grants = grants
        self.path = path
        with closing(self.connect()) as db, db:
            catalog_upload.init_store(db)
            db.execute("""CREATE TABLE IF NOT EXISTS events (
                app TEXT NOT NULL, source TEXT NOT NULL, id TEXT NOT NULL,
                event BLOB NOT NULL, receipt TEXT NOT NULL,
                PRIMARY KEY(app, source, id)
            )""")

    def connect(self):
        db = sqlite3.connect(self.path)
        db.execute("PRAGMA synchronous=FULL")
        return db

    def logs(self, db, source, value):
        return dict(status="unsupported")

    def handle(self, source, frame):
        try:
            value = decode(frame)
            check_request(value)
        except (ValueError, RecursionError, OverflowError):
            return None
        app, operation = value["app"], value["op"]
        reply = {"protocol": PROTOCOL, "request_id": value["request_id"], "app": app}
        permission = {"submit": "submit", "log": "submit", "catalog": "catalog"}.get(operation, "read")
        if source not in self.grants.get(app, {}).get(permission, ()):
            return encode(dict(reply, status="forbidden"))

        with closing(self.connect()) as db, db:
            if operation == "catalog":
                root = Path(str(self.path) + ".catalogs")
                result = catalog_upload.receive(db, root, source, value, require_product=self.require_product)
                return encode(dict(reply, **result))
            if operation in ("log", "logs"):
                return encode(dict(reply, **self.logs(db, source, value)))
            if operation == "stats":
                count, size = db.execute(
                    "SELECT COUNT(*), COALESCE(SUM(length(event)), 0) FROM events WHERE app=?",
                    (app,)).fetchone()
                return encode(dict(reply, status="ok", events=count, event_bytes=size))

            if operation == "event":
                row = db.execute("SELECT event FROM events WHERE app=? AND source=? AND id=?",
                                 (app, value["source"], value["event_id"])).fetchone()
                if row is None:
                    return encode(dict(reply, status="not_found"))
                return encode(dict(reply, status="ok", event=decode(row[0])))

            event = encode(value["event"])
            event_id = value["event"]["id"]
            key = (app, source, event_id)
            receipt = str(uuid.uuid4())
            inserted = db.execute(
                "INSERT INTO events VALUES (?, ?, ?, ?, ?) ON CONFLICT DO NOTHING",
                (*key, event, receipt)).rowcount
            status = "accepted"
            if not inserted:
                stored, receipt = db.execute(
                    "SELECT event, receipt FROM events WHERE app=? AND source=? AND id=?", key).fetchone()
                if stored != event:
                    return encode(dict(reply, status="conflict"))
                status = "duplicate"
        return encode(dict(reply, status=status, event_id=event_id, receipt_id=receipt))
