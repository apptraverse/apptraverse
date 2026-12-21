#!/usr/bin/env python3
"""Create an independent AppTraverse managed chat project."""

import argparse
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]
TEMPLATE = ROOT / "examples/managed_chat_starter"
CHAT = ROOT / "examples/shared_node_chat"


def create(destination):
    if destination.exists() or destination.is_symlink():
        raise FileExistsError(f"Project path already exists: {destination}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix=".managed-chat-", dir=destination.parent) as temporary:
        project = Path(temporary) / "project"
        project.mkdir()
        for name in ("CMakeLists.txt", "README.md", "AGENTS.md", ".gitignore", "release.py"):
            shutil.copyfile(TEMPLATE / name, project / name)
        shutil.copyfile(ROOT / "LICENSE", project / "LICENSE")
        for source, target in (("main_headless.cpp", "client.cpp"), ("main_managed.cpp", "shared_node.cpp"),
                               ("managed-release.json", "managed-release.json")):
            shutil.copyfile(CHAT / source, project / target)
        (project / "tools").mkdir()
        for name in ("publish_managed_shared_node.py", "test_managed_shared_node.py"):
            shutil.copyfile(ROOT / "tools" / name, project / "tools" / name)
        project.rename(destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="Path of the new project")
    args = parser.parse_args()
    destination = args.destination.absolute()
    try:
        create(destination)
    except OSError as error:
        parser.exit(1, f"Could not create project: {error}\n")
    print(destination)


if __name__ == "__main__":
    main()
