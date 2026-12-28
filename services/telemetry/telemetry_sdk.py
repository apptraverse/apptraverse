"""AppTraverse Telemetry v1 wire format and durable local outbox."""
import base64
import json
import re
import sqlite3
import uuid
from contextlib import closing
from datetime import datetime, timezone

MAX_FRAME = 16384
CHUNK = 11000
MAX_BUNDLE = 8 * 1024 * 1024
DIGEST = re.compile(r"[0-9a-f]{64}")
PROTOCOL = "apptraverse.telemetry/1"
NAME = re.compile(r"[a-z][a-z0-9_.-]{0,63}")
UID = re.compile(r"[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}")


def valid_uid(value):
    return isinstance(value, str) and UID.fullmatch(value) and int(uuid.UUID(value)) != 0


def valid_name(value):
    return isinstance(value, str) and NAME.fullmatch(value)


def valid_app(value):
    return valid_uid(value) or valid_name(value)


def encode(value):
    data = json.dumps(value, ensure_ascii=True, sort_keys=True, allow_nan=False,
                      separators=(",", ":")).encode("ascii")
    if len(data) > MAX_FRAME:
        raise ValueError("frame too large")
    return data


def decode(data):
    if len(data) > MAX_FRAME:
        raise ValueError("frame too large")

    def object_pairs(pairs):
        result = dict(pairs)
        if len(result) != len(pairs):
            raise ValueError("duplicate JSON key")
        return result

    def invalid_number(_):
        raise ValueError("non-finite number")

    return json.loads(data.decode("utf-8"), object_pairs_hook=object_pairs,
                      parse_constant=invalid_number)


def request(app, operation, **fields):
    return {"protocol": PROTOCOL, "request_id": str(uuid.uuid4()), "app": app,
            "op": operation, **fields}


def check_request(value):
    if not isinstance(value, dict):
        raise ValueError("invalid request")
    base = {"protocol", "request_id", "app", "op"}
    operation = value.get("op")
    if (value.get("protocol") != PROTOCOL or not valid_uid(value.get("request_id"))
            or not valid_app(value.get("app"))):
        raise ValueError("invalid request")
    if operation in ("catalog", "log") and set(value) == base | {"digest", "size", "offset", "data"}:
        size, offset, data = value["size"], value["offset"], value["data"]
        if (not isinstance(value["digest"], str) or not DIGEST.fullmatch(value["digest"])
                or type(size) is not int or not 0 < size <= MAX_BUNDLE
                or type(offset) is not int or not 0 <= offset < size or offset % CHUNK
                or not isinstance(data, str)
                or len(base64.b64decode(data, validate=True)) != min(CHUNK, size - offset)):
            raise ValueError("invalid upload chunk")
        return
    if (operation == "logs" and set(value) == base | {"digest", "index"}
            and isinstance(value["digest"], str) and DIGEST.fullmatch(value["digest"])
            and type(value["index"]) is int and 0 <= value["index"] < 2**31):
        return
    if operation == "stats" and set(value) == base:
        return
    if (operation == "records" and set(value) == base | {"kind", "after"}
            and value["kind"] in ("log", "metric") and type(value["after"]) is int
            and 0 <= value["after"] < 2**63):
        return
    if (operation == "event" and set(value) == base | {"source", "event_id"}
            and valid_uid(value["source"]) and valid_uid(value["event_id"])):
        return
    if operation != "submit" or set(value) != base | {"event"}:
        raise ValueError("invalid operation")
    event = value["event"]
    if (not isinstance(event, dict) or set(event) != {"id", "name", "utc", "data"}
            or not valid_uid(event["id"]) or not valid_name(event["name"])
            or not isinstance(event["data"], dict)
            or not isinstance(event["utc"], str)
            or not re.fullmatch(r"[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}\.[0-9]{3}Z", event["utc"])):
        raise ValueError("invalid event")
    datetime.fromisoformat(event["utc"].replace("Z", "+00:00"))
    data = event["data"]
    if event["name"] == "log" and (not isinstance(data.get("message"), str) or not data["message"]):
        raise ValueError("invalid log message")
    if event["name"] == "metric" and (not valid_name(data.get("name"))
            or type(data.get("value")) not in (int, float)):
        raise ValueError("invalid metric")
    encode(value)


class Client:
    """App-scoped SDK. The transport supplies the authenticated identity."""

    def __init__(self, app, exchange):
        if not valid_app(app):
            raise ValueError("invalid application")
        self.app = app
        self.exchange = exchange

    def _exchange(self, frame):
        value = decode(frame)
        check_request(value)
        if value["app"] != self.app:
            raise ValueError("application mismatch")
        reply = self.exchange(frame)
        if (reply.get("protocol") != PROTOCOL or reply.get("request_id") != value["request_id"]
                or reply.get("app") != self.app):
            raise ValueError("response mismatch")
        return reply

    def call(self, operation, **fields):
        return self._exchange(encode(request(self.app, operation, **fields)))

    def send(self, journal, event_id):
        reply = self._exchange(journal.frame(event_id))
        if reply["status"] in ("accepted", "duplicate"):
            journal.acknowledge(event_id, reply)
        return reply

    def stats(self):
        return self.call("stats")

    def event(self, source, event_id):
        return self.call("event", source=source, event_id=event_id)

    def records(self, kind, after=0):
        return self.call("records", kind=kind, after=after)

    def upload_catalog(self, directory):
        from catalog_upload import upload
        return upload(self.app, directory, self._exchange)

    def upload_log(self, data):
        from catalog_upload import upload_bytes
        return upload_bytes(self.app, "log", data, self._exchange)

    def logs(self, digest, index=0):
        return self.call("logs", digest=digest, index=index)


class Journal:
    def __init__(self, path):
        self.path = path
        with closing(self.connect()) as db, db:
            db.execute("""CREATE TABLE IF NOT EXISTS outbox (
                id TEXT PRIMARY KEY, frame BLOB NOT NULL, receipt BLOB
            )""")

    def connect(self):
        db = sqlite3.connect(self.path)
        db.execute("PRAGMA synchronous=FULL")
        return db

    def record(self, app, name, data):
        event_id = str(uuid.uuid4())
        event = {"id": event_id, "name": name, "data": data,
                 "utc": datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")}
        value = request(app, "submit", event=event)
        check_request(value)
        with closing(self.connect()) as db, db:
            db.execute("INSERT INTO outbox (id, frame) VALUES (?, ?)", (event_id, encode(value)))
        return event_id

    def log(self, app, message):
        return self.record(app, "log", {"message": message})

    def metric(self, app, name, value):
        return self.record(app, "metric", {"name": name, "value": value})

    def frame(self, event_id):
        with closing(self.connect()) as db:
            row = db.execute("SELECT frame FROM outbox WHERE id=?", (event_id,)).fetchone()
        if row is None:
            raise ValueError("unknown journal event")
        return row[0]

    def entries(self):
        with closing(self.connect()) as db:
            for frame, receipt in db.execute("SELECT frame, receipt FROM outbox ORDER BY rowid"):
                value = decode(frame)
                yield {"app": value["app"], "event": value["event"],
                       "receipt": decode(receipt) if receipt else None}

    def acknowledge(self, event_id, response):
        original = decode(self.frame(event_id))
        if (response.get("app") != original["app"] or response.get("event_id") != event_id
                or response.get("status") not in {"accepted", "duplicate"}
                or not valid_uid(response.get("receipt_id"))
                or response.get("request_id") != original["request_id"]
                or response.get("protocol") != PROTOCOL):
            raise ValueError("invalid telemetry receipt")
        with closing(self.connect()) as db, db:
            existing = db.execute("SELECT receipt FROM outbox WHERE id=?", (event_id,)).fetchone()[0]
            if existing and decode(existing)["receipt_id"] != response["receipt_id"]:
                raise ValueError("receipt changed")
            if not existing:
                db.execute("UPDATE outbox SET receipt=? WHERE id=?", (encode(response), event_id))
