"""Relink an existing Ninja packer with one replacement codec, outside its build tree."""
import argparse
from pathlib import Path
import shlex
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--build-dir", required=True)
parser.add_argument("--codec-archive", required=True)
parser.add_argument("--output", required=True)
args = parser.parse_args()
build = Path(args.build_dir).resolve()
codec = Path(args.codec_archive).resolve()
output = Path(args.output).resolve()
try:
    output.relative_to(build)
except ValueError:
    pass
else:
    parser.error("Output must be outside the existing product build")
if output.exists() or not codec.is_file() or not (build / "build.ninja").is_file():
    parser.error("Expected an existing Ninja build/archive and a new output path")
commands = subprocess.run(["ninja", "-C", str(build), "-t", "commands", "shared_editor_pack"],
                          check=True, text=True, capture_output=True).stdout.splitlines()
tokens = shlex.split(commands[-1])
if tokens[:2] == [":", "&&"]:
    tokens = tokens[2:]
if tokens[-2:] == ["&&", ":"]:
    tokens = tokens[:-2]
if any(item in {"&&", ";", "|", ">", "||"} for item in tokens) or tokens.count("-o") != 1:
    parser.error("Unsupported linker command; no shell command was executed")
position = tokens.index("-o") + 1
if Path(tokens[position]).name != "shared_editor_pack":
    parser.error("Unexpected original output")
replaced = 0
for index, token in enumerate(tokens):
    if Path(token).name == "libapptraverse_lzma1.a":
        tokens[index] = str(codec)
        replaced += 1
if replaced != 1:
    parser.error("Expected exactly one native LZMA1 archive")
tokens[position] = str(output)
output.parent.mkdir(parents=True, exist_ok=True)
subprocess.run(tokens, cwd=build, check=True)
print("RELINKED_PACKER", output)
