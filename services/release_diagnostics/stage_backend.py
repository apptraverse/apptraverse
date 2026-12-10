"""Refresh the source-only deployable backend; never copy state or binaries."""
import argparse
from pathlib import Path
import shutil

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source", required=True, help="authorized SimpleNote source directory")
args = parser.parse_args()
source = Path(args.source).resolve()
destination = Path(__file__).resolve().parent / "backend"
if not (source / "native/service.cpp").is_file() or not (source / "native/protocol.h").is_file():
    parser.error("Source is not the expected native release/account service")
copied = 0
for name in ["CMakeLists.txt", "LICENSE"]:
    target = destination / name
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source / name, target)
    copied += 1
for subdirectory in ["native", "web"]:
    for path in (source / subdirectory).iterdir():
        if path.is_file() and (path.suffix in {".h", ".cpp", ".py", ".js", ".html"} or path.name == "CMakeLists.txt"):
            target = destination / subdirectory / path.name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)
            copied += 1
common = Path(__file__).resolve().parents[2] / "examples/shared_editor"
for name in ["editor_private_input.h", "editor_private_input.cpp"]:
    shutil.copyfile(common / name, destination / "native" / name)
    copied += 1
print(f"Staged {copied} source files; no identities, state, credentials or build outputs")
