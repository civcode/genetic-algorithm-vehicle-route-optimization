#!/usr/bin/env bash
# Regenerate reference/split_golden.csv with the legacy MATLAB splitting code inside octave-parity.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
"$HERE/docker.sh" --profile parity run --rm octave-parity \
  octave --no-gui --quiet --eval "warning('off','Octave:nearly-singular-matrix'); run('/work/octave/golden_split.m')"
