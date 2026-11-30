# Changelog

All notable changes to this project are documented here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
release tags `v0.x-<milestone>` as defined in §17.3 of `work/port-to-cpp-concept.md`.

## [Unreleased]

### Added
- `work/port-cpp/roadmap.md`: implementation roadmap — milestones `v0.1-frozen-data` … `v0.9-units-and-geo`,
  task breakdown T1.1–T9 with acceptance criteria mapped to gates V0–V8, 6-week sequencing for one
  developer (≈18–22 dev-days), Definition of Done, blocking decisions, and a start-here action list.
- `work/port-cpp/python/vrptools`: Python toolchain (conversion, validation, rebuild, freeze, checksums)
  with 10 pytest tests; no optimisation logic lives in Python.
- `work/port-cpp/data/`: frozen data contracts generated from the legacy MATLAB workspace —
  `instance.csv` (189 nodes, depot id 0 at row 1829 / col 2757, demand 3200, capacity 500),
  `store_to_node.csv`, `road_nodes.csv` (2852), `road_edges.csv` (3081 edges, 6-decimal weights),
  `distance_matrix.csv` (189×189, depot-first), `instance_meta.json`, `validation_report.json`.
- `work/port-cpp/reference/`: golden values and expected bands — `optpath_min_length.csv`,
  `optpath_predecessors.csv`, `rebuild_report.json`, `benchmarks.json` (6 AUGER instances with optimums
  and optimal route sets), `published_results.json`, `config_legacy.json`, `graph_facts.json`,
  `checksums.txt` (82 files).
- `legacy/matlab/`: committed frozen copy of the legacy MATLAB code and small data (4.8 MB) used to
  regenerate golden values.
- Project venv `.venv` (system-site-packages) with pinned `work/port-cpp/python/requirements.txt`.
- M2 container toolchain: `work/port-cpp/docker/Dockerfile` (Ubuntu 24.04, g++ 13.3, cmake 3.28.3,
  ninja, gdb, valgrind, ccache, sanitizer libs, uid 1000 identity, recorded `/opt/toolchain.txt`),
  `compose.yaml` (`cpp-dev`, `cpp-ci` with read-only sources + fixed 8-CPU budget, `octave-parity`
  behind the `parity` profile), `docker/.dockerignore`, `docker/images.lock.json`.
- `work/port-cpp/scripts/`: `docker.sh` (buildx/CLI state redirected because `~/.docker` is read-only),
  `fetch-deps.sh` (sha256 verification of pinned archives), `ci.sh` (release `-Werror` + ASan + tracer),
  `pin-images.sh` (image ids and resolved toolchain versions).
- `work/port-cpp/cpp/`: CMake skeleton with the seven domain libraries (`vrp_core`, `vrp_graph`,
  `vrp_io`, `vrp_parallel`, `vrp_genetic`, `vrp_vrp`, `vrp_pipeline`), `vrp_parallel_tbb` behind
  `VRP_ENABLE_TBB`, FetchContent pins with `URL_HASH` plus local-archive bridging, `vrp-cli`
  (cxxopts, positional `version|info|run`), and 7 Catch2 test files (14 test cases).
- `work/port-cpp/docker/README.md`: container layout, commands, toolchain ledger, verified results and
  the documented deviations from the concept sketch.

### Verified (gate results)
- **V0** data contract validation: 17/17 checks OK.
- **V1** rebuilt road-skeleton distances reproduce the legacy `optPathData` tree exactly: max difference
  0.000000 px, 100 % predecessor agreement, 39 unreachable nodes matched (source node 2437).
- **V2** rebuilt pairwise matrix within legacy rounding: max 0.500 px, 100 % within 1 px,
  min/mean/max 15 / 1471 / 3661 px — matching the archive audit.
- **M2 build environment**: 14 Catch2 cases pass inside `cpp-ci` in release with `-Werror` and under
  AddressSanitizer; oneTBB 2023.2.0 builds from its pinned archive with `VRP_ENABLE_TBB=ON` and
  `reduce_sum` is bit-identical between the sequential and TBB paths; gdb breakpoints work in-container;
  `valgrind -q vrp-cli info` reports no errors; `vrp-cli info` reproduces the audited instance facts
  (189 nodes, capacity 500, demand 3200, 7 implied vehicles, 15 / 1470.5 / 3661 px).

## [v0.0-concept] - 2026-11-30

### Added
- `work/port-to-cpp-concept.md` (revision 6): architecture for the C++ core plus Python toolchain,
  parallelization-ready design with an `ExecutionPolicy` seam and oneTBB backend plan, container
  build environment with FetchContent-pinned dependencies, legacy evidence inventory with validation
  gates V0–V8, and the git workflow policy.
- `docs/SESSION_NOTES.md`: audit of the legacy MATLAB archive — store coordinates and depot, road-skeleton
  graph (2852 nodes / 3081 edges), pairwise distance matrices, map images, and the mapping from
  store positions to image coordinates.
- `docs/MANIFEST.md`, `docs/OPTIMIZATION_OBJECTIVE.md`, `docs/REPORT.md`: legacy archive inventory and
  problem model; project documentation consolidated under `docs/` while `README.md`, `CHANGELOG.md`,
  `CONTRIBUTING.md` and `LICENSE` stay at the repository root.
- `work/port-cpp/docker/deps-manifest.json`: pinned third-party sources (Catch2 3.16.1,
  cxxopts 3.3.1, oneTBB 2023.2.0) with licenses and sha256 digests.
- Repository hygiene: `.gitignore` (excludes the 202 MB legacy archive, generated artifacts, secrets),
  `LICENSE` (MIT), `README.md`, `CHANGELOG.md`, `CONTRIBUTING.md`.

### Verified findings
- The legacy shortest-path tree `optPathData` is reproduced exactly (0.0000 px max difference,
  100 % predecessor agreement) by an independent Dijkstra over the reconstructed edge list when
  edge weights use full precision.
- Coordinates are image `(row, col)` pixels; the depot maps to road-skeleton node 2437.
- No saved 7-Eleven GA solution exists in the archive; parity for the GA stage must be regenerated.

### Not yet started
- `reference/` golden pack, Docker build environment files, C++ core, Python toolchain.
