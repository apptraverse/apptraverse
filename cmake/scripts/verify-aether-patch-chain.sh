#!/usr/bin/env bash
# Use the same pin selection, isolated archive and evidence checks as the
# native verifier. --variant default|x86 and --source-git-dir are forwarded.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HAS_SOURCE=false
for arg in "$@"; do
  case "$arg" in
    --source-git-dir|--source-git-dir=*) HAS_SOURCE=true ;;
    --help|-h) exec "${PYTHON:-python3}" "$ROOT/cmake/scripts/verify-aether-patch-chain.py" "$@" ;;
  esac
done
if ! "$HAS_SOURCE"; then
  # Preserve the no-arguments online entry point. The bare clone is private to
  # this invocation; existing dependency caches are never checked out/patched.
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/aether-patch-source-XXXXXXXX")"
  git clone --bare https://github.com/aethernetio/aether-objects.git "$WORK/source.git"
  set -- "$@" --source-git-dir "$WORK/source.git"
fi
exec "${PYTHON:-python3}" "$ROOT/cmake/scripts/verify-aether-patch-chain.py" "$@"
