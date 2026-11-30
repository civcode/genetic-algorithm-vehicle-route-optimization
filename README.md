# Genetic Algorithm — Vehicle Route Optimization

Port of the 2009 "Vehicle routing problem for 7-Eleven stores" project (MATLAB) to a
**C++17 optimization core** with a **Python toolchain** for pre-processing, validation and
visualization.

**Status:** concept / analysis phase. No implementation yet.

## Problem

188 7-Eleven store positions plus one depot (189 nodes) extracted from a map image, distances
derived from a hand-built road skeleton (2852 nodes, 3081 edges). Vehicle capacity 500, total
demand 3200, 7 vehicles. Three-stage algorithm: TSP tour → capacity-feasible optimal split into
trips → per-trip optimization. All distances are map pixels on a 3520×2547 map;
`px_per_km ≈ 470` is the calibrated estimate.

## Repository layout

| Path | Content |
|---|---|
| `work/port-to-cpp-concept.md` | the porting concept: architecture, validation gates, environment, git policy |
| `work/port-cpp/roadmap.md` | implementation roadmap: milestones M0–M9, task breakdown, sequencing, Definition of Done |
| `work/port-cpp/` | the future project tree (docker config, dependency manifest; later `cpp/`, `python/`, `data/`, `reference/`) |
| `docs/` | documentation: archive audit, legacy inventory, problem model, legacy project report |
| `docs/SESSION_NOTES.md` | audit of the legacy archive: data files, coordinates, graph, distances, code inventory |
| `docs/MANIFEST.md` | inventory of the copied legacy archive |
| `docs/OPTIMIZATION_OBJECTIVE.md` | mathematical model (objective, constraints, notation) |
| `docs/REPORT.md` | legacy project report |

Large legacy material is intentionally **not** committed: `data/` (202 MB archive), `exports/`
(generated artifacts). See §17.2 of the concept document for the tracked-scope matrix.

## Planned build and run

* C++ builds and runs inside Docker containers; dependencies (Catch2, cxxopts, oneTBB) are pinned
  through CMake `FetchContent` (`work/port-cpp/docker/deps-manifest.json`).
* Python tooling lives in a project venv and provides conversion, validation, distance-matrix
  rebuild, plots and map overlays.

## Validation strategy (summary)

Exact golden values exist for the data and graph layers — the legacy shortest-path tree
(`optPathData`) is reproduced by an independent Dijkstra to 0.0000 px. Solver quality is gated
against published benchmark optimums and the original project's own GA results; details and the
gate list V0–V8 are in §15 of the concept document.

## License

MIT — see `LICENSE`. Third-party libraries and their licenses are listed in §16.6 of the concept
document.
