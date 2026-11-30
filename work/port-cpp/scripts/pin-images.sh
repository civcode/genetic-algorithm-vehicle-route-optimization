#!/usr/bin/env bash
# Record the exact toolchain images and resolved package versions used for this milestone.
# Local builds have no registry digest, so the image *ID* is recorded; when images are pushed to a
# registry (GitHub Actions), the RepoDigest is added alongside it.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$(cd "$HERE/.." && pwd)/docker/images.lock.json"

python3 - "$OUT" "vrp-cpp-dev:local" "vrp-cpp-ci:local" "octave-parity" <<'PY'
import json, subprocess, sys

out, refs = sys.argv[1], sys.argv[2:]

def inspect(reference):
    id_ = subprocess.run(["docker", "inspect", "--format", "{{.Id}}", reference],
                         capture_output=True, text=True)
    if id_.returncode != 0:
        return {"reference": reference, "image_id": None, "status": "not built", "toolchain": None}
    image_id = id_.stdout.strip()
    toolchain = subprocess.run(["docker", "run", "--rm", "--entrypoint", "cat", reference, "/opt/toolchain.txt"],
                               capture_output=True, text=True)
    return {
        "reference": reference,
        "image_id": image_id,
        "status": "built locally",
        "toolchain": toolchain.stdout.splitlines() if toolchain.returncode == 0 else None,
    }

json.dump({"schema_version": 1,
           "note": "image_id is the local build id; record repo_digest when images are pushed to a registry",
           "images": [inspect(r) for r in refs]}, open(out, "w"), indent=2)
print(open(out).read())
PY
cat "$OUT"
