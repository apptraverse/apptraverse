"""Local test-only second-UID read probe; run as root against a retained native fixture."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--fixture", required=True)
args = parser.parse_args()
fixture = Path(args.fixture).resolve()
if os.geteuid() != 0:
    parser.error("This isolated UID-drop probe requires local test root")
if fixture.parent != Path("/tmp").resolve() or not fixture.name.startswith("distribution-test-"):
    parser.error("Expected a native test fixture directly inside /tmp")
store = fixture / "distribution/apps/app-shared-editor"
if not (store / "catalog.bin").is_file() or not (fixture / "distribution-apps.conf").is_file():
    parser.error("Native fixture is incomplete")
publisher_uid = store.stat().st_uid
shared_gid = store.stat().st_gid
if publisher_uid == 0 or store.is_symlink():
    parser.error("Fixture must belong to the unprivileged native test publisher")
# Only permit traversal through this test fixture's three outer directories.
# Public app/output modes are production results and are never changed here.
for path in [fixture, fixture / "distribution", fixture / "distribution/apps"]:
    if path.is_symlink() or path.stat().st_uid != publisher_uid:
        parser.error("Unexpected fixture owner/path")
    path.chmod(0o711)
reader_uid = 65534 if publisher_uid != 65534 else 65533

def drop():
    os.setgroups([])
    os.setgid(shared_gid)
    os.setuid(reader_uid)

probe = r"""
from pathlib import Path
import os,sys
root=Path(sys.argv[1])
if os.getuid()==int(sys.argv[2]): raise AssertionError('Provider UID was not changed')
store=root/'distribution/apps/app-shared-editor'
catalog=(store/'catalog.bin').read_bytes()
supply=(store/'images/R0/full.ats').read_bytes()
large=(store/'fixtures/large.ats').read_bytes()
approved=(root/'distribution/apps/app-approved/catalog.bin').read_bytes()
if not catalog or supply!=b'sup' or len(large)!=48*1024*2+17 or not approved:
    raise AssertionError('Public output could not be read intact')
for path in [root/'bootstrap',root/'distribution-apps.conf',
             store/'publication-uploads/10000000-0000-0000-0000-000000000003/r0/owner']:
    try: path.read_bytes()
    except PermissionError: pass
    else: raise AssertionError('Private fixture metadata readable by provider UID')
print('DISTRIBUTION_SECOND_UID_READ_PASS')
"""
result = subprocess.run([sys.executable, "-c", probe, str(fixture), str(publisher_uid)],
                        preexec_fn=drop, check=False)
raise SystemExit(result.returncode)
