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
`verify-split` (V4), `tsp` (stage 1), `vrp` (stages 1–2), `run` (all three stages) and `sweep` (the same
configuration over a seed range, optionally with concurrent seeds). Options: `--config`, `--instance`,
`--seed`, `--seeds`, `--parallel-seeds`, `--generations`, `--backend`, `--threads`, `--out`, `--init`,
`--two-opt`, `--verbose`, `--no-write`.

```bash
docker compose -f work/port-cpp/docker/compose.yaml run --rm cpp-dev \
  /work/build-tbb/app/vrp-cli sweep --config config/benchmark.json --instance A-n32-k5 \
  --seed 20090614 --seeds 30 --parallel-seeds 16 --out /work/results
```

Python toolchain (`vrptools`, in the project venv from `work/port-cpp/python`):

```bash
.venv/bin/python -m vrptools run --config parity_code.json --seed 20090614   # drives vrp-cli in Docker
.venv/bin/python -m vrptools sweep --config benchmark_large.json --instance A-n32-k5 \
    --seed 20090614 --seeds 30 --parallel-seeds 16                            # gate V6 seed sweep
.venv/bin/python -m vrptools seed-bench --config benchmark.json --instance M-n200-k17  # gate V8, seed axis
.venv/bin/python -m vrptools calibrate                                      # px/km, time model, gate V7 band
.venv/bin/python -m vrptools bench-metrics results/benchmark_pop40-M-n200-k17-sweep  # CVRPLIB metric re-scoring
.venv/bin/python -m vrptools export reference-parity_full-20090614 --format both     # GeoJSON / KML
scripts/ortools-ref.sh --instances all --time-limit 120                      # independent reference (test-only)
.venv/bin/python -m vrptools compare <run>   # gates V5/V7 against reference/published_results.json
.venv/bin/python -m vrptools plot <run>      # convergence + per-trip charts
.venv/bin/python -m vrptools map <run>       # route overlay on the 2009 map, one colour per truck
.venv/bin/python -m vrptools report <run>    # Markdown summary next to run.json
.venv/bin/python -m vrptools gate-status      # regenerate reference/gate-status.json (gates V0–V8)
.venv/bin/python -m vrptools parallel-bench --config parity_code.json --instance 711   # gate V8 matrix
```

## Parallel execution

Build with the pinned oneTBB (`cmake -DVRP_ENABLE_TBB=ON`, or `scripts/ci.sh --tbb`) and run with
`--backend tbb --threads N`. Fitness evaluation is parallel at crossover-pair and individual granularity;
selection, replacement, elitism and the ticket decisions stay sequential so the archived semantics and the
determinism guarantee survive. `vrptools parallel-bench` runs the same seed across backends and thread
budgets and checks that tour cost, total cost, trip count, per-trip lengths and the evaluation count are
identical, then reports the speed-up. Measured on the 7-Eleven instance: 60.7 s sequential, 12.7 s at 8
threads (4.78×), and slightly worse at 16 threads — population 20 only exposes ~20 independent evaluations
per generation, so the plateau is a property of the workload, not of the backend.

The other parallel axis has no such ceiling: `vrp-cli sweep --seeds N --parallel-seeds K` (also reachable as
`vrptools sweep --parallel-seeds K`) solves whole pipelines concurrently, and independent seeds share no
state. 8 seeds of M-n200-k17 run 50.2 s with one seed at a time and 6.6 s with 8 concurrent seeds (7.59×),
with identical per-seed costs, trips and evaluation counts at every worker count — `vrptools seed-bench`
measures and stores that matrix for gate V8. That is what made 30-seed sweeps affordable, which is now the
evidence behind gates V5 and V6.

Run configurations live in `work/port-cpp/cpp/config/`:

| Configuration | Meaning |
|---|---|
| `parity_full.json` | **the authoritative 7-Eleven reference**: the archived code's own rates, population, elitism and 2-opt switches, with budgets 250000 / 400000 / 5000 so the search actually converges |
| `parity_code.json` | the same archived settings at the budgets written in the archived driver (`xMain_tests_711.m`): 1000 / 100000 / 1000 |
| `parity_code_big.json` | archived settings with only stage 2 raised, to 400000 generations |
| `parity_code_trip2opt.json` | the same archived budgets with 2-opt enabled in the per-trip stage |
| `parity_code_two_opt.json` | the archived but inactive stage-1 branch that enabled 2-opt |
| `parity_deck.json` | the presentation deck's generation budgets 250000 / 200000 / 5000 |
| `benchmark.json` | the archived benchmark driver settings (`xMain_tests_benchmark2.m`): 50 / 10000 / 1000 with stage-1 2-opt every generation, 15 neighbours |
| `benchmark_tuned.json` | our benchmark budgets 3000 / 30000 / 5000 |
| `benchmark_large.json` | 3000 / 120000 / 10000, the budget that reaches the quality band on five of the six instances |
| `benchmark_xlarge.json` | 5000 / 250000 / 20000 at population 30, budget probe for M-n200-k17 |
| `smoke.json` | short run used by CI and the end-to-end tests |

### What "parity" means here

`parity_full.json` is the parity reference for the 7-Eleven case: the archived algorithm with the archived
settings, given enough generations. It reproduces both published figures — a 31 263 px tour against the
published 67.2 km (31 592 px) and a 44 229 px total (94.08 km) against the published 92.98 km, with 7 trips —
so fidelity to the archived code and reproduction of the published number are the same claim. The archived
budgets in `parity_code.json` are kept as evidence of what the archived script actually produces when run as
written (46 479 px, 6.3 % above the published total): stage 1 at 1000 generations costs about 15 ms and lands
21 % above the published tour, while the same settings at 250 000 generations cost 3.6 s and land 1 % below it.
The published numbers therefore cannot have come from the archived budget, which is a finding about the legacy
project rather than a deviation of this port.

## Units, calibration and the operating-time model

`vrptools calibrate` writes `reference/calibration.json`, which is where the pixel world and the published
kilometre/hour world are tied together.

- **Scale.** The archive publishes exactly one px/km pair: the optimal tour, 67.2 km = 31 592 px, i.e.
  470.12 px/km. That is the adopted calibration, and it implies an effective 2.13 km/h at the archived
  `k1 = 0.001 h/px`.
- **Operating time.** `extractVRP_Solution.m` reports `hours = distance_px * k1 + stops * k2` with
  `k1 = 0.001 h/px` and `k2 = 0.01 h/stop`; `T = 8 h` is only used by the optional extended splitter as
  `cost * k1 < T`, and the archived GA fitness path (capacity-only splitting) never applies it.
- **Independent check.** Regressing the presentation's seven trip hours on its seven trip lengths gives
  0.4775 h/km with R² = 0.9972 and an intercept of 0.268 h. Read back through the model, the slope is
  477.5 px/km (1.6 % from the tour anchor) and the intercept is 26.8 stops per trip against 26.9 published
  (188 stores over 7 trips) - so the published hours really do come from that model, and the two published
  quantities agree with each other. Distances in this project therefore carry about a 2 % calibration
  uncertainty.
- **Gate V7 band.** It is no longer a chosen margin: the presentation reports five 711 test runs between
  92.88 and 95.985 km, which at the calibrated scale is **43 665 - 45 124 px**, a 3.34 % run-to-run spread of
  the archived solver itself.

## Export, and the benchmark distance metric

`vrptools export <run> --format geojson|kml` writes the solution with geometry that follows the road
skeleton. The archive is **not georeferenced** - `storeCoord` and `nodeCoordList` are pixels of
`final_edit_map_area.jpg`, and no world file, lat/lon field or scale bar exists anywhere in it - so exports
stay in the map's own pixel CRS and say so. `reference/geo_calibration.json` is the seam: two
`(row_px, col_px) -> (lon, lat)` anchors determine a similarity transform exactly, more are fitted
least-squares with the residuals reported, and a calibrated export becomes WGS84 with a KML GroundOverlay of
the legacy study map.

`vrptools bench-metrics` keeps the benchmark gates honest about units. The port and the legacy solver both
sum **unrounded** Euclidean distances (which is why the archived GA results are fractional), while CVRPLIB's
published optima use TSPLIB `EUC_2D`, `floor(d + 0.5)` per edge. The archive's optimum table (787, 944,
1766, 553, 1170, 1373) is a third thing again: historical AUGER-era bounds. Current CVRPLIB best-known costs
are 784, 944, 1763, 549, 1162 and 1275. Gates V5/V6 deliberately stay parity gates - "does the port behave
like the legacy solver against the bounds the legacy used" - and the modern gaps are reported as information
in `reference/benchmark_metric.json`.

## Population, quality and the parallel ceiling

`benchmark_pop40.json` is `benchmark_large` with population 40 instead of 20, and it is now the best quality
configuration: with 30 seeds it puts all six AUGER instances inside the archived band at the best run, and
the M-n200-k17 best run moves from +3.24 % to -0.60 % (on the port's unrounded metric; +6.04 % above the
modern CVRPLIB best-known cost on the rounded metric). It also moves the parallel ceiling, which is set by
how many independent evaluations a generation exposes: 6.81× at 16 threads with population 40, against
4.6-4.8× at 8 threads with population 20.

## Independent reference solver (test-only)

`scripts/ortools-ref.sh` runs Google OR-Tools' routing model against the same frozen distance matrices, in a
pinned container (`docker/Dockerfile.ortools`, `ortools==9.14.6206`). It is deliberately outside the
`vrptools` package, is never imported by the port, and feeds no gate: its only job is to answer "how good is
the port's answer in absolute terms", which the archive cannot answer because its own optimum table is
historical AUGER-era data.

Costs below are on the port's unrounded metric. Port column is `benchmark_pop40`, best of 30 seeds; OR-Tools
is a 120 s guided-local-search bound (not a proof of optimality).

| instance | port best | port mean | OR-Tools | port vs OR-Tools |
|---|---|---|---|---|
| A-n32-k5 | 787.08 | 787.18 | 787.08 | −0.00 % |
| B-n39-k5 | 553.16 | 561.05 | 553.16 | −0.00 % |
| A-n45-k6 | 956.00 | 963.78 | 952.91 | +0.32 % |
| A-n80-k10 | 1776.03 | 1822.88 | 1800.07 | −1.34 % |
| F-n135-k7 | 1172.63 | 1199.53 | 1209.84 | −3.08 % |
| M-n200-k17 | 1364.79 | 1397.34 | 1329.22 | +2.68 % |
| 711 (parity_full) | 44 229 | 44 229 | 42 499 | +4.07 % |

Three things follow from this table. The port ties an independent solver exactly on the two instances where
both reach the same tour, and beats a 120 s OR-Tools run on A-n80-k10 and F-n135-k7, so the C++ GA and the
splitting DP are doing real work rather than reproducing a weak baseline. OR-Tools also reproduces the
archive's stored optimum for A-n32-k5 exactly (787.0819), which validates the frozen instance data and the
cost convention. And on 711 the independent solver reaches 42 499 px with seven vehicles, 2.8 % *below* the
legacy's published 43 712 px - so the published term-project solution is a good GA result, not an optimum,
and the port's 44 229 px sits 4.1 % above what a modern solver finds on the same frozen map data.

## Current gate status

`reference/gate-status.json` is generated from the stored artifacts by `vrptools gate-status`.

| Gate | Status | Note |
|---|---|---|
| V0 data integrity | pass | 17/17 checks |
| V1 shortest-path tree | pass | 0.0000 px maximum difference, 100 % predecessor agreement, 39 unreachable nodes matched |
| V2 store distance matrix | pass | 100 % of the 189×189 entries within 1 px (mean 0.249 px) |
| V3 tour cost | pass | hand cases plus golden route lengths |
| V4 splitting parity | pass | 249/249 golden rows, maximum cost difference 0.0 |
| V5 benchmark best | pass | 6/6 in band with `benchmark_pop40` (30 seeds each); 5/6 with the archived settings and with `benchmark_large` |
| V6 benchmark mean | partial | 5/6 in band with `benchmark_large` and with `benchmark_pop40`; the archived budgets reach 3/6; M-n200-k17 mean +1.77 % against a +0.85 % band |
| V7 7-Eleven sanity | pass | `parity_full`: 7 trips, tour 31 263 px (−1.0 %), total 44 229 px (+1.2 %), inside the 43 665–45 124 px band derived from the published test runs |
| V8 parallel determinism | pass | sequential and tbb identical at 1/2/4/8/16 threads in five matrices; intra-generation ≥4.6× (6.81× at population 40), seed-level 7.59× |

## Validation strategy (summary)

Exact golden values exist for the data and graph layers — the legacy shortest-path tree
(`optPathData`) is reproduced by an independent Dijkstra to 0.0000 px. Solver quality is gated
against published benchmark optimums and the original project's own GA results; details and the
gate list V0–V8 are in §15 of the concept document.

## License

MIT — see `LICENSE`. Third-party libraries and their licenses are listed in §16.6 of the concept
document.
