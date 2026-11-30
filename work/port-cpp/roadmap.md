# Implementation roadmap — 7-Eleven VRP: C++ core + Python toolchain

**Companion documents:** `work/port-to-cpp-concept.md` (architecture, decisions, gates V0–V8, environment,
git policy), `docs/SESSION_NOTES.md` (legacy archive audit), `docs/OPTIMIZATION_OBJECTIVE.md` (model).
**Status of this file:** planning; no implementation exists yet (repository tag `v0.0-concept`).

Estimates assume one experienced developer working part-time-equivalent full focus, sequential-first
strategy. "d" = focused dev-day.

---

## 1. End state being built

| Component | Language | Content |
|---|---|---|
| Optimization core | C++17 | GA engine, splitting DP, route builder, tour cost, 3-stage pipeline, `vrp-cli` |
| Graph/data layer | C++ (optional) + Python | road skeleton CSR + Dijkstra in C++; conversion/validation in Python |
| Toolchain | Python (venv) | convert, validate, rebuild-matrix, run, sweep, compare, plot, map, geo, report, bench |
| Golden data | data files | `data/` instance contracts + `reference/` golden values with checksums |
| Environment | Docker | `cpp-dev`, `cpp-ci`, `octave-parity` containers; FetchContent-pinned Catch2 / cxxopts / oneTBB |
| Validation | CI + tests | gates V0–V8 per `docs`-referenced thresholds in concept §15 |

---

## 2. Milestones and tags

| Milestone | Tag | Theme | Gates that must be green | Effort |
|---|---|---|---|---|
| M0 | `v0.0-concept` (done) | concept, audit, repo hygiene | — | done |
| M1 | `v0.1-frozen-data` | data + reference golden pack + legacy bundle | **V0, V1, V2** | 1.5 d |
| M2 | `v0.2-container-build` | Docker + CMake skeleton + FetchContent verified | build smoke test | 1–1.5 d |
| M3 | `v0.3-core-and-graph` | C++ core, io, distance matrix, Dijkstra, path rebuild | **V1, V2, V3** in C++ | 3–4 d |
| M4 | `v0.4-splitter-parity` | splitting DP + route builder + Octave parity harness | **V4** | 3 d |
| M5 | `v0.5-sequential-pipeline` | GA engine + 3-stage pipeline + CLI + results | **V3, V5(first run)** | 4–5 d |
| M6 | `v0.6-toolchain-visuals` | Python run/sweep/compare/plot/map/report | V5–V7 runnable | 3 d |
| M7 | `v0.7-quality-and-parity` | benchmarks, statistical parity, 7-Eleven sanity | **V5, V6, V7** | 2–3 d |
| M8 | `v0.8-parallel-tbb` | oneTBB backend, parallel seams, determinism matrix | **V8** | 2–3 d |
| M9 (optional) | `v0.9-units-and-geo` | px→km calibration artifact, GeoJSON/KML, time-model fix | documented calibration | 1–2 d |

Critical path: **M1 → M2 → M3 → M4 → M5 → M7 → M8**; M6 can be built in parallel with M4/M5, M9 anytime
after M1.

---

## 3. Task breakdown

### M1 — freeze data and golden references (`v0.1-frozen-data`)

> **Status: complete.** `vrptools convert | validate | rebuild | freeze | checksums` implemented in
> `work/port-cpp/python/`; 10 pytest tests pass. Results: **V0** 17/17 checks OK; **V1** max diff
> 0.000000 px, 100 % predecessor agreement, 39 unreachable nodes matched (source node 2437); **V2** max
> diff 0.500 px, 100 % within 1 px, min/mean/max 15 / 1471 / 3661 px. Deviation from the plan: map
> metadata lives in `data/instance_meta.json` instead of a separate `map.json`.

| ID | Task | Output |
|---|---|---|
| T1.1 | Python venv + `requirements.txt` pinned from the verified versions (numpy 1.26.4, scipy 1.11.4, Pillow 10.2.0, matplotlib 3.6.3, opencv 4.6.0, pytest) | `.venv`, `work/port-cpp/python/requirements.txt` |
| T1.2 | `vrptools convert`: read `exports/code/final_711_vrp/*.mat` → `work/port-cpp/data/` (`instance.csv`, `distance_matrix.csv`, `road_nodes.csv`, `road_edges.csv` **full-precision weights**, `store_to_node.csv`, `map.json`) | frozen data set |
| T1.3 | `vrptools validate`: schema + physical asserts (189 nodes, depot index 0, symmetric matrix, coords in 2547×3520, mapping ids in range, depot → node 2437) | validator + pytest tests |
| T1.4 | `vrptools rebuild`: scipy Dijkstra from mapped store nodes; compare to stored matrix **and** to `optPathData.minPathLength` / `optPredecessor` | `reference/optpath_*.csv`, rebuild report (target: 0.0000 px, 100 % predecessors, 39 unreachable matched) |
| T1.5 | `reference/` pack + `checksums.txt`; `benchmarks.json` (6 AUGER instances with optimums and optimal route sets); `published_results.json` (deck GA/SA numbers with slide references); `config_legacy.json` (deck config vs archived-code config side by side) | golden pack |
| T1.6 | copy `exports/code/` (4.8 MB) → `legacy/matlab/` and commit with checksums | parity source under version control |
| Gate | **V0** (byte-identical frozen data), **V1/V2** (Python reference reproduction) green in pytest | |

### M2 — containerized build environment (`v0.2-container-build`)

> **Status: complete.** `cpp-dev` + `cpp-ci` images build from `docker/Dockerfile`; `compose.yaml` implements
> the mount/volume policy; `scripts/fetch-deps.sh` verifies the pinned archives; CMake skeleton with seven
> library targets configures and builds, 14 Catch2 tests pass in release (`-Werror`), debug and ASan runs,
> and the tracer bullet works (`vrp-cli --version`, `vrp-cli info` reading `/work/data`). `oneTBB` builds
> from its pinned archive with `-DVRP_ENABLE_TBB=ON` and the sequential/TBB determinism test passes.
> Deviations (documented in `docker/README.md`): CI build dir is `/ci/build` because mountpoints cannot be
> created inside the read-only `/work` mount; `mem_limit` instead of `memory`; `octave-parity` defined but
> not pulled yet (disk + M4); images pinned by local image id pending registry digests.

| ID | Task | Output |
|---|---|---|
| T2.1 | `work/port-cpp/docker/Dockerfile` for `cpp-dev` (Ubuntu base, gcc 13, cmake, ninja, gdb, valgrind, ccache) and `cpp-ci` (pinned by digest) | 2 images |
| T2.2 | `compose.yaml` per concept §16.2: bind mount `:/work`, `data/`+`reference/` read-only, `/opt/vrp-deps` and `/opt/ccache` volumes, `user: "1000:1000"`, `SYS_PTRACE`, fixed `cpus` | working compose project |
| T2.3 | `scripts/fetch-deps.sh` verifying `docker/deps-manifest.json` sha256 (Catch2 3.16.1, cxxopts 3.3.1, oneTBB 2023.2.0) | offline dependency path |
| T2.4 | `cpp/CMakeLists.txt` skeleton: seven library targets (`vrp_core`, `vrp_graph`, `vrp_genetic`, `vrp_vrp`, `vrp_pipeline`, `vrp_io`, `vrp_parallel`), `include/vrp/<domain>/` layout, FetchContent pins with `URL_HASH`, `catch_discover_tests`, `VRP_ENABLE_TBB` gate | configure + build green |
| T2.5 | Tracer bullet: `vrp-cli --version` built and run inside `cpp-dev`; prove offline configure with networking disabled | build smoke test |

### M3 — C++ core and graph (`v0.3-core-and-graph`)

> **Status: complete.** 25 Catch2 cases pass in `cpp-ci` release (`-Werror`) and under ASan.
> **V1** in C++: tree max diff 0.000000 px, 100 % predecessor agreement, 39 unreachable matched
> (source node 2437). **V2**: rebuilt 189×189 matrix, max diff 0.500 px, mean 0.249 px, 100 % within
> 1 px; depot→store 1 = 2964.728887 px reproduced, path reconstruction works. **V3**: `cyclic_tour_length_px`
> matches `getTruckPathLength.m` (depot-closed) on hand-worked cases. New: `vrp-cli verify-graph` prints
> both gates and exits non-zero on failure. Findings: weights must be recomputed as `hypot(dRow,dCol)`
> (CSV text deviates up to 5e-7 px); a per-source Dijkstra matrix is asymmetric in the last ulps
> (~12472 pairs, worst < 1e-9 px) and is kept raw rather than silently symmetrised. Deferred to M5:
> provenance record in loaders and the `run.json` / `solution.csv` result writer.

| ID | Task | Acceptance |
|---|---|---|
| T3.1 | `core`: `VrpInstance`, `LocationId` (depot = 0), `Demand`, `Capacity`, `CostLimits`, `TimeModel`, unit types | unit tests |
| T3.2 | `io`: CSV/JSON loaders with strict schema assertions and provenance record; result writer for `run.json` / `solution.csv` | V0 tests pass against C++ loaders |
| T3.3 | `DistanceMatrix`: flat row-major, bounds-checked accessor, symmetry/zero-diagonal asserts | unit tests |
| T3.4 | `graph`: CSR from `road_nodes.csv` + recomputed exact weights; binary-heap Dijkstra; predecessor tables | **V1**: reproduces `optPathData` at 0.0000 px |
| T3.5 | Store-to-store matrix rebuild + path reconstruction (e.g. depot→store 1 = 2964.7 px) | **V2**: exact vs tree, ±1 px vs stored uint16 matrix |
| T3.6 | Load-time validation asserts mirroring §15.3 rounding rules (double internals, integerisation at output) | documented in headers |

### M4 — splitting DP and parity harness (`v0.4-splitter-parity`)

> **Status: complete.** The splitting DP mirrors the archived `splittingAlgorithm.m` /
> `splittingAlgorithmExtended.m` (incremental telescoping tour cost, legacy strict `<` tie-breaking,
> `1e100` sentinel) with route extraction matching `extractVRP_Solution.m` minus its trailing junk trip.
> **249/249 golden rows** produced by Octave running the legacy code reproduce exactly: max cost delta
> 0.000000000000 px, max per-trip length delta 0.000000000000 px, identical predecessor tables, identical
> trip membership, identical infeasibility decisions. Coverage: 6 AUGER benchmarks + 7-Eleven + 5 synthetic
> cases across `capacity`, `extended_open`, `extended_distance`, `extended_time`. 31 Catch2 cases pass in
> `cpp-ci` release (`-Werror`) and under ASan; `vrp-cli verify-split --instance <name>` runs the gate.
> New inputs: `data/benchmarks/*.{instance,matrix}.csv` (`vrptools benchmarks`),
> `reference/split_golden.csv`, `reference/split_golden_instances.csv` (`scripts/golden-split.sh`).
> Legacy behaviour found: `splittingAlgorithmExtended` tests only `cost*k1 < T` (the documented k2 per-stop
> term is absent); when no admissible segment can cover a store the legacy splitter returns its `1e100`
> sentinel instead of a partial solution (why the archived drivers set `D = 9000`, `T = 8`);
> `extractVRP_Solution.m` relies on MATLAB implicit cell growth and fails in Octave when tours + 1 > n.

| ID | Task | Acceptance |
|---|---|---|
| T4.1 | Hand-solved tiny instances (n = 3, 4) with expected splits, capacity-boundary and singleton-trip cases | Catch2 unit tests |
| T4.2 | Splitting DP (capacity-only mode A) with `cost[]`/`pred[]` semantics mirroring the legacy splitter | allocation-free inner loop |
| T4.3 | `RouteBuilder`: trips from predecessors, per-trip distance, load, store count | unit tests |
| T4.4 | Octave container `octave-parity` + `scripts/parity_splitter.m`: 20 fixed exported chromosomes → `chromosome, cumCost, trip boundaries` golden table committed to `reference/` | golden table in git |
| T4.5 | Parity test: C++ splitter vs golden table | **V4** green |
| T4.6 | Mode B variant (`+ cost ≤ D`, `+ px·k1 + n·k2 ≤ T`) behind config, with a decision note about the unresolved legacy time model | tests for both modes |

### M5 — GA engine and 3-stage pipeline (`v0.5-sequential-pipeline`) — done

Implemented in `cpp/src/genetic`, `cpp/src/graph/two_opt.cpp`, `cpp/src/pipeline/pipeline.cpp`,
`cpp/src/io/{json,sha256,config,results}.cpp` and `cpp/app/main.cpp`; configurations in `cpp/config/`.
61 Catch2 cases pass in the strict CI build; the full archived configuration runs end to end in 180 s
(1 637 397 evaluations) producing 7 trips and 46 378 px total (docs/SESSION_NOTES.md, "GA behaviour
confirmed during the C++ port (M5)").

Notes and deviations:
- T5.1: `insertion` mutation does not exist in the archived solver, so the port has swap + inversion
  only; the adaptive mutation/ticket schedule is implemented but defaults to off because the archived
  solver has it commented out.
- T5.5: 2-opt mirrors `two_opt_search.m` exactly (bounded swap, one reversed pass) and is off in
  `parity_code.json` because the archived driver sets `p.two_opt_search = 0`; the archived but inactive
  2-opt branch is recorded as `config/parity_code_two_opt.json`.
- T5.6: stage 2 is seeded from the TSP stage exactly as `ga_solver_vrp_V2.m` does (chromosome 1 = TSP
  optimum, chromosomes 2..N = the TSP stage's final population). "Post-split re-run" is stage 3.
- T5.8: `trips` is accepted as an alias of the full pipeline (stage 3 cannot run without stage 2).
- T5.9: `run.json` carries tool version/toolchain, config path + SHA-256, data-file digests + combined
  digest, backend, requested/observed threads, seed, evaluations, wall time and per-stage history. The
  container image digest is taken from `$VRP_IMAGE` when the caller provides it.
- Gate V7 is not claimed yet: the port lands 6 % above the published 7-Eleven total with the archived
  budgets, which is M7 tuning work rather than a pipeline defect.

| ID | Task | Acceptance |
|---|---|---|
| T5.1 | `genetic`: chromosome storage (flat int32 rows), roulette on inverse cost, two-cut order-preserving crossover, swap/insertion/inversion mutations, elite ticket rate, adaptive mutation schedule | 10⁵-operator permutation-validity test |
| T5.2 | Keyed RNG (`StreamKey{run_seed, stage, generation, index, op}`) — no shared generator chain | determinism tests |
| T5.3 | Generation double buffering + associative best-solution reduction | unit tests |
| T5.4 | `ExecutionPolicy` seam with sequential backend only | §5.6 checklist review gate |
| T5.5 | TSP stage (`getTruckPathLength` equivalent) + optional 2-opt | V3 |
| T5.6 | VRP stage: GA fitness = splitter; seeded from TSP tour; post-split re-run; `extractVRP_Solution` equivalent | end-to-end run on 189 nodes |
| T5.7 | Stage-3 per-trip optimization loop | end-to-end |
| T5.8 | `vrp-cli` with cxxopts: `run`, `tsp`, `vrp`, `trips`, `check`, `--config`, `--seed`, `--threads`, `--backend` | CLI smoke tests |
| T5.9 | `run.json` metadata complete (data hash, config hash, image digest, backend, requested/observed threads, per-stage timings) | schema test |

### M6 — Python toolchain outputs (`v0.6-toolchain-visuals`) — done

Implemented as `python/vrptools/{results,compare,plots,mapplot,report,runner}.py` with the CLI commands
`run`, `sweep`, `compare`, `plot`, `map`, `report`. `vrptools run` drives `vrp-cli` in `cpp-dev` and
writes `results/<config>-<seed>/`; `vrptools sweep` produces `results/<config>-sweep/summary.json`
(gate V6 input). Route overlays follow the road skeleton, matching the C++ graph weights. Reference
bundles `results/reference-parity_code-20090614/` (full archived budget: TSP 38 205 px, 7 trips,
46 479 px total) and `results/reference-smoke-7/` are committed with their `report.md`; figures are
gitignored. 19 pytest cases pass.

Note: no Python optimisation logic was added — the toolchain only reads artifacts, scores them and plots
them.

| ID | Task | Acceptance |
|---|---|---|
| T6.1 | `vrptools run` (drives `vrp-cli` in the container) and `sweep` (N seeds) | results under `results/` |
| T6.2 | `compare`: C++ results vs `reference/published_results.json` and legacy numbers | comparison report |
| T6.3 | `plot`: convergence curves, per-trip distance/load charts (matplotlib) | figures generated |
| T6.4 | `map`: route overlay PNG on `final_edit_map_area.jpg` with per-truck colors, depot marker | comparable to the 2009 deck visuals |
| T6.5 | `report`: Markdown summary of a run (routes, totals, timings, gate results) | generated report committed with run.json |

### M7 — quality, statistical parity, 7-Eleven sanity (`v0.7-quality-and-parity`) — done, V5/V6/V7 partial

| ID | Task | Acceptance | Result |
|---|---|---|---|
| T7.1 | Benchmark driver over 6 AUGER instances from `reference/benchmarks.json` with fixed budgets | **V5**: within stated % of optimum | 5/6 with the archived benchmark settings, 5/6 with our budgets |
| T7.2 | Seed sweeps (10 seeds per instance and configuration) and distribution statistics | **V6**: inside published bands | 1/6 with the archived settings, 4/6 with `benchmark_tuned`, 5/6 with `benchmark_large` |
| T7.3 | 7-Eleven run against E8/E9 expectations (7 trips, total ≈43.7–45.2 kpx, TSP ≈31.6 kpx order) | **V7** | met by `parity_deck`, missed by the archived code budgets |
| T7.4 | Optional OR-Tools reference comparison in a container (test-only) | documented deltas | not done, deferred |
| T7.5 | Nightly CI (GitHub Actions running `cpp-ci`) with cached `/opt/vrp-deps` | CI green badge | not done (no remote CI yet) |

`vrptools gate-status` regenerates `reference/gate-status.json` from the stored artifacts, so the gate
table is reproducible rather than transcribed.

**Band definition.** V5/V6 compare against the archived project's own GA quality: acceptance error =
archived relative error + 2 σ, where σ is the standard deviation of the archived run set. The variance in
`reference/published_results.json` is in **cost units**, so it has to be divided by the optimum before it
can be added to a percentage (`vrptools.compare.acceptance_band`); adding it directly produced bands that
were ~11 % too wide on A-n80-k10.

**Configurations and what they are for.**

| Configuration | Budgets (tsp / vrp / trips) | Role |
|---|---|---|
| `benchmark.json` | 50 / 10 000 / 1 000, 2-opt every generation with 15 neighbours in stage 1 | the settings read out of the archived benchmark driver `xMain_tests_benchmark2.m` (`p.two_opt_search = 1` at line 27 selects the 2-opt branch); recorded in `reference/config_legacy.json` under `from_archived_benchmark_driver` |
| `benchmark_tuned.json` | 3 000 / 30 000 / 5 000 | our budgets, 2-opt in stages 1 and 3 |
| `benchmark_large.json` | 3 000 / 120 000 / 10 000 | the configuration that reaches the band on five instances |
| `benchmark_xlarge.json` | 5 000 / 250 000 / 20 000, population 30 | budget probe for M-n200-k17 only |

**Measured deviations (kept as findings, not tuned away).**

- **M-n200-k17** cannot be brought into its band. Its band is `+0.85 %` because the archived figure is a
  single run with recorded variance `0.0`. Best of ten seeds: `+3.44 %` at the archived budgets, `+2.47 %`
  at 30 000, `+1.32 %` at 120 000 stage-2 generations, `+1.97 %` at 250 000 with population 30 (more budget
  did not help). Mean errors stay in the `+3…+5.7 %` range. Recorded in `reference/gate-status.json`.
- **2-opt in stage 2 makes results worse**: the local search improves the cyclic tour length, not the
  split cost it is actually selected on. All benchmark configurations keep stage-2 2-opt off.
- **A-n80-k10 mean** lands at `+4.77 %` with the archived budgets against a `3.75 %` band; `benchmark_large`
  brings the mean to `+3.61 %` and the gate passes. This is a budget effect, not a modelling difference.
- **V7**: every configuration produces 7 trips. Totals: `46 479 px` (`parity_code`), `46 003 px`
  (`parity_code_trip2opt`), `44 558 px` (`parity_deck`, inside the 43 700–45 200 px band, 1.9 % above the
  published 92.98 km). The archived code budgets are ~1.5–2.5× smaller than the deck budgets, which is the
  most plausible reason the published 7-Eleven number is not reachable with the archived settings.

**Toolchain fixes found by the sweeps.** Sweep run directories must include the instance name: with
`<config>-<seed>` names, sweeping several instances overwrote the same runs and produced summaries that
looked identical across configurations. `vrp-cli` runs now land in `<config>-<instance>-<seed>/` and the
sweep summary records its own directory and run list.

### M8 — parallel backend with oneTBB (`v0.8-parallel-tbb`) — done

| ID | Task | Acceptance | Result |
|---|---|---|---|
| T8.1 | oneTBB path through the `ExecutionPolicy` seam, `-DVRP_ENABLE_TBB=ON` | builds, 65 Catch2 cases | done |
| T8.2 | Determinism matrix: `sequential` vs `tbb` at 1/2/4/8 threads | identical costs | done, three matrices |
| T8.3 | Speed-up measurement per stage | measured | done, ~4.8× at 8 threads |
| T8.4 | Parallelise where it pays | documented | stage 2 population evaluation, stage 1, local search |

**What the parallel path looks like.** The GA generation loop is now two phases per step: a `parallel_for`
over crossover pairs (each pair's crossover plus its two fitness evaluations, all read from that pair's own
keyed RNG stream) followed by a sequential pass that applies the archived replacement rules in pair order;
the same split for mutation (keyed per individual), while selection, elitism and the population write-back
stay sequential. `evaluations` became a relaxed atomic because the *count* is fixed by the algorithm even
though concurrent phases bump it out of order. `set_thread_budget()` (implemented with
`oneapi::tbb::global_control`) makes `--threads` mean what it says and is what `run.json` records, so a
thread budget is part of a run's provenance.

**Build note.** oneTBB 2023.2 pulls in HWLOC for its Thread Composability Manager; the pinned image has no
HWLOC and a reconfigure turns that into a hard `find_package(REQUIRED)` failure. `cmake/dependencies.cmake`
now pins `TBB_WITH_HWLOC`, `TCM_BUILD` and `TCM_TEST` off, and `vrp_parallel_tbb` became a static library
that compiles the backend translation unit (it was an INTERFACE target, which silently never compiled it).

**Measured determinism (gate V8).** `vrptools parallel-bench` runs the same configuration and seed once per
backend and thread budget and compares tour cost, total cost, trip count, per-trip lengths and evaluation
count exactly:

| matrix | sequential | tbb 1 | tbb 2 | tbb 4 | tbb 8 | tbb 16 | identical? |
|---|---|---|---|---|---|---|---|
| 711 `parity_code` | 60 745 ms | 60 780 | 33 557 | 20 875 | 12 698 | 13 999 | yes |
| 711 `parity_full` (authoritative) | 309 198 ms | 310 862 | – | 90 823 | 67 056 | 70 748 | yes |
| M-n200-k17 `benchmark` | 15 064 ms | 15 065 | 8 273 | 4 938 | 3 134 | 3 229 | yes |

**Measured scaling and its ceiling.** Speed-up rises 1.8× at 2 threads, ~3× at 4 and plateaus at ~4.8× at
8, then gets slightly *worse* at 16. That is expected for this workload: population 20 exposes only about 20
independent fitness evaluations per generation, and selection, replacement, elitism and the ticket decisions
are deliberately sequential to keep the archived semantics. Going beyond ~5× needs a larger population or a
parallel splitting DP, not more threads. The acceptance threshold for V8 is therefore on the measured plateau
(≥3×) rather than on the thread count.

#### M8 follow-up — seed-level parallelism (done)

The plateau above is a property of *intra-generation* parallelism, not of the sweep that the quality gates
actually run. `vrp-cli sweep` solves N independent seeds concurrently (`--seeds N --parallel-seeds K`), and
because seeds share no state, that axis scales with the seed count instead of the population size.

`vrptools seed-bench --config benchmark.json --instance M-n200-k17 --seeds 8` (8 seeds, M-n200-k17):

| seed workers | wall | speed-up | identical per-seed costs |
|---|---|---|---|
| 1 | 50 184 ms | 1.00× | – |
| 2 | 25 215 ms | 1.99× | yes |
| 4 | 13 026 ms | 3.85× | yes |
| 8 | 6 615 ms | 7.59× | yes |
| 16 | 6 628 ms | 7.57× | yes |

16 workers cannot beat 8 seeds, which is the ceiling the design predicts. Determinism is checked per seed
(one mismatch anywhere fails the bench) and gate V8 now lists this matrix alongside the intra-generation
ones. `vrptools sweep --parallel-seeds 16` uses the same path, which is what made the 30-seed sweeps below
affordable: all six benchmark instances went from 10 seeds to 30 seeds in a few minutes.

30-seed sweeps (`benchmark` and `benchmark_large`, seeds 20090614..20090643) now back gates V5/V6:
5/6 instances in band at both the archived and the tuned budgets, mean error in band for 5/6 with
`benchmark_large`. M-n200-k17 remains the documented deviation (best +1.00 % against a 0.85 % band, whose
width comes from an archived run-set variance of 0.0).

### M9 — units, geodata, time model (`v0.9-units-and-geo`)

> **Status: complete.**
>
> - `vrptools calibrate` → `reference/calibration.json`. Anchor 470.12 px/km from the only published px/km
>   pair (67.2 km = 31 592 px). The archived `k1`/`k2` model is confirmed against the deck table: regressing
>   the seven published trip hours on the seven lengths gives 0.4775 h/km (R² 0.9972) and an intercept of
>   0.268 h, i.e. slope/k1 = 477.5 px/km and intercept/k2 = 26.8 stops per trip against 26.9 published.
>   Gate V7's band is now derived from the deck's five 711 test runs (43 665–45 124 px) instead of an
>   invented margin. No C++ change was needed: the port already reports `operating_hours` with the archived
>   k1/k2 model, and the fitted stop count matches the stores-only reading of the deck table.
> - `vrptools export` → GeoJSON/KML along the road skeleton. The archive carries no georeferencing, so the
>   default export is the map's own pixel CRS, stated in the file. `reference/geo_calibration.json` is the
>   seam: ≥2 anchors fit a similarity transform (2 exactly, 3+ least-squares with residuals reported) and a
>   calibrated export emits WGS84 plus a KML GroundOverlay of the legacy study map. Anchors are left to
>   supply, not invented.
> - `vrptools bench-metrics` → `reference/benchmark_metric.json`. Records the three distance conventions that
>   meet in this project (port/legacy unrounded Euclidean, CVRPLIB `EUC_2D` rounded per edge, and the
>   archive's historical AUGER-era bounds), re-scores stored benchmark solutions on the CVRPLIB metric and
>   reports the gap to current best-known costs (784, 944, 1763, 549, 1162, 1275) as information. This is
>   also what explains a "+0.6 % better than the optimum" reading of M-n200-k17: that comparison mixed an
>   unrounded cost with a rounded historical bound.
> - Population probe `benchmark_pop40.json`: 6/6 instances in band at the best run (30 seeds), and the
>   intra-generation parallel ceiling rises from 4.6–4.8× (population 20, 8 threads) to 6.81× (population 40,
>   16 threads), confirming that the plateau tracks the population rather than the thread count.

---

## 4. Sequencing and calendar (solo developer)

| Week | Work |
|---|---|
| 1 | M1 (1.5 d) → M2 (1.5 d) → start M3 |
| 2 | M3 (3–4 d) |
| 3 | M4 (3 d) + M6 partial in parallel |
| 4 | M5 (4–5 d) |
| 5 | M6 finish (3 d) + M7 (2–3 d) |
| 6 | M8 (2–3 d) + hardening; M9 optional |

Total core (M1–M8): **≈ 18–22 dev-days**. M9 optional: +1–2 d.

---

## 5. Definition of Done (per milestone)

A milestone is done only when all of these hold:

1. its gates pass in CI (`cpp-ci` container) — no manual "it worked locally" claims;
2. new tests exist for every acceptance criterion listed above;
3. `reference/` and `checksums.txt` updated if any golden value changed, in the same commit;
4. `work/port-cpp/results/` contains the `run.json` that evidences the milestone claim;
5. `CHANGELOG.md` updated; annotated tag `v0.x-<name>` created; the merging branch follows
   `CONTRIBUTING.md` naming (`feat/…`, `parity/…`, `perf/…`);
6. any new decision taken is written back into `work/port-to-cpp-concept.md` (§12 open decisions),
   not only into a commit message.

---

## 6. Decisions that block specific milestones

| Blocks | Decision | Recommended default |
|---|---|---|
| M4/M5 | parity configuration: archived code (1000/100 000/1000, crossover 0.8 default) or the presentation deck (250k/200k/5k, 0.5/0.6/0.5) | ship both as config files; use the **archived code** config for automated gates and the deck config for reproducing published numbers |
| M4/T4.6 | mode B constraints in fitness vs post-processing only | mode A for V4 parity; mode B behind config, off by default |
| M4/T4.6, M9 | legacy operating-time model (E10 mismatch 45.59 h vs 46.27 h) | keep distance-proxy, mark time as estimate until recalibrated |
| M5/T5.2 | keyed RNG vs legacy shared RNG chain | keyed RNG (deterministic under parallelism) |
| M5 | generation double buffering vs MATLAB in-place replacement | double buffering; quantify the difference in the parity report |
| M6/T6.4 | plot library | matplotlib |
| M7/T7.4 | allow OR-Tools as test-only dependency | yes, container-only |
| M7/T7.5 | CI in GitHub Actions vs local Docker | GitHub Actions nightly + local per-commit |
| M8 | oneTBB supplied by FetchContent vs container apt | **FetchContent 2023.2.0** (apt max 2021.11 lacks cgroup quota detection) |
| repo | Git LFS for images/archives | no LFS while `exports/` stays ignored |

---

## 7. Risk register (short form — full list in concept §13)

| Risk | Mitigation in this roadmap |
|---|---|
| Splitting DP subtly wrong and undetected until late | M4 dedicated parity milestone with regenerated golden values (T4.4–T4.5) |
| Silent index errors (depot-first vs depot-last) | single depot-0 convention + load-time asserts + V0/V2 golden tests in M1/M3 |
| Precision drift vs legacy | full-precision weights rule enforced in T1.2 and T3.4; tolerances stated per gate |
| Container/perf numbers not comparable | pinned images and oneTBB, fixed CI CPU budget, metadata in `run.json` (M2, M8) |
| Toolchain scope creep in Python | hard rule: no optimization logic in Python; Python orchestrates and measures |
| Rebuilding the 2009 map stage | explicitly out of scope; frozen data + checksums instead |

---

## 8. Start-here list (current next actions)

M1–M8 are implemented and tagged. What is left:

M1–M9 are implemented and tagged. What is left is optional:

1. Cross-check (done, `tools/ortools_reference.py` + `scripts/ortools-ref.sh`): OR-Tools routing model on the
   frozen matrices. It reproduces the archive's A-n32-k5 optimum exactly (787.0819), lands within 0.3 % of the
   port on four of six benchmarks, is 2.7 % better on M-n200-k17, and finds a 7-trip 711 tour at 42 499 px -
   2.8 % below the legacy's published 43 712 px. Evidence in `results/ortools-reference.json`; it feeds no gate.
2. Georeferencing the 711 exports: supply two real anchors in `reference/geo_calibration.json` and the
   pixel exports become WGS84 with a GroundOverlay, no code change required.
3. M-n200-k17 mean error (+1.77 % against the archived +0.85 % band) is the one open quality deviation; it is
   an archived-band artefact (band width from a run-set variance of 0.0) as much as a solver gap.
4. Result hygiene: `work/port-cpp/results/` holds regenerable per-seed bundles; keep only summaries,
   `sweep_compare.json` and `parallel-*-bench.json` in git and prune the rest.

Deliberately not planned: hosted CI. This is a single-machine research port, and `scripts/ci.sh` run locally
in the pinned container is the contract.
