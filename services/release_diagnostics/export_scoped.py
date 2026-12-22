"""Export explicitly attributed collector records for the authenticated release service.

No record is assigned from the currently signed-in user, installation totals,
module name, latest release, or an inferred source. A binding must name the exact
emitter product, UID and build commit, together with its application/release.
The collector database is opened read-only; this program opens no network port.
"""
import argparse
from collections import Counter, defaultdict
from contextlib import closing
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import re
import sqlite3
import struct
import time
import uuid

IDENT = re.compile(r"[a-z0-9_-]{1,64}\Z")
PLATFORMS = {"windows", "android", "linux", "web", "macos", "ios"}
DETAIL_LIMIT = 1800 * 1024

def within(path, root):
    try:
        path.relative_to(root)
        return True
    except ValueError:
        return False


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, separators=(",", ":"))


def stamp(seconds):
    return datetime.fromtimestamp(seconds, timezone.utc).isoformat()


def _bindings(content):
    if content.get("schema") != 1 or not isinstance(content.get("bindings"), list):
        raise ValueError("Binding manifest requires schema 1 and a bindings array")
    result, assigned = defaultdict(list), {}
    for binding in content["bindings"]:
        app, platform, release = (binding.get(k, "") for k in
                                  ("application", "platform", "release"))
        if not IDENT.fullmatch(app) or not IDENT.fullmatch(release) or platform not in PLATFORMS:
            raise ValueError("Invalid application/platform/release binding")
        product, commit = binding.get("product", ""), binding.get("build_commit", "")
        if not isinstance(product, str) or not product or len(product) > 256 or \
                not isinstance(commit, str) or not commit or len(commit) > 256:
            raise ValueError("Each binding requires exact product and build_commit")
        source = str(uuid.UUID(binding["source_uid"]))
        build_id = binding.get("build_id")
        if build_id is not None and (not isinstance(build_id, str) or not re.fullmatch(r"[0-9a-f]{64}", build_id)):
            raise ValueError("Invalid exact deployment build_id")
        key = product, source, commit, build_id
        target = app, platform, release
        if key in assigned:
            if assigned[key] == target:
                continue
            raise ValueError("Ambiguous or duplicate emitter/build binding")
        assigned[key] = target
        result[target].append(key)
    if not result:
        raise ValueError("No explicit emitter bindings; refusing to infer ownership")
    reference = content.get("reference", "operator-configured")
    if not isinstance(reference, str) or len(reference) > 128:
        raise ValueError("Binding reference must be at most 128 characters")
    return result, reference


def bindings_from(path):
    return _bindings(json.loads(Path(path).read_bytes()))


class NativeRecord:
    def __init__(self, path):
        self.data = path.read_bytes()
        if len(self.data) > 4096:
            raise ValueError("Enrollment record exceeds its native limit")
        self.offset = 0

    def number(self):
        if len(self.data) - self.offset < 8:
            raise ValueError("Incomplete native enrollment")
        value = struct.unpack_from("<Q", self.data, self.offset)[0]
        self.offset += 8
        return value

    def text(self):
        size = self.number()
        if size > 256 or size > len(self.data) - self.offset:
            raise ValueError("Invalid native enrollment text")
        value = self.data[self.offset:self.offset + size].decode("utf-8")
        self.offset += size
        return value

    def done(self):
        if self.offset != len(self.data):
            raise ValueError("Trailing native enrollment bytes")


def enrolled_bindings(apps):
    apps = Path(apps).resolve()
    entries = []
    for path in sorted(apps.glob("*/telemetry-bindings/*/*/*")):
        if path.name.endswith(".pending") or not path.is_file():
            continue
        if not within(path.resolve(), apps):
            raise ValueError("Enrollment path escapes the trusted service store")
        record = NativeRecord(path)
        schema = record.number()
        if schema not in {1, 2}:
            raise ValueError("Unsupported native enrollment schema")
        app, platform, release, product, source, commit = [record.text() for _ in range(6)]
        build_id = record.text() if schema == 2 else None
        record.number()  # Enrollment receipt seconds, independent from telemetry clocks.
        record.done()
        if (app, platform, release, source) != (
                path.parents[3].name, path.parents[1].name, path.parent.name, path.name):
            raise ValueError("Enrollment scope does not match its service path")
        declaration = NativeRecord(apps / app / "telemetry-builds" / platform / release)
        declaration_schema = declaration.number()
        if declaration_schema != schema or [declaration.text() for _ in range(5)] != \
                [app, platform, release, product, commit]:
            raise ValueError("Enrollment is not backed by the published build declaration")
        if schema == 2 and declaration.text() != build_id:
            raise ValueError("Enrollment deployment epoch does not match its declaration")
        declaration.done()
        entry = dict(application=app, platform=platform, release=release,
                     product=product, source_uid=source, build_commit=commit)
        if build_id is not None:
            entry["build_id"] = build_id
        entries.append(entry)
    return entries


def _atomic(path, value, root, prefix=""):
    path.parent.mkdir(parents=True, exist_ok=True, mode=0o750)
    if not within(path.resolve(), root):
        raise ValueError("Export target escapes its output directory")
    pending = path.with_suffix(".pending")
    if pending.is_symlink():
        raise ValueError("Export staging file must not be a symlink")
    with pending.open("w", encoding="utf-8", newline="\n") as output:
        os.chmod(pending, 0o640)
        output.write(prefix)
        output.write(canonical(value))
        output.write("\n")
        output.flush()
        os.fsync(output.fileno())
    os.replace(pending, path)


def export(database, binding_file, output, since=0, until=None, max_rows=500, enrollments=None):
    manifest = json.loads(Path(binding_file).read_bytes()) if binding_file else dict(schema=1, bindings=[])
    if enrollments:
        manifest["bindings"].extend(enrolled_bindings(enrollments))
        manifest["reference"] = "authenticated release-service enrollments"
    groups, binding_reference = _bindings(manifest)
    if max_rows < 1 or max_rows > 5000:
        raise ValueError("max_rows must be between 1 and 5000")
    until = time.time() if until is None else until
    if since < 0 or until < since:
        raise ValueError("Invalid receipt-time window")
    root = Path(output).resolve()
    root.mkdir(parents=True, exist_ok=True, mode=0o750)
    uri = Path(database).resolve().as_uri() + "?mode=ro"
    reports = []
    with closing(sqlite3.connect(uri, uri=True)) as db:
        db.row_factory = sqlite3.Row
        db.execute("BEGIN")
        has_build_id = "build_id" in {row[1] for row in db.execute("PRAGMA table_info(records)")}
        for (app, platform, release), emitters in sorted(groups.items()):
            rows = []
            log_records = metric_records = metric_samples = total_records = 0
            levels, modules, sources = Counter(), Counter(), set()
            latest_received = None
            for product, source, commit, build_id in emitters:
                where = ("product=? AND (source=? OR source=?) AND commit_id=? "
                         "AND module<>'aether' AND received>=? AND received<=?")
                args = product, source, uuid.UUID(source).hex, commit, since, until
                if build_id is not None:
                    if not has_build_id:
                        continue  # No release-context fallback into a historical index.
                    where += " AND build_id=?"
                    args += (build_id,)
                elif has_build_id:
                    where += " AND COALESCE(build_id,'')=''"  # Legacy build-only rows, never new release epochs.
                for row in db.execute("SELECT kind,level,COUNT(*) n,SUM(samples) samples,"
                                      "MAX(received) latest FROM records WHERE " + where +
                                      " GROUP BY kind,level", args):
                    total_records += row["n"]
                    if row["kind"] == "log":
                        log_records += row["n"]
                        levels[row["level"]] += row["n"]
                    elif row["kind"] == "metric":
                        metric_records += row["n"]
                        metric_samples += row["samples"] or 0
                    if row["latest"] is not None:
                        latest_received = max(latest_received or 0, row["latest"])
                        sources.add(source)
                for row in db.execute("SELECT module,COUNT(*) n FROM records WHERE " +
                                      where + " GROUP BY module", args):
                    modules[row["module"]] += row["n"]
                rows.extend(db.execute(
                    "SELECT * FROM records WHERE " + where + " ORDER BY id DESC LIMIT ?",
                    args + (max_rows,)))
            rows.sort(key=lambda row: row["id"], reverse=True)
            generation = str(uuid.uuid4())
            shared = dict(schema=1, application=app, platform=platform, release=release,
                          generation=generation, generated_at=stamp(time.time()),
                          binding_reference=binding_reference,
                          receipt_from=stamp(since), receipt_to=stamp(until),
                          time_basis="received is keeper receipt time; time_us is the emitter clock",
                          attribution="explicit product, source UID, source commit and deployment build id",
                          attribution_scope="release" if all(entry[3] for entry in emitters) else "build")
            summary = dict(shared, status="ready" if total_records else "no-matching-telemetry",
                           log_records=log_records, error_records=levels["error"],
                           warning_records=levels["warning"],
                           metric_records=metric_records, metric_samples=metric_samples,
                           emitter_count=len(sources),
                           latest_received=stamp(latest_received) if latest_received is not None else None,
                           modules=[dict(module=k, records=v) for k, v in sorted(modules.items())[:32]],
                           modules_truncated=len(modules) > 32)
            items = []
            for row in rows[:max_rows]:
                item = dict(row)
                # The archived decoder output may contain a stack/site payload.
                # Preserve it only for the role-authorized CLI detail response.
                try:
                    item["detail"] = json.loads(item["detail"])
                except (TypeError, ValueError):
                    item["detail"] = {"decode_status": "stored detail is not JSON"}
                items.append(item)
            details = dict(shared, total_records=total_records, records=items,
                           returned_records=len(items), truncated=len(items) < total_records)
            while len(canonical(details).encode("utf-8")) > DETAIL_LIMIT and items:
                items.pop()
                details["returned_records"] = len(items)
                details["truncated"] = True
            target = root / app / platform / release
            _atomic(target / "details.snapshot", details, root, generation + "\n")
            _atomic(target / "summary.json", summary, root)
            reports.append(dict(application=app, platform=platform, release=release,
                                matched_records=total_records, returned_records=len(items)))
    return reports


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--database", required=True)
    parser.add_argument("--bindings", help="optional explicit historical binding manifest")
    parser.add_argument("--enrollments", help="trusted release service store/apps directory")
    parser.add_argument("--output", required=True)
    parser.add_argument("--since", type=float, default=0,
                        help="minimum keeper receipt Unix timestamp, inclusive")
    parser.add_argument("--until", type=float)
    parser.add_argument("--max-rows", type=int, default=500)
    args = parser.parse_args()
    try:
        result = export(args.database, args.bindings, args.output,
                        args.since, args.until, args.max_rows, args.enrollments)
    except (OSError, ValueError, sqlite3.Error, KeyError, TypeError) as error:
        parser.exit(1, f"Export failed: {error}\n")
    print(canonical(dict(exports=result)))


if __name__ == "__main__":
    main()
