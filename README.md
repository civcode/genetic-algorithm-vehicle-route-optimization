# Genetic Algorithm — Vehicle Route Optimization

Port of the 2009 "Vehicle routing problem for 7-Eleven stores" project (MATLAB) to a
**C++17 optimization core** with a **Python toolchain** for pre-processing, validation and
visualization.

**Status:** implementation in progress — milestones M0–M5 are tagged (`v0.5-sequential-pipeline`):
frozen data contracts, containerized C++ build, graph/Dijkstra parity, exact splitting-DP parity, and a
sequential three-stage GA pipeline that runs the full 189-node instance end to end.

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

## Build and run

* C++ builds and runs inside Docker containers; dependencies (Catch2, cxxopts, oneTBB) are pinned
  through CMake `FetchContent` (`work/port-cpp/docker/deps-manifest.json`).
* Python tooling lives in a project venv and provides conversion, validation, distance-matrix
  rebuild, plots and map overlays.

```bash
work/port-cpp/scripts/docker.sh build cpp-dev          # build the toolchain image
work/port-cpp/scripts/ci.sh --no-tbb                   # release -Werror build + tests + ASan run
work/port-cpp/scripts/docker.sh run --rm cpp-dev \
    bash -c 'cd /work/cpp && /work/build-dev/app/vrp-cli run --config config/parity_code.json'
```

`vrp-cli` commands: `version`, `info`, `check` (gates V1+V2+V4), `verify-graph` (V1+V2),
`verify-split` (V4), `tsp` (stage 1), `vrp` (stages 1–2), `run` (all three stages). Options:
`--config`, `--instance`, `--seed`, `--generations`, `--backend`, `--threads`, `--out`, `--init`,
`--two-opt`, `--verbose`, `--no-write`.

Python toolchain (`vrptools`, in the project venv from `work/port-cpp/python`):

```bash
.venv/bin/python -m vrptools run --config parity_code.json --seed 20090614   # drives vrp-cli in Docker
.venv/bin/python -m vrptools sweep --config smoke.json --seeds 10            # gate V6 seed sweep
.venv/bin/python -m vrptools compare <run>   # gates V5/V7 against reference/published_results.json
.venv/bin/python -m vrptools plot <run>      # convergence + per-trip charts
.venv/bin/python -m vrptools map <run>       # route overlay on the 2009 map, one colour per truck
.venv/bin/python -m vrptools report <run>    # Markdown summary next to run.json
```

Run configurations live in `work/port-cpp/cpp/config/`:

| Configuration | Meaning |
|---|---|
| `parity_code.json` | the settings read out of the archived driver (`xMain_tests_711.m`), budgets 1000 / 100000 / 1000 |
| `parity_code_two_opt.json` | the archived but inactive stage-1 branch that enabled 2-opt |
| `parity_deck.json` | the presentation deck's generation budgets 250000 / 200000 / 5000 |
| `benchmark.json` | AUGER benchmark runs (stage 3 disabled) for gates V5/V6 |
| `smoke.json` | short run used by CI and the end-to-end tests |

## Validation strategy (summary)

Exact golden values exist for the data and graph layers — the legacy shortest-path tree
(`optPathData`) is reproduced by an independent Dijkstra to 0.0000 px. Solver quality is gated
against published benchmark optimums and the original project's own GA results; details and the
gate list V0–V8 are in §15 of the concept document.

## License

MIT — see `LICENSE`. Third-party libraries and their licenses are listed in §16.6 of the concept
document.
