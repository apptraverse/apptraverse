import json
from contextlib import closing
from pathlib import Path
import sqlite3
import struct
import tempfile
import unittest

from export_scoped import bindings_from, export, enrolled_bindings


class ExportIsolation(unittest.TestCase):
    def details(self, base):
        generation, content = (base / "details.snapshot").read_text().split("\n", 1)
        result = json.loads(content)
        self.assertEqual(generation, result["generation"])
        return result

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.db = self.root / "index.sqlite3"
        with closing(sqlite3.connect(self.db)) as db:
            db.execute("CREATE TABLE records(id INTEGER PRIMARY KEY, product TEXT, source TEXT, "
                       "commit_id TEXT, module TEXT, kind TEXT, level TEXT, received REAL, "
                       "time_us INTEGER, message TEXT, samples INTEGER, detail TEXT)")
            rows = [
                (1, "editor", "10000000000000000000000000000001", "rev-a", "apptraverse", "log", "error", 100, 7, "own", 0, "{}"),
                (2, "another", "10000000000000000000000000000001", "rev-a", "apptraverse", "log", "error", 100, 8, "other-app", 0, "{}"),
                (3, "editor", "10000000000000000000000000000002", "rev-a", "apptraverse", "log", "error", 100, 9, "unknown-source", 0, "{}"),
                (4, "editor", "10000000000000000000000000000001", "rev-b", "apptraverse", "log", "error", 100, 10, "other-release", 0, "{}"),
                (5, "editor", "10000000000000000000000000000001", "rev-a", "aether", "log", "error", 100, 11, "sdk-excluded", 0, "{}"),
                (6, "editor", "10000000000000000000000000000001", "rev-a", "objects", "metric", "", 100, 12, "metric", 3, "{}"),
            ]
            db.executemany("INSERT INTO records VALUES(?,?,?,?,?,?,?,?,?,?,?,?)", rows)
            db.commit()
        self.binding = self.root / "bindings.json"
        self.one = dict(application="shared-editor", platform="windows", release="1-0-0",
                        source_uid="10000000-0000-0000-0000-000000000001",
                        product="editor", build_commit="rev-a")
        self.write_bindings([self.one])

    def write_bindings(self, items):
        self.binding.write_text(json.dumps(dict(schema=1, bindings=items)))

    def test_only_explicit_app_source_and_commit_and_no_sdk(self):
        result = export(self.db, self.binding, self.root / "exports", 0, 200)
        self.assertEqual(result[0]["matched_records"], 2)
        base = self.root / "exports/shared-editor/windows/1-0-0"
        summary = json.loads((base / "summary.json").read_text())
        details = self.details(base)
        self.assertEqual(summary["error_records"], 1)
        self.assertEqual(summary["metric_samples"], 3)
        self.assertEqual({r["id"] for r in details["records"]}, {1, 6})
        self.assertNotIn("other-app", (base / "details.snapshot").read_text())

    def test_unknown_release_is_empty_instead_of_inferred(self):
        self.one["build_commit"] = "not-captured"
        self.write_bindings([self.one])
        export(self.db, self.binding, self.root / "exports", 0, 200)
        summary = json.loads((self.root / "exports/shared-editor/windows/1-0-0/summary.json").read_text())
        self.assertEqual(summary["status"], "no-matching-telemetry")
        self.assertEqual(summary["log_records"], 0)

    def test_reject_ambiguous_cross_app_mapping(self):
        self.write_bindings([self.one, dict(self.one, application="other-app")])
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            bindings_from(self.binding)

    def test_receipt_window_and_explicit_detail_truncation(self):
        export(self.db, self.binding, self.root / "exports", 101, 200)
        base = self.root / "exports/shared-editor/windows/1-0-0"
        self.assertEqual(json.loads((base / "summary.json").read_text())["log_records"], 0)
        export(self.db, self.binding, self.root / "exports", 0, 200, max_rows=1)
        details = self.details(base)
        self.assertEqual(details["total_records"], 2)
        self.assertEqual(details["returned_records"], 1)
        self.assertTrue(details["truncated"])

    def enrollment(self):
        apps = self.root / "service/apps"
        def save(path, strings, receipt=False):
            path.parent.mkdir(parents=True, exist_ok=True)
            data = struct.pack("<Q", 1)
            for value in strings:
                raw = value.encode()
                data += struct.pack("<Q", len(raw)) + raw
            if receipt:
                data += struct.pack("<Q", 100)
            path.write_bytes(data)
        binding = self.one
        common = [binding[k] for k in ("application", "platform", "release", "product")]
        save(apps / "shared-editor/telemetry-builds/windows/1-0-0",
             common + [binding["build_commit"]])
        path = apps / "shared-editor/telemetry-bindings/windows/1-0-0" / binding["source_uid"]
        save(path, common + [binding["source_uid"], binding["build_commit"]], True)
        return apps, path

    def test_automatic_authenticated_enrollment_matches_captured_rows(self):
        apps, path = self.enrollment()
        result = export(self.db, None, self.root / "exports", 0, 200, enrollments=apps)
        self.assertEqual(result[0]["matched_records"], 2)
        self.assertEqual(enrolled_bindings(apps)[0]["source_uid"], self.one["source_uid"])

    def test_delayed_cross_release_epochs_do_not_follow_receipt_time(self):
        a, b = "a" * 64, "b" * 64
        with closing(sqlite3.connect(self.db)) as db:
            db.execute("ALTER TABLE records ADD COLUMN build_id TEXT DEFAULT ''")
            db.execute("UPDATE records SET build_id=?,received=190 WHERE id=1", (a,))
            db.execute("INSERT INTO records VALUES(7,'editor','10000000000000000000000000000001','rev-a','apptraverse','log','info',90,17,'new-r1-arrives-first',0,'{}',?)", (b,))
            db.commit()
        apps = self.root / "epoch-service/apps"
        def record(path, strings, timestamp=None):
            path.parent.mkdir(parents=True, exist_ok=True)
            data = struct.pack("<Q", 2)
            for value in strings:
                raw = value.encode()
                data += struct.pack("<Q", len(raw)) + raw
            if timestamp is not None:
                data += struct.pack("<Q", timestamp)
            path.write_bytes(data)
        for release, epoch in [("r0", a), ("r1", b)]:
            common = ["shared-editor", "windows", release, "editor"]
            record(apps / "shared-editor/telemetry-builds/windows" / release, common + ["rev-a", epoch])
            record(apps / "shared-editor/telemetry-bindings/windows" / release / self.one["source_uid"],
                   common + [self.one["source_uid"], "rev-a", epoch], 120)
        output = self.root / "epoch-exports"
        export(self.db, None, output, 0, 200, enrollments=apps)
        old = self.details(output / "shared-editor/windows/r0")
        new = self.details(output / "shared-editor/windows/r1")
        self.assertEqual([row["message"] for row in old["records"]], ["own"])
        self.assertEqual([row["message"] for row in new["records"]], ["new-r1-arrives-first"])
        self.assertEqual(old["attribution_scope"], "release")
        self.assertEqual(new["attribution_scope"], "release")
        # Unscoped historical metrics were not relabeled to either latest R.
        self.assertEqual(old["total_records"] + new["total_records"], 2)

    def test_enrollment_path_cannot_reassign_another_sender(self):
        apps, path = self.enrollment()
        path.rename(path.with_name("10000000-0000-0000-0000-000000000002"))
        with self.assertRaisesRegex(ValueError, "scope"):
            enrolled_bindings(apps)


if __name__ == "__main__":
    unittest.main()
