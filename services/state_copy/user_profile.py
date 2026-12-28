# SPDX-License-Identifier: Apache-2.0
"""Transfer only AppTraverse USER through a State Copy application namespace."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import uuid


CHUNK = 240 * 1024


class Client:
    def __init__(self, binary, profile, parent, service, app, loopback=()):
        self.command = [str(binary), *loopback, "request", str(profile), parent, service]
        self.app = app

    def request(self, operation, *args):
        prefix = f"SC1\t{uuid.uuid4()}\t"
        frame = prefix + "\t".join((operation, self.app, *args)) + "\n"
        response = subprocess.run(self.command, input=frame, text=True, capture_output=True,
                                  timeout=165, check=False)
        line = response.stdout.rstrip("\r\n")
        if not line.startswith(prefix):
            raise RuntimeError(f"{operation}: no correlated reply")
        status, *result = line[len(prefix):].split("\t")
        if response.returncode or status != "OK":
            raise PermissionError(f"{operation}: {status}")
        return result

    def save(self, directory):
        data = (Path(directory) / "user.bin").read_bytes()
        if not data or len(data) > CHUNK * 4095:
            raise ValueError("USER is empty or too large for one tree")
        tree = str(uuid.uuid4())
        self.request("CREATE", tree)
        header = f"USER1 {len(data)} {hashlib.sha256(data).hexdigest()}"
        parent = str(uuid.uuid4())
        self.request("ADD", tree, "", parent, header.encode("ascii").hex())
        for offset in range(0, len(data), CHUNK):
            node = str(uuid.uuid4())
            self.request("ADD", tree, parent, node, data[offset:offset + CHUNK].hex())
            parent = node
        return tree

    def restore(self, tree, directory):
        directory = Path(directory)
        destination = directory / "user.bin"
        if destination.exists():
            raise FileExistsError("Existing USER must be preserved")
        children = {}
        cursor = ""
        while True:
            page = self.request("LIST", tree, cursor)
            for entry in page:
                node, parent = entry.split(":")
                if parent in children or node <= cursor:
                    raise ValueError("Expected a linear USER snapshot")
                children[parent] = node
                cursor = node
            if len(page) < 64:
                break
        parent = children.pop("")
        header, = self.request("GET", tree, parent)
        version, size, digest = bytes.fromhex(header).decode("ascii").split()
        size = int(size)
        if version != "USER1" or not 0 < size <= CHUNK * 4095:
            raise ValueError("Unsupported USER snapshot")
        directory.mkdir(mode=0o700, parents=True, exist_ok=True)
        hasher = hashlib.sha256()
        total = 0
        with tempfile.TemporaryDirectory(dir=directory) as staging:
            pending = Path(staging) / "user.bin"
            with pending.open("wb") as output:
                while parent in children:
                    parent = children.pop(parent)
                    value, = self.request("GET", tree, parent)
                    chunk = bytes.fromhex(value)
                    if len(chunk) != min(CHUNK, size - total) or not chunk:
                        raise ValueError("Unexpected USER chunk")
                    output.write(chunk)
                    total += len(chunk)
                    hasher.update(chunk)
                if children or total != size or hasher.hexdigest() != digest:
                    raise ValueError("Incomplete or inconsistent USER snapshot")
                output.flush()
                os.fsync(output.fileno())
            # Publish only the verified file, without replacing a concurrent writer.
            os.link(pending, destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("binary", "profile", "parent", "service", "app"):
        parser.add_argument("--" + option, required=True)
    parser.add_argument("--loopback-port", type=int)
    parser.add_argument("--root-key-file", type=Path)
    commands = parser.add_subparsers(dest="operation", required=True)
    commands.add_parser("save").add_argument("directory")
    for name in ("share", "unshare", "copy", "restore"):
        command = commands.add_parser(name)
        command.add_argument("tree")
        command.add_argument("argument")
    args = parser.parse_args()
    if (args.loopback_port is None) != (args.root_key_file is None):
        parser.error("loopback port and public key file must be supplied together")
    loopback = () if args.root_key_file is None else (
        "--loopback", str(args.loopback_port), args.root_key_file.read_text().strip())
    client = Client(args.binary, args.profile, args.parent, args.service, args.app, loopback)
    if args.operation == "save":
        print(client.save(args.directory))
    elif args.operation == "restore":
        client.restore(args.tree, args.argument)
    elif args.operation == "copy":
        client.request("COPY", args.tree, args.argument)
    else:
        client.request(args.operation.upper(), args.tree, "", args.argument)


if __name__ == "__main__":
    main()
