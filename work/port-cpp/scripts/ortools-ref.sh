#!/usr/bin/env bash
# Independent OR-Tools reference costs for the frozen contracts (test-only).
#
#   scripts/ortools-ref.sh                       # six AUGER instances, 120 s each
#   scripts/ortools-ref.sh --instances 711 --time-limit 300
#
# Everything runs in the pinned vrp-ortools image; nothing is installed on the host.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec "$here/docker.sh" run --rm ortools python /work/tools/ortools_reference.py "$@"
