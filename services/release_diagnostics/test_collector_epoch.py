import importlib.util
from contextlib import closing
from pathlib import Path
import sqlite3
import tempfile
import unittest

class CollectorEpochMigration(unittest.TestCase):
    def test_existing_records_are_preserved_and_not_given_a_release_epoch(self):
        module_path = Path(__file__).parent / "collector/server.py"
        spec = importlib.util.spec_from_file_location("scoped_collector_control", module_path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        with tempfile.TemporaryDirectory(prefix="collector-epoch-test-") as directory:
            root = Path(directory).resolve()
            data = root / "data"
            data.mkdir()
            database = data / "index.sqlite3"
            with closing(sqlite3.connect(database)) as db:
                db.execute("CREATE TABLE index_meta(key TEXT PRIMARY KEY,value INTEGER)")
                db.execute("INSERT INTO index_meta VALUES('engine',3)")
                db.execute("CREATE TABLE records(id INTEGER PRIMARY KEY,module TEXT,product TEXT,source TEXT,commit_id TEXT,kind TEXT)")
                db.execute("INSERT INTO records VALUES(1,'apptraverse','old-product','source','commit','log')")
                db.commit()
            module.Control(data, root / "store", root / "received", root / "catalogs", "unused-inspector")
            with closing(sqlite3.connect(database)) as db:
                row = db.execute("SELECT id,product,build_id FROM records").fetchone()
                self.assertEqual(row, (1, "old-product", ""))
                self.assertEqual(db.execute("SELECT value FROM index_meta WHERE key='engine'").fetchone()[0], 3)

if __name__ == "__main__":
    unittest.main()
