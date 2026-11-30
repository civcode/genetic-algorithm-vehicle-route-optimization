#!/usr/bin/env bash
# CI pass in the cpp-ci container: pinned CPU budget, read-only sources, build tree in a volume.
# Usage: scripts/ci.sh [--tbb]
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DK="$HERE/docker.sh"
TBB=OFF
[[ "${1:-}" == "--tbb" ]] && TBB=ON

echo "== build image =="
"$DK" build cpp-ci

echo "== release configure + build + tests (warnings as errors) =="
"$DK" run --rm cpp-ci sh -eu -c "
  cmake -B /ci/build -S cpp -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DVRP_ENABLE_TBB=$TBB -DVRP_WARNINGS_AS_ERRORS=ON
  cmake --build /ci/build
  ctest --test-dir /ci/build --output-on-failure
"

# The sanitizer pass is deliberately built without oneTBB: a sanitizer build that also runs 16 worker
# threads reports races the deterministic path does not have, and the three gate V8 cases skip there.
echo "== address-sanitizer pass =="
"$DK" run --rm cpp-ci sh -eu -c "
  cmake -B /ci/asan -S cpp -G Ninja -DCMAKE_BUILD_TYPE=Debug \
        -DVRP_SANITIZE=address -DVRP_WARNINGS_AS_ERRORS=ON -DVRP_ENABLE_TBB=OFF
  cmake --build /ci/asan
  ctest --test-dir /ci/asan --output-on-failure
"

echo "== tracer bullet =="
"$DK" run --rm cpp-ci sh -eu -c "/ci/build/app/vrp-cli --version && /ci/build/app/vrp-cli info"

echo "ci: OK"
