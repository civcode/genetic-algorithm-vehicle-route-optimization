#!/usr/bin/env bash
# Verify (and if necessary re-fetch) the pinned third-party C++ archives listed in
# docker/deps-manifest.json. FetchContent verifies the same sha256 at configure time.
#
# Usage: scripts/fetch-deps.sh [--verify-only]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MANIFEST="$ROOT/docker/deps-manifest.json"
DEPS_DIR="$ROOT/docker/deps"
VERIFY_ONLY=0
[[ "${1:-}" == "--verify-only" ]] && VERIFY_ONLY=1

command -v sha256sum >/dev/null || { echo "sha256sum required" >&2; exit 1; }
command -v python3  >/dev/null || { echo "python3 required to read the manifest" >&2; exit 1; }

mapfile -t ENTRIES < <(python3 - "$MANIFEST" <<'PY'
import json, sys
data = json.load(open(sys.argv[1]))
for d in data["dependencies"]:
    print("\t".join([d["name"], d["local_file"], d["sha256"], d["upstream_url"], str(d["bytes"])]))
PY
)

mkdir -p "$DEPS_DIR"
rc=0
for entry in "${ENTRIES[@]}"; do
  IFS=$'\t' read -r name local sha url bytes <<< "$entry"
  path="$ROOT/$local"
  if [[ ! -f "$path" ]]; then
    if [[ $VERIFY_ONLY -eq 1 ]]; then
      echo "MISSING  $name  $local" >&2; rc=1; continue
    fi
    echo "FETCH    $name  <- $url"
    if command -v curl >/dev/null; then curl -fsSL "$url" -o "$path"
    elif command -v wget >/dev/null; then wget -q "$url" -O "$path"
    else echo "curl or wget required to fetch $url" >&2; exit 1; fi
  fi
  actual="$(sha256sum "$path" | cut -d' ' -f1)"
  if [[ "$actual" != "$sha" ]]; then
    echo "HASH MISMATCH $name: expected $sha got $actual" >&2; rc=1
  else
    printf 'OK       %-8s %-10s %s bytes\n' "$name" "$(basename "$path")" "$bytes"
  fi
done
exit $rc
