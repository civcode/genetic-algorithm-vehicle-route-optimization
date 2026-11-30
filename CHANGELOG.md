# Changelog

All notable changes to this project are documented here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
release tags `v0.x-<milestone>` as defined in §17.3 of `work/port-to-cpp-concept.md`.

## [Unreleased]

### Added
- `work/port-cpp/roadmap.md`: implementation roadmap — milestones `v0.1-frozen-data` … `v0.9-units-and-geo`,
  task breakdown T1.1–T9 with acceptance criteria mapped to gates V0–V8, 6-week sequencing for one
  developer (≈18–22 dev-days), Definition of Done, blocking decisions, and a start-here action list.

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
