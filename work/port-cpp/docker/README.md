# Containerized C++ development (milestone M2)

Everything C++ — configure, build, test, debug, benchmark — happens inside these containers.
Nothing C++ is installed on the host. Design rationale: `../../port-to-cpp-concept.md` §16.

## Layout

| Path | Meaning |
|---|---|
| `/work` | `work/port-cpp` bind-mounted (canonical path in dev and CI) |
| `/work/data`, `/work/reference` | frozen contracts, mounted **read-only** |
| `/work/legacy` | `legacy/matlab` (parity source), read-only |
| `/opt/vrp-deps` | named volume: FetchContent source + build cache (keeps ~1 GB out of the repo) |
| `/opt/ccache` | named volume: compiler cache |
| `/ci/build`, `/ci/results` | CI build tree and artifacts (CI mounts `/work` read-only, so its outputs live here) |

Containers run as the host uid/gid `1000:1000`, so `build-dev/` and any artifact written into the
project tree is host-owned.

## Commands

All docker usage goes through `scripts/docker.sh` (this machine has a read-only `~/.docker`, so the
wrapper redirects `BUILDX_CONFIG`/`DOCKER_CONFIG` to `/tmp`).

```bash
scripts/fetch-deps.sh                 # verify / re-fetch pinned dependency archives (sha256)
scripts/docker.sh build cpp-dev cpp-ci

# edit–compile–test loop (build-dev/ is on the host, ccache-backed)
scripts/docker.sh run --rm cpp-dev cmake -B build-dev -S cpp -G Ninja -DCMAKE_BUILD_TYPE=Debug
scripts/docker.sh run --rm cpp-dev cmake --build build-dev
scripts/docker.sh run --rm cpp-dev ctest --test-dir build-dev --output-on-failure
scripts/docker.sh run --rm cpp-dev ./build-dev/app/vrp-cli info
scripts/docker.sh run --rm cpp-dev gdb ./build-dev/app/vrp-cli

# full CI pass: release build with -Werror, ASan run, tracer bullet (fixed 8 CPU budget)
scripts/ci.sh
scripts/ci.sh --tbb                   # same with the oneTBB backend enabled

# regenerate the splitting golden values from the archived MATLAB code (Octave container)
scripts/golden-split.sh

scripts/pin-images.sh                 # write docker/images.lock.json (image ids + toolchain versions)
```

## Toolchain (from `images.lock.json`)

Ubuntu 24.04 base, g++ 13.3.0-6ubuntu2~24.04.1, cmake 3.28.3-1build7, ninja 1.11.1,
gdb 15.1, valgrind 3.22.0, ccache 4.9.1, libasan8/libubsan1 14.2.0.
`/opt/toolchain.txt` inside the image carries the same facts, and `vrp-cli --version` prints the
compiler plus the backend that the binary actually links.

## Dependencies

Catch2 3.16.1, cxxopts 3.3.1 and oneTBB 2023.2.0 are fetched by CMake `FetchContent` from
`docker/deps/*.tar.gz` with `URL_HASH SHA256` (the same digests as `docker/deps-manifest.json`).
`compose.yaml` exports `CATCH2_ARCHIVE` / `CXXOPTS_ARCHIVE` / `TBB_ARCHIVE`, and
`cpp/cmake/dependencies.cmake` bridges them into the CMake cache, so container builds need no
network. If no archive is given it falls back to the upstream URL unless
`-DVRP_ALLOW_NETWORK_FALLBACK=OFF`.

## Verified on 2026-11-30

- `cpp-dev` and `cpp-ci` images build; 14 Catch2 tests pass (release `-Werror`, debug, and ASan).
- `-DVRP_ENABLE_TBB=ON` configures and builds oneTBB 2023.2.0 from the pinned archive, and the
  determinism test (`reduce_sum` sequential == TBB, exact equality) passes.
- gdb sets breakpoints (`SYS_PTRACE` present); `valgrind -q` on `vrp-cli info` reports no errors.
- Tracer bullet: `vrp-cli --version` and `vrp-cli info` read `/work/data` and reproduce the audited
  instance facts (189 nodes, capacity 500, demand 3200, implied 7 vehicles, 15 / 1470.5 / 3661 px).
- `vrp-cli run` exits 3 with a milestone pointer instead of pretending the pipeline exists.

## Deviations from the concept sketch (§16.2)

- CI build/artifact directories are `/ci/build` and `/ci/results`, not `/work/build-ci`: a mountpoint
  cannot be created inside the read-only `/work` mount.
- `mem_limit` is the service key (compose spec rejects service-level `memory`).
- `octave-parity` is behind the compose profile `parity` and is now pulled (gnuoctave/octave:9.1.0,
  ≈450 MB unpacked). `scripts/golden-split.sh` runs `octave/golden_split.m` in it to regenerate
  `reference/split_golden.csv` from the archived MATLAB splitting code; C++ builds never touch it.
- Relative volume paths resolve against the directory holding `compose.yaml` (`work/port-cpp/docker/`),
  so the legacy mount is `../../../legacy/matlab:/work/legacy:ro`. A wrong level does not fail loudly:
  Docker creates an empty mount point instead (that cost an hour of debugging). Octave cannot run
  `extractVRP_Solution.m` when tours + 1 > n (it relies on MATLAB's implicit cell growth), so the golden
  harness records an `extraction_check` status per row.
- Images are pinned by local image id today; `RepoDigest` pinning lands when images are pushed to a
  registry (GitHub Actions, roadmap §CI).

## Disk hygiene

`/var/lib/docker` is at 87 % on this machine. Keep to these images, prune between milestones:

```bash
docker builder prune -f            # build cache
docker system prune -f             # dangling images/containers
```
