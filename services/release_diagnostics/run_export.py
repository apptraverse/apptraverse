"""systemd entry point; prints scope counts only, never log records or credentials."""
import os
import time
from export_scoped import canonical, export

window = int(os.environ.get("RECEIPT_WINDOW_SECONDS", "86400"))
if window < 0:
    raise SystemExit("RECEIPT_WINDOW_SECONDS must be nonnegative")
try:
    reports = export(
        os.environ.get("COLLECTOR_INDEX", "/var/lib/aether-services/index.sqlite3"),
        os.environ.get("HISTORICAL_BINDINGS") or None,
        os.environ.get("EXPORT_DIR", "/var/lib/apptraverse-release-diagnostics"),
        since=max(0, time.time() - window) if window else 0,
        max_rows=int(os.environ.get("DETAIL_MAX_ROWS", "500")),
        enrollments=os.environ.get("ENROLLMENTS_DIR", "/var/lib/apptraverse-diagnostic-attribution"))
except ValueError as error:
    if str(error) != "No explicit emitter bindings; refusing to infer ownership":
        raise
    print(canonical(dict(status="waiting-for-authenticated-enrollment", exports=[])))
else:
    print(canonical(dict(status="exported", exports=reports)))
