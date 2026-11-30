# Porting the 7-Eleven VRP project: C++ core + Python toolchain

**Status:** concept only — no implementation yet (revision 6: adds §17 *Git workflow and repository policy*;
§16 Docker + FetchContent environment; §15 validation gates)
**Date:** 2026-11-30
**Reference material:** `docs/SESSION_NOTES.md`, `exports/code/` (verified copy of the final MATLAB code),
`docs/OPTIMIZATION_OBJECTIVE.md`, `exports/711_*.csv`, `exports/711_*.png`

---

## 1. Division of labour (the core idea)

| Layer | Language | Contents |
|---|---|---|
| **Optimisation core** | **C++** | genetic algorithm engine, splitting dynamic program, route builder, tour cost evaluation, the per-trip improvement stage, and the runtime graph/CSR + Dijkstra used to build/validate distance data if the binary must do it standalone |
| **Toolchain around it** | **Python** | data conversion (`.mat` → CSV/JSON), instance validation, distance-matrix rebuild and cross-checking, image processing and map overlays, plots, run orchestration, statistical/GA-parity analysis, export to GeoJSON/KML, report generation, test harnesses |
| **Frozen legacy** | MATLAB | 2009 image/skeleton stage (`map_graph_stage/`), reference solver for parity comparisons only |

Rule: **C++ owns the algorithms; Python owns everything that touches humans, files and pictures.**
Python never re-implements the optimisation; C++ never parses images or draws plots.

### 1.1 Why this split (evidence from this session, not preference)

* Python already demonstrated the data role: `.mat` files of every vintage are readable with
  `scipy.io.loadmat` (all files in the archive loaded), and the map overlay, the skeleton-node
  rendering and the depot zoom were produced with PIL in a few lines.
* Python rebuilds the graph-derived data correctly: reading `exports/711_road_edges.csv` (3081 edges
  over 2852 nodes) into `scipy.sparse` and running `csgraph.dijkstra` from the 189 mapped store nodes
  reproduces the stored 189×189 matrix (**max difference 0.6 px, 98.4 % of entries within 0.5 px** —
  the residual is edge-length rounding) in **0.05 s**, and predecessor backtracking reproduced the
  depot→store-1 path exactly (120 skeleton nodes, 2964.7 px = stored value). So plain CSV is a
  complete, self-consistent substitute for the `.mat` graph data — the C++ core can consume text.
* The optimisation loop is the opposite case: the final MATLAB run used **100 000 VRP generations**,
  each generation evaluating the splitting DP for every chromosome of a population of 20. That is a
  tight deterministic inner loop — exactly where C++ pays for itself, and where Python would just be
  a slower clone of the MATLAB code.

---

## 2. Scope

### 2.1 Goals

1. C++ implementation of the optimisation half (TSP stage → VRP splitting stage → per-trip
   optimisation) with the same pipeline, operators and objective as the MATLAB final version.
2. Python toolchain for pre-processing, post-processing, visualisation, conversion and analysis.
3. Language boundary defined by versioned plain-text data contracts, so each side is testable alone.
4. Parity evidence against the MATLAB behaviour (exact for deterministic parts, statistical for the GA).
5. Fix the structural weaknesses found in the MATLAB source: implicit globals, three conflicting
   depot order conventions, pixel-unit ambiguity, constraints D/T that are never enforced.

### 2.2 Non-goals

* Porting the 2009 image-processing stage (red-tag detection, skeleton extraction) to either language —
  its input bitmaps are not archived. It stays as legacy MATLAB; its outputs are inputs to the new tools.
* Replacing the C++ optimiser with an off-the-shelf solver. External solvers are allowed **only as
  validation references** (§9.4).
* Real geographic units, until a georeferencing decision is made (§10).

---

## 3. Target architecture

```
                    ┌───────────────────────────────────────────────┐
                    │  python/  (toolchain, no optimisation logic)  │
                    │                                               │
  legacy .mat ───►  │ convert   validate   rebuild-matrix          │
  (matlab3,         │   │          │           │                   │
   JKU stage)       │   ▼          ▼           ▼                   │
                    │        data/*.csv  data/*.json  (versioned)  │
                    └───────────────┬───────────────┬──────────────┘
                                    │ CLI + files   ▲ files
                    ┌───────────────▼───────────────┴──────────────┐
                    │  cpp/  (optimisation core, no I/O niceties)  │
                    │  core  graph  vrp  genetic  pipeline  io     │
                    │  vrp-cli: run | tsp | vrp | trips | check    │
                    └───────────────┬──────────────────────────────┘
                                    │ results/*.json  results/*.csv
                    ┌───────────────▼──────────────────────────────┐
                    │  python/  post-processing                    │
                    │  analyse (distributions, seeds, GA history)  │
                    │  plot (matplotlib: tours, convergence, bars) │
                    │  map (PIL/OpenCV overlays, PNG)              │
                    │  geo (pixel→latlon, GeoJSON/KML)             │
                    │  report (Markdown/HTML summary)              │
                    └──────────────────────────────────────────────┘
```

Two binaries/artifacts: `vrp-cli` (C++) and a Python package `vrptools` with a CLI (`vrptools convert|
validate|rebuild|analyse|plot|map|geo|report|compare`). Python invokes `vrp-cli` as a subprocess.

### 3.1 C++ side (what must stay C++)

| Module | Responsibility | Notes |
|---|---|---|
| `core` | `VrpInstance` (read-only), `LocationId`, `DistanceMatrix`, cost/time types, validation asserts | depot = index 0, 0-based, integer pixel costs |
| `genetic` | GA engine: roulette selection on inverse cost, two-cut order-preserving crossover, swap/insertion/inversion mutations, elite "ticket" mechanism, seeded initial population, optional 2-opt hook | one engine, used twice with different fitness policies |
| `vrp` | splitting DP (`cost/pred` tables), feasibility under capacity / D / T, route reconstruction | the hot loop; must be allocation-light and cache-friendly |
| `pipeline` | stage orchestration exactly as `xMain_tests_711.m` (`runTSP`, `runVRP`, `runOptimiseTrips`) | per-route parallelism optional (§12) |
| `io` | minimal CSV/JSON reading of the frozen data files, JSON result writing | deliberately plain parsers, no `.mat` in the core |
| `graph` | CSR skeleton, binary-heap Dijkstra, path reconstruction | kept so the binary can rebuild/verify distances standalone; Python remains the day-to-day tool |
| `parallel` | execution-policy interface (`for_each`, `generate`, `reduce`, arena sizing), scratch pools, keyed RNG streams | the seam through which every hot loop is later parallelised; **only its `tbb` implementation may include oneTBB** (§5.3) |

Each module publishes its API as headers under `cpp/include/vrp/<module>/` and keeps its implementation
(plus internal headers) under `cpp/src/<module>/` — see §9.1.

**Implementation order decision:** the core is written **sequential first** but **parallel-shaped** —
every hot loop already goes through the `parallel` seam, so phase 11 (oneTBB) is a backend swap, not a
rewrite (§5).

### 3.2 Python side (what Python does better)

| Task | Why Python | Tooling |
|---|---|---|
| Read the legacy `.mat` files (`final_data_edit.mat`, `x711_VRP_data.mat`, benchmark `.mat`) | `scipy.io.loadmat` handles v4–v7 dumps directly; no MATLAB needed | scipy (proven on every file in this archive) |
| Convert legacy data → versioned CSV/JSON | one-off scripted transforms, easy diffing | numpy, stdlib `csv/json` |
| Instance validation & sanity reports | array/vectorised checks and readable reports | numpy, pandas (optional) |
| Rebuild + cross-check the 189×189 distance matrix from the edge list | sparse graph algorithms are already in scipy; validation role only | `scipy.sparse.csgraph.dijkstra` (+ predecessors) — demonstrated above |
| Map overlay images, skeleton visualisation, crop/zoom proofs | raster imaging is a solved problem in Python; already produced the overlays in this session | PIL/Pillow, OpenCV |
| Convergence plots, cost histograms, per-trip distance charts, seed-distribution plots | plotting is not something to build in C++ | matplotlib (+ optional plotly for interactive review) |
| Run analysis: best/mean/median objective over N seeds, truck-count distributions, improvement vs MATLAB | numeric/statistical work | numpy/scipy, pandas optional |
| Report generation (Markdown/HTML) for evaluation | text/report assembly | stdlib + jinja2 optional |
| Georeferencing experiments + web-map output | projections, tile services, GeoJSON/KML | pyproj, shapely, folium contextily (only if §10 decision goes that way) |
| Driving tests and the cross-language parity harness | pytest, subprocess, fixtures; C++ tests stay unit-level | pytest, ctest integration |
| Benchmark file parsing (AUGER `.vrp`/`.opt`) | text-format parsing | stdlib regex |
| Optional external reference solver for quality gating | mature solver, quick to script, **never part of the product** | `ortools` (routing model; current stable 9.15 as of Nov 2026) |

### 3.3 Boundary rules

1. Data crosses the boundary only as versioned files (`schema_version` field in JSON, header names in CSV).
2. Python calls C++ through `vrp-cli` (subprocess), never by importing C++ internals, until a measured
   need appears; a `pybind11` binding is a documented later option (§12 decision 3).
3. Duplicate logic is forbidden except for explicitly labelled **validation mirrors** (e.g. the Python
   Dijkstra used to check the shipped distance matrix). Runtime behaviour is defined by the C++ code.
4. No optimisation logic in Python; no image/plot code in C++ (the PNG overlay module from the earlier
   draft is moved to Python).
5. Both sides read the same `config.json`; C++ validates it strictly and fails fast on unknown keys.

---

## 4. Data contracts

### 4.1 Files produced by Python (`data/`, frozen, checksummed)

| File | Content | Derived from |
|---|---|---|
| `instance.csv` | `id,role,row_px,col_px,demand` (189 rows, id 0 = depot) | `storeCoord` + `demandData` |
| `distance_matrix.csv` | 189×189 int, depot-first | `final_data_edit.mat:shortestPathMatrix` re-ordered (== `matlab2/data.txt` permuted) |
| `road_nodes.csv` | `node_id,row_px,col_px` (2852) | `nodeCoordList` |
| `road_edges.csv` | `u,v,length_px` (3081 undirected) | `connNodesMatrix` + node coords (already exported) |
| `store_to_node.csv` | `store_id,node_id` (189, depot → 2437) | `storeCoordMapping` |
| `benchmarks/<name>.json` | normalised AUGER instances (+ `opt` value) | `benchmark/*.mat/.vrp/.opt` |
| `map.json` | map path, 3520×2547, coordinate convention `row_col`, optional bbox | presentation/archive images |
| `config.json` | capacity, D, T, k1, k2, px_per_km, min_per_km, GA params, seed, mode | new |
| `checksums.txt` | sha256 of every data file | new |

Already available in this session (need only re-ordering/column renaming):
`exports/711_store_coordinates.csv`, `exports/711_road_edges.csv`, `exports/711_pairwise_shortest_matrix.csv`.

### 4.2 Files produced by C++ (`results/`)

```
run.json          schema_version, tool{name,version,toolchain,container}, instance{nodes,stores,
                  capacity,total_demand}, provenance{config,config_sha256,data_digest,data_files[]},
                  runtime{backend,threads_requested,threads_observed,seed,wall_ms,evaluations},
                  results{tsp_px,total_px,trips,trip_lengths_px,limit_violations[]},
                  stages[]{name,population_size,generations,evaluations,wall_ms,best_px,
                           init_mode,two_opt,history_stride,history[]}  # as produced since M5
solution.csv      route_id, seq, from_id, to_id, leg_px, load_cum, truck_demand
solution.json     trips, total_px, trip_lengths_px, routes[] with store_ids, legs (leg_px, load_cum),
                  truck_demand, tour_distance_px, operating_time_h, units block
sweep.json        (per sweep directory) config, instance, seed_base, seeds, parallel_seeds, wall_ms,
                  best_total_px, mean_total_px, runs[] with the same cost fields as run.json plus backend
                  and threads; written by vrp-cli sweep, consumed by vrptools sweep/gate-status
```

Python consumes these for analysis/plotting/geodata; it must not silently repair malformed results —
a schema violation is a C++ bug and must fail the test suite.

### 4.3 Normalisation decisions encoded in the contract

* **Depot = index 0** everywhere; the loader records which legacy source a matrix came from, because
  the archive contains three conventions (depot first in `x711_VRP_data.mat`, depot last in
  `final_data_edit.mat`/`data.txt`, depot first-but-different-run in `shortestPathMatrix.txt`).
* **Coordinates are `(row, col)` pixels** of a 2547×3520 image (verified: 186/189 stores have a red tag
  pixel within 8 px in that order, 1/189 when swapped). Column names say so: `row_px`, `col_px`.
* **Costs are integers in pixels**; float appears only for the time proxy and ratios.
* Adjacency uses `int32` with an explicit invalid sentinel (the legacy `uint16`-with-0 adjacency caused
  an underflow bug while re-exporting edges).

---

## 5. C++ core design (sequential first, parallel-ready)

* `VrpInstance` immutable and passed explicitly — replaces MATLAB script globals
  (`shortestPathMatrix`, `q`, `W`, `storeCoord`).
* `DistanceMatrix`: flat row-major `int32`, bounds-checked accessor, symmetry/zero-diagonal asserts.
* Splitting DP: prefix states 1…n+1 with `cost[]`, `pred[]`, backward extension while
  `load ≤ W` (+ optional `cost ≤ D`, `time ≤ T`); O(n·L), L bounded by capacity; must reproduce the
  MATLAB trip boundaries for identical chromosomes (parity harness, §9).
* GA engine ported from the actual MATLAB operator mix, not from a textbook GA:
  roulette on inverse cost (`prob ∝ 1/obj`), two sorted cut points with segment exchange and
  order-preserving refill, swap/insertion/inversion mutations, adaptive mutation schedule
  (`mutationRateInit`, `mutationDelta`, `periodAlt`), elite ticket rate (`ticketRateInit/High`),
  greedy parent-replacement, VRP population seeded with the TSP tour, optional 2-opt.
  Defaults reproduce the final MATLAB configuration: population 20, crossover 0.8,
  mutation 0.025 (+0.01 step), 1000 / 100 000 / 1000 generations, W = 500, D = 9000, T = 8,
  k1 = 0.001, k2 = 0.01.
* Objective stays Σ over trips Σ over legs (depot-bracketed), as in `docs/OPTIMIZATION_OBJECTIVE.md`.
* Three modes: **A parity** (capacity only, matches the shipped solver), **B faithful** (capacity + D + T
  enforced inside the fitness), **C extended** (penalties, optional real time matrix).

### 5.1 Sequential first, but parallel-shaped from day one

These rules are what make "add oneTBB later" a localized change instead of a rewrite. They cost nothing
in the sequential implementation.

1. **Shared data is immutable after load.** `VrpInstance`, `DistanceMatrix`, `RoadGraph` are read-only;
   any task may read them concurrently without locks or copies. No lazy caches, no memoisation hidden
   inside accessors.
2. **Fitness evaluation is a pure function.** `Cost evaluate(const Chromosome&, const VrpInstance&)` —
   no member state, no singletons, no globals (this is also the fix for the MATLAB script globals).
3. **Generation double buffering.** The MATLAB code overwrites parents in place ("replace parent if the
   child is better"). The C++ core always builds `next_population` from reads of `population` only.
   This removes read/write races and makes per-chromosome work independent. It is a *deliberate
   deviation* from the MATLAB flow → must be A/B tested in the parity harness (§8) and recorded in the
   parity report.
4. **Chromosome-local mutation only.** A task touches one chromosome slice; scratch memory comes from a
   pooled per-task arena, never `new`/`delete` inside the DP loop.
5. **Order-independent randomness.** RNG is keyed, not chained: `Rng(StreamKey{run_seed, stage,
   generation, individual_index, op_tag})` seeds a private `mt19937` per draw site. Selection draws,
   crossover cut points, mutation operator choice — all keyed. Consequence: identical results for 1 or
   32 threads, and no dependence on evaluation order. A single shared generator advanced in loop order
   is explicitly banned.
6. **Deterministic reductions.** Best-solution tracking is an associative/commutative combine
   (min cost, tie-break by chromosome index, then by route id), not a shared "if better, update".
   Gathered results are re-sorted by id before writing, so output does not depend on completion order.
7. **Hot loops call the seam, not a library.** Every parallelisable loop goes through
   `ExecutionPolicy` (§5.3). In phase 1 the only backend is the sequential one.
8. **Measure before parallelising.** Each stage emits timings (`tsp`, `vrp`, `trips`, per-generation
   evaluation) into `run.json`, so the later decision of *what* to parallelise is based on the C++
   profile rather than on guesses.

### 5.2 Parallelisation seams (where future oneTBB code goes)

| Level | What runs in parallel | Granularity / expected payoff | oneTBB construct | Parity/semantic risk |
|---|---|---|---|---|
| 1. run / sweep | independent seeds, modes, instances | embarrassingly parallel, ≈ N× — the largest and safest win | `parallel_for` over run specs, or simply N processes launched by `vrptools sweep` | none (runs are independent) |
| 2. stage 3, trip optimisation | one sub-GA per route (~7–20 routes) | coarse-grained, good speed-up, low contention | `parallel_for` over routes, each inside its own `task_arena` | none if RNG keyed by `(route_id, generation, index)` |
| 3. population fitness | 20 splitting-DP evaluations per generation | fine-grained; payoff depends on DP cost — must amortise dispatch | `parallel_for` with grain size, or `parallel_pipeline` (evaluate → crossover/mutate → 2-opt → insert) | none, provided evaluation stays pure |
| 4. island model | several independent populations with periodic migration | large potential gain, but it is a **model change** | `parallel_for` over islands + barrier at migration | **changes search dynamics and results** → mode C only, never parity mode |
| 5. graph stage | Dijkstra from 189 store nodes | coarse, 189 independent tasks, ~N× on that stage | `parallel_for` over sources | none (distances identical) |
| 6. roulette selection | cumulative inverse-cost scan | small payoff (population 20) | `parallel_scan` | none if scan order is preserved |
| 7. inside the splitting DP | parallel extension of candidate trip ends | fine-grained, high overhead, low payoff, tie-breaking hazards | not planned | nondeterminism risk — explicitly out of scope |

**Expectation management (Amdahl).** With population 20, cheap DP evaluations, and 100 000 generations,
per-generation parallelism saturates quickly: selection, elitism bookkeeping and migration-free GA
mechanics stay serial. So the realistic ordering of payoff is **1 (sweeps) ≥ 2 (trips) ≥ 3 (fitness) ≥
4 (islands, model change) > 5–7**. Level 3's real value is that it makes *larger populations* affordable —
which is a model decision, tracked as such (§12).

### 5.3 The `ExecutionPolicy` seam

* New `parallel` domain, public headers under `include/vrp/parallel/`:
  * `execution_policy.hpp` — interface for `for_each(first,last,fn)`, `generate`, `reduce(init, fn1, fn2)`,
    `available_parallelism()`, arena sizing.
  * `scratch_pool.hpp` — per-task reusable buffers (`cost[]`, `pred[]`, scratch chromosome copies).
  * `rng_stream.hpp` — `StreamKey` + per-key generator, documented in the header as the determinism
    contract.
* Implementations: `src/parallel/sequential/` (always built, the phase-1 default) and
  `src/parallel/tbb/` (built only when `VRP_ENABLE_TBB=ON`). **Only files under `src/parallel/tbb/` may
  include `<oneapi/tbb/...>`** — the algorithm domains never see oneTBB, so OpenMP or a plain thread
  pool remain swappable alternatives.
* CMake: `find_package(TBB CONFIG REQUIRED COMPONENTS tbb)` and link the imported target `TBB::tbb`
  (upstream oneTBB 2023.2.0, Apache-2.0, UXL Foundation; this machine already ships `libtbb-dev`
  2021.11.0 with `/usr/include/oneapi/tbb`, g++ 13.3, CMake 3.28, 32 cores — enough to develop and
  measure without extra setup). Two targets: `vrp_parallel` (interface + sequential backend) and
  `vrp_parallel_tbb` (backend, links `TBB::tbb`).
* Arena discipline: the pipeline owns **one** `task_arena` sized from config (`--threads N`, default
  auto); nested parallel regions execute inside it so stages cannot oversubscribe the machine.
* Configuration and fallback: `config.json` carries `parallel: {backend: "seq|tbb", threads, stages:
  ["sweep","trips","fitness","graph"]}` so parallelism is enabled per stage, not globally. If the
  `tbb` backend is requested but the binary was built without it, the CLI falls back to `seq` and
  prints a warning — the same binary behaves identically on machines without oneTBB.
* Reproducibility record: `run.json` must include `backend`, `threads`, oneTBB version, data hash,
  config hash, seed — no reported number without them.

### 5.4 Data layout and memory rules that keep parallelism cheap

* `DistanceMatrix`: flat row-major `int32`, 189×189 = 35 721 entries ≈ 143 KB — read-only and
  cache-friendly; safe for unrestricted concurrent reads, no false sharing.
* Chromosomes: contiguous `int32` storage — one flat `int32` buffer of `population × n` with a fixed
  stride (a row per chromosome) rather than a vector of independently allocated vectors, so tasks own
  disjoint, equally sized slices. Row stride padded to a cache-line multiple if profiling shows false
  sharing (only relevant once mutation writes are concurrent).
* Splitting DP: reusable per-task buffers (≤ 190 × `int64` for `cost`/`pred` + one scratch chromosome),
  acquired from `scratch_pool` — zero allocation in the inner loop, which is what makes level-3
  granularity viable at all.
* Results gathering: per-task slots pre-sized by index, gathered in id order — output independent of
  completion order.
* No shared counters, no shared `best_solution` variable, no lazily initialised caches.

### 5.5 Verification requirements introduced by the parallel design

* **Determinism matrix test:** one seed + one data set must produce a byte-identical `solution.json` for
  `seq`, and for `tbb` with `--threads 1,2,4,8,32` (deterministic stages: tour costs, trip boundaries,
  totals).
* **Stage-wise switching test:** enabling `trips` while keeping `fitness` serial must not change results
  versus fully serial (it changes wall time only).
* **Sanitizers in CI:** ThreadSanitizer build for the `tbb` backend; ASan/UBSan for `seq`.
* **Speed-up gate:** the benchmark report records per-stage wall time for `seq` vs `tbb` and the achieved
  scaling; a stage whose measured speed-up is < 1.3× is reverted to sequential rather than left
  half-parallel.
* **Parity vs parallel separation:** the MATLAB parity harness always runs on the `seq` backend; the
  parallel backend is validated by the determinism matrix, not by comparison against MATLAB.

### 5.6 "Flexible enough" as an acceptance checklist for phase 1 code

The sequential implementation is only accepted if it satisfies all of:

1. no mutable global or singleton state anywhere in the fitness path;
2. `VrpInstance` passed by const reference everywhere;
3. generations double-buffered; RNG keyed per draw site (no shared generator chain);
4. all hot loops go through `ExecutionPolicy`, with only the sequential backend compiled in;
5. DP scratch memory pooled per task, no per-evaluation allocation;
6. oneTBB appears in exactly one source folder (`src/parallel/tbb/`) and one CMake target;
7. stage timings and backend/thread metadata written to `run.json`;
8. reductions deterministic (associative + tie-break rules documented in `include/vrp/parallel/`).

---

## 6. Python toolchain design

Commands (each one small, pipeable, no optimisation logic):

```
vrptools convert      --legacy exports/code/final_711_vrp --out data/          # .mat -> csv/json
vrptools validate     --data data/                                            # schema + physical sanity
vrptools rebuild      --data data/ --compare distance_matrix.csv              # scipy dijkstra cross-check
vrptools run          --data data/ --config config/parity.json --out results/ # invokes vrp-cli
vrptools sweep        --data data/ --seeds 1..50 --mode A,B                   # repeated runs, collect stats
vrptools compare      --a matlab_reference.json --b results/run.json          # parity report
vrptools plot         --results results/run.json --what convergence,tours,costs
vrptools map          --results results/run.json --data data/ --out figures/  # PIL/OpenCV overlays
vrptools geo          --results results/run.json --calibration geo/calib.json # pixel->latlon, geojson/kml
vrptools report       --results results/ --figures figures/ --out REPORT.md
vrptools bench        --data data/benchmarks --budget 30s                     # vs .opt values
```

Library policy: `requirements.txt` pinned, installed **only into a project venv**
(`python -m venv .venv && .venv/bin/pip install -r requirements.txt`); never `apt install python3-*`.
Baseline available here already: numpy 1.26, scipy 1.11, Pillow 10.2, matplotlib 3.6, OpenCV 4.6.
To add in the venv: pandas (optional), pyproj/shapely (only if georeferencing is chosen),
pytest, and optionally `ortools` for reference validation (heavy; keep it out of the core requirements).

---

## 7. Visualisation and outputs (Python-owned)

| Output | Tool | Replaces |
|---|---|---|
| Route overlay PNG on `final_edit_map_area.jpg` (per-truck colours, depot marker, optional labels) | PIL/OpenCV — same approach proven in this session (`exports/711_store_positions_circles.png`) | `plotVRP_Routes_711_colour.m`, `plotTruckPathLOSBenchmarkRoutes*.m` |
| Convergence curves (best cost per generation), stage-comparison bars, per-trip distance/load charts | matplotlib | `plotResultsGA.m`, `plotTSP*.m` |
| Skeleton/coverage diagnostics (isolated nodes, snap offsets) | matplotlib/PIL | ad-hoc MATLAB figures |
| Solution tables CSV/JSON | Python formatting of C++ results | `disp(...)` output |
| GeoJSON/KML/interactive map | pyproj + shapely/folium, only after the §10 decision | none (did not exist) |

---

## 8. Testing strategy

The evidence that each test level can actually be checked against is inventoried in §15, with the
acceptance thresholds for each gate.

| Level | Where | Content |
|---|---|---|
| C++ unit tests | CTest + **Catch2 v3.16.1** (FetchContent, `catch_discover_tests`, §16.3) | DP on tiny hand-solved instances (n = 3, 4), capacity boundary (= W), single-trip and all-singleton splits, GA operator validity over 10⁵ random applications, matrix asserts |
| Python unit tests | pytest | converters (`.mat` → csv) golden values, validators rejecting corrupted files, `rebuild` accuracy vs the stored matrix (currently 0.6 px max / 98.4 % within 0.5 px), geo transform round-trips |
| Cross-language parity harness | pytest driving `vrp-cli` | fixed chromosome list exported from MATLAB → identical split cost and trip boundaries; identical tour costs for identical tours |
| Golden data regression | Python | 189 locations, depot row 1829 / col 2757 → node 2437, 2852 nodes, 3081 edges, edge length min 4.0 / max 468.6 px, matrix min 15 / mean 1471 / max 3661 px, 37 isolated skeleton nodes |
| Statistical parity | Python | 50 seeds per mode, compare best/mean/median objective and truck count vs MATLAB runs (target within a few %) |
| Benchmark regression | C++ runs driven by Python | AUGER instances within a stated % of the shipped `.opt` values (A-n32-k5, A-n45-k6, A-n80-k10, B-n39-k5, F-n135-k7, M-n200-k17) |
| Optional external reference | Python + OR-Tools | independent optimum for medium instances to catch systematic errors in the C++ splitting DP |
| Performance gate | CI script | splitting evaluation for n = 189 well under 1 ms; full 100 000-generation VRP stage in seconds |

MATLAB/Octave are not required for CI: the MATLAB reference values were captured once, exported to JSON
(this session already produced the equivalent CSVs). Note: Octave is not installed in this environment,
so re-running MATLAB code for new reference values is a manual, separate step.

---

## 9. Build and repository layout

```
work/port-cpp/
├── concept.md                    this document (currently stored as `work/port-to-cpp-concept.md`)
├── cpp/                          C++17 core + vrp-cli
│   ├── CMakeLists.txt
│   ├── include/vrp/              public headers only (the library's API surface)
│   │   ├── core/                 instance.hpp  distance_matrix.hpp  types.hpp  units.hpp
│   │   ├── graph/                road_graph.hpp  dijkstra.hpp  path.hpp
│   │   ├── genetic/              chromosome.hpp  ga_config.hpp  ga_engine.hpp  fitness.hpp
│   │   ├── vrp/                  splitter.hpp  route.hpp  solution.hpp  feasibility.hpp
│   │   ├── pipeline/             pipeline.hpp  stage_flags.hpp  run_metadata.hpp
│   │   ├── io/                   instance_loader.hpp  result_writer.hpp  csv.hpp  json.hpp
│   │   └── parallel/             execution_policy.hpp  scratch_pool.hpp  rng_stream.hpp
│   ├── src/                      implementation (.cpp) + private headers
│   │   ├── core/  graph/  genetic/  vrp/  pipeline/  io/
│   │   │   └── detail/           internal headers, never included outside their own library
│   │   ├── parallel/
│   │   │   ├── sequential/       default backend, always built
│   │   │   └── tbb/              oneTBB backend, only place allowed to include <oneapi/tbb/...>
│   │   └── app/                  vrp-cli main.cpp (no headers published)
│   └── tests/                    CTest: unit/, parity/, benchmarks/
├── python/                       vrptools package (no optimisation logic)
│   ├── pyproject.toml, requirements.txt
│   ├── vrptools/{convert,validate,rebuild,run,sweep,compare,plot,map,geo,report,bench}.py
│   └── tests/                    pytest
├── data/                         frozen, checksummed CSV/JSON (produced by vrptools convert)
├── reference/                    golden values and expected bands for the gates V0–V7 (§15)
├── config/                       parity.json, faithful.json, extended.json, benchmarks.json
├── results/                      run.json / solution.csv produced by vrp-cli
├── figures/                      PNG/matplotlib output
├── geo/                          calibration + geojson/kml (if chosen)
├── docker/                       Dockerfile(s), compose.yaml, deps manifest (§16)
├── scripts/                      Octave parity harness scripts (run in the octave-parity container)
└── docs/                         generated reports: parity report, benchmark report, third-party.md
                                  (distinct from the repository-root `docs/`, which holds the archive
                                  audit, legacy inventory, problem model and legacy report)
```

### 9.1 `include/` vs `src/` convention

* **Public API lives only in `include/vrp/<domain>/`.** Anything a caller (another domain, the CLI, a
  test) may include must be there; anything else stays in `src/<domain>/` or `src/<domain>/detail/`.
* **One include root, prefixed namespace.** Every public header is addressed as
  `#include "vrp/core/instance.hpp"` — never as a bare filename and never relative across folders.
  CMake sets this with `target_include_directories(<lib> PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)`.
* **Header naming mirrors the type:** `vrp::core::VrpInstance` → `vrp/core/instance.hpp`; one dominant
  type per header, small companions (`types.hpp`, `units.hpp`) allowed.
* **Include hygiene:** public headers are self-contained (include what they use), keep the standard
  library only, no implementation details, no third-party headers; internal helpers go to
  `src/<domain>/detail/` or stay file-local. `.hpp` for headers, `.cpp` for implementation.
* **Dependency direction is enforced by separate CMake library targets**, one per domain, and each
  target links only downwards:

  ```
  core  ←  graph, vrp, io
  vrp   ←  genetic (fitness policy), pipeline
  io    ←  pipeline, app
  pipeline ← app            (app/ links everything, publishes nothing)
  ```

  `core` publishes no dependency on any other domain; `genetic` may know `vrp` only through the
  `fitness.hpp` policy interface, never through `splitter.hpp` internals.
* **Library vs executable:** seven static libraries (`vrp_core`, `vrp_graph`, `vrp_genetic`, `vrp_vrp`,
  `vrp_pipeline`, `vrp_io`, `vrp_parallel`) plus the `vrp-cli` executable from `src/app/`. Tests link
  the libraries they exercise; the CLI is the only target that links all of them.
* **Optional parallel backend:** `vrp_parallel` (interface + sequential backend) is always built;
  `vrp_parallel_tbb` is built only when `VRP_ENABLE_TBB=ON` and is the only target linking `TBB::tbb`.
  The algorithm libraries depend on `vrp_parallel` alone, never on `vrp_parallel_tbb` or on oneTBB
  directly — that is what keeps OpenMP / std::thread alternatives open (§5.3).
* **Tests mirror the layout:** `cpp/tests/unit/core/`, `cpp/tests/unit/vrp/`, … plus `tests/parity/`
  (fixed-chromosome comparison against the exported MATLAB values) and `tests/benchmarks/`
  (AUGER instances from `data/benchmarks/`). Test-only headers live under `tests/`, never under
  `include/`.
* **Rationale for the split:** the public headers are the contract that the Python toolchain and the
  benchmark harness reason about (types, units, index conventions), while DP internals, heap
  implementations and allocation strategies stay private and can be replaced (mode B/C experiments,
  a future bound solver) without touching callers.

* C++: **built and run only inside Docker containers** (§16); C++17; standard library only in the core;
  Catch2 and cxxopts integrated with CMake `FetchContent`, pinned — nothing installed system-wide;
  public API under `cpp/include/vrp/<domain>/`, implementation under `cpp/src/<domain>/`.
* Python: project venv, pinned `requirements.txt`, `vrptools` CLI with argparse subcommands (host venv;
  no global pip/apt installs).
* CI order: build C++ → run C++ tests → `vrptools convert/validate/rebuild` → `vrptools run` →
  C++/Python test suites → parity + benchmark gates → generate figures/report artifacts.

---

## 10. Units and georeferencing (Python-owned decision)

All current data is in map pixels; `k1 = 0.001`, `T = 8` is a distance proxy, and `D = 9000` px exceeds
any real tour (max pairwise 3661 px). Options:

1. **Pixels only** (default): honest port, every number labelled `px`, no new assumptions.
2. **Calibrate now (Python task):** pick ≥2 identifiable landmarks on the 3520×2547 map, record their
   lat/lon in `geo/calibration.json`, derive `px_per_km`, then `min_per_km` from an assumed delivery
   speed + service time → D and T become meaningful and modes B/C become testable.
3. **Validate the skeleton against a routing engine** (OSRM/Valhalla or an OR-Tools matrix built from
   real road data) to see how far the hand-drawn 2009 skeleton distorts true distances.

Recommended order: ship 1, then do 2 as a small Python spike, then 3 only if the project continues.

---

## 11. Migration plan (revised for two languages)

Executable form of this plan — tasks, estimates, acceptance criteria per task, sequencing and a
start-here list — is in `work/port-cpp/roadmap.md` (milestones M0–M9 mapped to the tags in §17.3).

| Phase | Language | Content | Deliverable / gate | Effort |
|---|---|---|---|---|
| 0 | — | sign off mode order (A → B), units, depot convention, data schemas, boundary rules; git remote + `.gitignore` + licence settled (§17) | this document approved; repository scope fixed | 0.5 d |
| 1 | Python | `vrptools convert` + `validate` + `checksums`; normalise the exported CSVs | frozen `data/` with hashes; validators green (**gate V0**) | 1 d |
| 1b | Python | freeze `reference/` golden pack (§15.4): legacy path tree, matrices, benchmark optimums, published results, both legacy configs | V0–V2 testable before any C++ code exists | 0.5 d |
| 2 | Python | `rebuild` (scipy Dijkstra) + `compare` against the shipped matrix | documented ≤1 px agreement, path reconstruction test | 0.5 d (already prototyped) |
| 3 | C++ | `core`, `io`, `DistanceMatrix`, validation asserts | data tests green in C++ | 1–2 d |
| 4 | C++ | splitting DP + route builder | MATLAB parity harness green (identical splits for identical chromosomes) | 2–3 d |
| 5 | C++ | GA engine + pipeline + `vrp-cli` + JSON results — **sequential, but parallel-shaped** (§5.1, §5.6 checklist enforced at review) | operator tests green; TSP and VRP stages run end to end; checklist §5.6 fully satisfied | 3–4 d |
| 6 | Python | `run`, `sweep`, `compare`, `plot`, `report` | convergence/tour charts, seed-sweep statistics, Markdown report | 1–2 d |
| 7 | Python | `map` overlay renderer (PNG) | presentation-grade route maps without MATLAB | 1 d |
| 8 | both | benchmark regression vs `.opt`, performance gate, parity report | documented parity + speed-up | 1–2 d |
| 9 | Python | optional: georeferencing spike, GeoJSON/KML, OR-Tools reference comparison | decision + artifacts for §10 | open |
| 10 | C++ | optional: `graph` module (CSR + Dijkstra) in the binary, mode B/C experiments, real time matrix | standalone distance rebuild | open |
| 11 | C++ | **oneTBB backend**: `vrp_parallel_tbb` + `task_arena`, enabling seams in the payoff order sweeps → trip optimisation → fitness evaluation | determinism matrix identical to `seq`; TSan clean; measured per-stage speed-up, sub-1.3× stages reverted | 2–3 d |

Core port (phases 0–8) ≈ **3 weeks**; the Python toolchain is intentionally built *before* the core
(phases 1–2) because it is what makes the port measurable.

---

## 12. Open decisions

1. **Mode A first** (recommended, gives measurable parity) or straight to mode B.
2. **Graph/shortest-path code location:** Python for conversion+validation only (recommended default)
   versus also a C++ `graph` module so `vrp-cli` can rebuild matrices without Python (phase 10).
3. **Language binding:** subprocess + files (recommended, simple and testable) vs `pybind11`
   (convenient, but couples builds and complicates CI).
4. **Infeasibility policy** in modes B/C: penalty weights, repair heuristics, or chromosome rejection.
5. **Units:** pixels only for the first release, or calibrate `px_per_km` immediately (§10).
6. **Plot library:** matplotlib (recommended, already installed) vs plotly for interactive review.
7. **OR-Tools as a test-only dependency:** allowed or excluded from the repository entirely.
8. **Parallelism scope for phase 11:** which seams to enable first — recommended order sweeps →
   stage-3 trip optimisation → population fitness evaluation (§5.2); islands/island migration and
   intra-DP parallelism deliberately excluded.
9. **Parallelism and reproducibility policy:** accept keyed-RNG determinism (recommended — identical
   output regardless of thread count) or keep the MATLAB-style single shared RNG chain (faster to port,
   but results then depend on execution order and parallel runs become non-reproducible).
10. **Generation double buffering vs in-place parent replacement:** double buffering is required for any
    concurrent GA and is the recommended default, but it can change results relative to the MATLAB
    in-place flow — confirm the difference in the parity report before mode A numbers are quoted.
11. **Parallel sweep ownership:** parallelism across runs inside `vrp-cli` (`parallel_for` over run
    specs) or across processes launched by Python `vrptools sweep` (recommended: simpler, crash-isolated,
    easier to schedule in CI).
12. **Which legacy configuration is the parity reference** — the deck's (250 k / 200 k / 5 k generations,
    crossover 0.5 / 0.6 / 0.5) or the archived code's (1000 / 100 000 / 1000, crossover 0.8)? Both must be
    preserved as config files; only one can be called "the" parity configuration (§15.1 E11/E12, §15.6).
9. **GA engine shape:** one engine with pluggable fitness (recommended) vs two solvers mirroring
   `ga_solver_V5.m` / `ga_solver_vrp_V2.m`.
10. **Any embedded target** for the C++ core (Mechatronics context) — would constrain allocations and
    floating-point use.

**Resolved by §16:** C++ builds and runs exclusively in Docker containers; Catch2 + cxxopts (+ oneTBB)
are integrated through pinned `FetchContent` declarations, never installed system-wide; thread counts are
always pinned in `config.json` rather than auto-detected.

---

## 13. Risks (updated for the hybrid design)

| Risk | Mitigation |
|---|---|
| Schema drift between the Python writer and the C++ reader | `schema_version` in every file, header-name assertions in C++, `vrptools validate` in CI before `vrptools run` |
| Two implementations of the same graph logic diverge (Python validation vs C++ runtime) | Python path labelled validation-only, discrepancy budget documented (≤1 px, currently 0.6 px max); C++ result files are authoritative |
| Python becomes the place where "quick algorithm experiments" happen, eroding the C++ core | hard rule: no optimisation logic in Python; experiments go to C++ modes B/C, Python only orchestrates and measures |
| GA parity fails because operators were "simplified" | port the operator mix from the specific MATLAB lines; parity harness before feature work |
| Pixel-only numbers mistaken for kilometres | unit suffixes in every column and plot axis (`_px`), config-driven unit mode with an explicit warning banner when uncalibrated |
| Dual toolchain maintenance burden | thin Python layer, no algorithm duplication, pinned requirements, single CI pipeline |
| Parallel version silently changes results (shared RNG chain, in-place population updates, unordered reductions) | keyed RNG streams, double-buffered generations, associative reductions with documented tie-breaks, determinism matrix test across `--threads 1..32` (§5.1, §5.5) |
| Over-parallelising low-payoff seams (intra-DP, roulette scan) and adding nondeterminism for nothing | seams ranked by measured payoff (§5.2); stage timings in `run.json`; rule: revert any stage whose speed-up is < 1.3× |
| oneTBB leaking into the algorithm core and freezing the design to one library | one `parallel` interface, one backend folder/target, compile-time `VRP_ENABLE_TBB`, runtime fallback to `seq` |
| Oversubscription when nested stages parallelise | single pipeline-owned `task_arena` sized from config; per-stage enable list in `config.json` |
| Distro oneTBB too old to respect container CPU quotas (Ubuntu 24.04 tops out at 2021.11, quota detection arrived in 2022.3) | oneTBB also supplied by pinned `FetchContent` (§16.3); explicit `threads` in config; `default_concurrency()` recorded in `run.json` |
| FetchContent needs network on a clean CI configure | persistent `/opt/vrp-deps` cache volume or a `deps-warm` image stage; local-archive override with the same `URL_HASH`; offline configure tested explicitly |
| Parity or performance claims not traceable to the code that produced them | `run.json` metadata committed together with the producing commit; milestone tags per gate set (§15.2, §17.3) |
| Large legacy or binary assets accidentally committed and bloating history | tracked-scope matrix fixed before the first commit (§17.2); 202 MB archive and generated images ignored; dependency tarballs re-fetched from manifest digests |
| Missing map-stage inputs prevent re-deriving the skeleton | data files frozen + checksummed; upstream stage declared legacy, its outputs are the contract |
| No known optimum for the 711 instance | quality judged via benchmark `.opt` regression (and optional OR-Tools reference), 711 numbers reported as relative improvements |

---

## 14. What changes compared to revision 1

| Revision 1 (MATLAB→C++ only) | Revision 2 (C++ core + Python toolchain) |
|---|---|
| C++ `export/` module with PNG overlay via stb_image | moved to Python (PIL/OpenCV/matplotlib); C++ writes CSV/JSON only |
| Optional MAT reader inside the C++ core | `.mat` reading is exclusively a Python `convert` step; core never sees `.mat` |
| C++ `graph` module as the primary distance-rebuild path | Python `rebuild` (scipy) is the day-to-day path, proven to 0.6 px; C++ `graph` demoted to optional phase 10 |
| Manual benchmark validation described | concrete plan: AUGER `.opt` regression plus optional OR-Tools reference solver (Python) |
| Test harness "unit + regression" | split into C++ unit tests, pytest suites, and a cross-language parity harness driven from Python |
| Single deliverable (`vrp-cli`) | two artifacts: `vrp-cli` (C++) and `vrptools` (Python package/CLI) with versioned file contracts |
| Layout without an `include/` boundary | public API under `cpp/include/vrp/<domain>/`, implementation under `cpp/src/<domain>/`, dependency direction enforced by per-domain CMake targets (§9.1) |
| Sequential-only assumption | sequential implementation first, but all hot loops behind an `ExecutionPolicy` seam; oneTBB becomes an optional backend (`vrp_parallel_tbb`) added in phase 11, with keyed RNG and double-buffered generations making thread-count-independent results a design requirement (§5.1–§5.6) |
| Validation plan based on assumed reference values | validation grounded in an audited evidence inventory with per-phase gates V0–V7 and explicit "not verifiable" limits (§15) |

---

## 15. Legacy evidence inventory and validation gates

This chapter answers one question: **how far can the C++ implementation be validated against legacy
material while it is being developed?** Findings come from the archived `.mat` data, the AUGER
benchmark files, code comments in the MATLAB sources, and the final presentation
(`…711 stores-final.ppt`, converted with LibreOffice to `exports/ppt_final/`, 33 slides — the
richest source of legacy *results*; the conversion needed a fresh `-env:UserInstallation=` profile).

### 15.1 Evidence inventory

| ID | Legacy evidence | Where | Verifiability for the C++ port |
|---|---|---|---|
| E1 | Store coordinates/roles, depot = (row 1829, col 2757) → skeleton node 2437, 189 nodes | `final_data_edit.mat`, `storeCoord.txt`, `exports/711_store_coordinates.csv` | exact |
| E2 | 2852 skeleton nodes, `connNodesMatrix` adjacency → 3081 undirected road edges | `final_data.mat` (`.mat` only), `exports/711_road_edges.csv` | exact |
| E3 | **`optPathData`: `minPathLength` (2852, double) + `optPredecessor` (2852) — the complete legacy shortest-path tree from node 2437** | `final_data_edit.mat` | **exact — already reproduced**: independent Dijkstra matches with max diff 0.0000 px, 100 % predecessor agreement, same 39 unreachable nodes |
| E4 | 189×189 `shortestPathMatrix` (stored as **uint16**, i.e. rounded) and `shortestPathPredMatrix` (189×2852) | `final_data_edit.mat`, `matlab2/data.txt`, `Final Project/matlab/shortestPathMatrix.txt` | exact for paths, ±1 px for the stored integer matrix (see §15.3) |
| E5 | AUGER benchmark instances with published optimums and **optimal route sets**: A-n32-k5 787.08, B-n39-k5 553.27, A-n45-k6 944.88, A-n80-k10 1766.50, F-n135-k7 1170.65, M-n200-k17 1373.00 | `benchmark/*.mat|.vrp|.opt` | exact optimums → quality gates |
| E6 | The project's **own published GA results** (30-run statistics): GA 787.25 (0.02 %), 556.46 (0.58 %), 960.83 (1.69 %), 1811.36 (2.54 %), 1233.06 (5.32 %), 1384.7 (0.85 %); variances 0.0979 / 10.66 / 50.20 / 114.65; SA 812.4 / 620.8 / 976.4 / 1954.4 / 1373.8 / 1733.6 | final presentation | statistical bands |
| E7 | Historical relative errors recorded as code comments in `xMain_tests_benchmark2.m`: 0.0, 0.0028, 0.0202, 0.056 | MATLAB source | statistical bands (confirms run-to-run spread) |
| E8 | **7-Eleven results:** TSP tour 67.2 km = **31 592 px**; VRP total **92.98 km**, 7 trips of 10.01 / 15.47 / 9.48 / 20.25 / 11.61 / 9.71 / 16.45 km with times 5.08 / 7.60 / 4.72 / 9.87 / 5.70 / 5.00 / 8.30 h; five test runs 92.88 / 95.10 / 95.01 / 95.985 / 94.36 km | final presentation | total-cost band + trip count; **not** route membership |
| E9 | Implied map scale: 31 592 px = 67.2 km → **≈470 px/km**, map extent ≈7.5 × 5.4 km | derived from E8 | resolves the `px_per_km` question (§10) |
| E10 | Legacy operating time totals: published 46.27 h; model `Σ px·k1 + 188·k2` (k1 = 0.001, k2 = 0.01) predicts 45.59 h (−1.5 %), but per-trip implied store counts do not sum to 188 | derived from E8 | the exact time model is **not** pinned down → open item |
| E11 | Legacy GA configuration for the 711 runs: stages 250 000 / 200 000 / 5 000 generations, population 20, crossover 0.5 / 0.6 / 0.5, swap 0.0005 / 0.001 / 0.0005, inversion 0.07 / 0.08 / 0.07 | final presentation | must be reconciled with E12 before any number is compared |
| E12 | Archived driver configuration: 1000 / 100 000 / 1000 generations, population 20, stage-1 crossover 0.5, swap 0.0005, inversion 0.07 (matches the presentation's first stage), GA file default crossover 0.8 | `matlab3/xMain_tests_711.m`, `ga_solver_vrp_V2.m` | the archived code is **not** the exact configuration behind E8 |
| E13 | Visual-only evidence: MATLAB figure bitmaps (`matlab2/images/*.bmp`), 42 images in the final deck | archive | eyeball sanity only |
| E14 | SA algorithm description (T0 = 1000, T_end = 0.1, cooling 0.99ᵏ) with results E6, **but no SA implementation anywhere in the archive** (all `.m` files and both `.rar` contents checked) | presentation only | not reproducible; documentation value only |
| E15 | `x711_VRP_data.mat:routesSolution` and `optimalCost` are **empty**; no seeds, no final population/chromosomes are stored | `x711_VRP_data.mat` | the 711 solution itself is not reconstructible from data files |

### 15.2 Validation gates, mapped to the migration phases

| Gate | What is validated | Pass criterion | Evidence | Available from phase |
|---|---|---|---|---|
| **V0 data integrity** | instance, coords, mapping, demands, checksums | byte-identical to the frozen reference pack; validators green | E1, E2 | 1 (Python) |
| **V1 distance tree** | C++/Python Dijkstra over the road graph | reproduces `optPathData.minPathLength` with **max 0.0000 px**, identical predecessor tree, identical 39 unreachable nodes | E3 | 2–3 |
| **V2 pairwise matrix** | 189×189 store distances | identical to `optPathData`-derived values; within ±1 px of the stored uint16 `shortestPathMatrix`; identical path reconstruction (e.g. depot→store 1 = 2964.7 px) | E3, E4 | 2–3 |
| **V3 tour cost** | `getTruckPathLength` equivalent | for a fixed ordered tour, cost equals the sum of matrix legs, stable across `--threads 1..32` | E4 | 4 |
| **V4 splitting DP semantics** | trip boundaries and cost for fixed chromosomes | identical to values regenerated from the archived MATLAB splitter (Octave harness, §15.5); on hand-solved tiny instances exactly correct | E4 + regenerated | 4–5 |
| **V5 benchmark quality** | full TSP+VRP pipeline on AUGER instances | within a stated % of the published optimum (start gate ≤ 5 % for n ≤ 80 within a fixed budget; F-n135-k7 ≤ 8 %) | E5 | 5, 8 |
| **V6 statistical parity** | GA behaviour, not a single run | per-instance best/mean/median within the published bands (E6, E7): e.g. A-n32-k5 mean 787.25 ± small variance, A-n80-k10 ≤ ~2.5–5.6 % error across ≥30 seeds | E6, E7 | 6, 8 |
| **V7 7-Eleven sanity** | the real instance | truck count 7; total distance within **43.7–45.2 kpx** (92.88–95.99 km at ≈470 px/km); TSP stage reaching the 31 592 px order of magnitude; per-trip distance spread comparable to E8 | E8, E9 | 6, 8 |
| **V8 parallel determinism** | `tbb` backend | byte-identical outputs to `seq` across thread counts; TSan clean; measured speed-ups | E1–E4 | 11 |

Rule for development: **a phase is not finished until its gate passes**, and gates V0–V3 must run on
every commit (they are seconds of work); V5–V7 nightly; V6 sweeps and the Octave harness on demand.

### 15.3 Precision and rounding rules that the gates force

* The legacy pipeline is **mixed precision**: the path tree (`optPathData`) is double, the stored store–store
  matrix is **uint16 (rounded)**. Therefore:
  * internal C++ costs are computed in `double` from full-precision edge weights;
  * integerisation happens only at output/comparison time, with the rounding rule written down;
  * V1 compares against the double tree with tolerance 0; V2 compares against the uint16 matrix with
    tolerance ±1 px.
* **Edge weights must not be stored rounded to 2 decimals.** Verified: the same Dijkstra reproduces
  `optPathData` exactly with weights recomputed from `(row_px, col_px)`, but drifts up to 0.0455 px with
  the 2-decimal CSV weights. Contract: `road_edges.csv` carries ≥3 decimals, or the C++/Python side
  recomputes `hypot(Δrow, Δcol)` from `road_nodes.csv` (recommended single source of truth).
* Distances stay in **pixels**; km appears only through the configured `px_per_km = 470` (E9), and every
  column/axis keeps its unit suffix.

### 15.4 Reference pack (`reference/`) to freeze before coding

Machine-readable golden values, checksummed, produced once from the legacy files:

```
reference/optpath_min_length.csv        2852 doubles (legacy tree distances)
reference/optpath_predecessors.csv      2852 node ids (legacy tree)
reference/distance_matrix.csv           189x189 stored matrix + derived full-precision matrix
reference/road_nodes.csv / road_edges.csv   full-precision weights
reference/instance.csv                  coords, roles, demands, capacity
reference/benchmarks.json               optimums, optimal route sets, instance parameters
reference/published_results.json        E6, E7, E8 numbers with source slide references
reference/config_legacy.json            E11 and E12 configurations side by side
reference/checksums.txt                 sha256 of every file
```

Everything in this pack is already extractable with the Python tooling demonstrated this session; no
MATLAB needed.

### 15.5 Regenerating the missing algorithm-level references (Octave in Docker)

The archive has **no saved GA state** (E15), so chromosome-level parity cannot be read out — it must be
regenerated:

* Docker is available; Octave is not installed on the host (and must not be installed with apt).
* The optimisation code is Octave-compatible in principle: `ga_solver_V5.m`, `ga_solver_vrp_V2.m`,
  `splittingAlgorithm{,Extended}.m`, `extractVRP_Solution.m`, `getTruckPathLength.m`,
  `constructShortestPathV2.m` use only `figure`, `plot`, `tic/toc`, `imread` — no toolbox calls.
  The image-processing stage is **not** Octave-portable and is out of scope anyway.
* Harness plan (small, bounded):
  1. pilot: run `splittingAlgorithm.m` alone in an Octave container on 20 fixed exported chromosomes →
     dump `chromosome, cumCost, trip boundaries`; this is the single highest-value parity artifact;
  2. then `getTruckPathLength` on fixed tours;
  3. then full TSP and VRP stages with fixed seeds, plotting stubbed, dumping objective-per-generation
     history;
  4. any Octave/MATLAB incompatibility found is recorded as a port note, not silently patched.
* Risk: Octave differences in `rand` streams and in `sort`/tie behaviour mean GA trajectories will
  **not** match run-to-run — that is why the harness targets the *deterministic* functions (splitter,
  tour cost, path reconstruction) rather than whole GA runs.

### 15.6 What cannot be validated (accepted limits)

1. **The exact 711 route assignment.** No stored routes, no seeds (E15); the deck shows trip geometry on
   the map but not store membership. Only totals, trip count and cost bands are checkable (V7).
2. **Exact reproduction of the published benchmark numbers**, because the archived driver configuration
   differs from the deck's (E11 vs E12). Mitigation: port the configuration as data
   (`config/legacy_deck.json` vs `config/legacy_code.json`) and report both variants; treat V6 as band
   matching.
3. **SA comparison** — no code (E14).
4. **Any absolute quality statement for the 711 instance** — no optimum exists; quality is expressed as
   improvement over legacy runs and distance to a reference solver (optional OR-Tools) rather than a
   gap to optimum.
5. **Absolute time constraints** — the operating-time model is only approximately reconstructed (E10).

### 15.7 Consequences for the plan

* §10 units decision is resolved by E9: set `px_per_km = 470` as the working calibration, keep pixel
  output as the authoritative unit, and mark derived km/hours as calibrated estimates.
* New phase **1b (before the core):** freeze `reference/` (V0–V2 become testable immediately).
* Add to phase 4 the Octave pilot for V4 — the splitter is the component whose silent errors would be
  hardest to notice later.
* Open decision added to §12: which legacy configuration (deck E11 or archived code E12) is the
  reference configuration for parity statements.
* `road_edges.csv` precision rule added to §4.1 (§15.3).
* The presentation conversion is now part of the evidence base: `exports/ppt_final/` holds the extracted
  text and the 42 slide images.

---

## 16. Development environment: Docker-based C++ build with FetchContent dependencies

### 16.1 Locked decisions

1. **Every C++ compile, test and run happens inside a Docker container.** Nothing new is installed on the
   host for C++ (no `apt install`).
2. **Third-party C++ dependencies come from CMake `FetchContent`, version-pinned:** Catch2 for unit tests,
   cxxopts for command-line parsing. No distro packages, no vendored source trees committed to the repo.
3. **Python tooling lives in a project venv** on the host (`python -m venv .venv`, pinned
   `requirements.txt`); no global pip/apt installs.
4. The host is used for editing/IDE and the Python venv only; the container is the single build
   environment, so measurement gates (§15) are always taken on a pinned toolchain.

Note on the current machine: the host already ships g++ 13.3, CMake 3.28, ninja, gdb, valgrind,
Catch2 3.4.0 and `libtbb-dev` 2021.11.0. We deliberately **do not use** the host Catch2/TBB: using them
would make the build environment uncontrolled and make V5/V6/V8 numbers incomparable across machines.

### 16.2 Container topology

| Service | Base / pinned content | Purpose |
|---|---|---|
| `cpp-dev` | Ubuntu/Debian base + gcc 13, cmake, ninja, gdb, valgrind, ccache (installed **inside the image**) | edit–compile–debug–test loop; repo bind-mounted; `--cap-add=SYS_PTRACE` for gdb |
| `cpp-ci` | same toolchain versions pinned **by image digest** | clean configure+build, gates V0–V8, sanitizer runs, benchmark and performance measurements |
| `octave-parity` | `gnuoctave/octave` (~1.44 GB compressed) or debian-slim + `apt-get install octave` in-image | regenerate golden values from the archived splitter / tour-cost code (gate V4, §15.5) |
| `ortools-ref` (optional) | python + `ortools` 9.15.x | reference optimums for test-only quality checks |

Rules:

* Repo bind-mounted (never a named volume for sources); container runs with the host uid/gid so files
  written into `results/` and `figures/` are owned correctly.
* `--cpus` / `--memory` limits set per service so CI runs are comparable.
* Distinct build directories: `build-dev/` (container-mounted, incremental, ccache-backed) and
  `build-ci/` (never reused across CI runs).
* Cross-boundary exchange happens only through the file contracts of §4: `data/`, `reference/`, `results/`.
* Disk hygiene: `/var/lib/docker` is at ~87 % usage on this machine — keep to three images, pin digests,
  prune between milestone builds.

**Mount and volume policy (the project tree is bind-mounted; the container is only a toolchain).**
Verified host facts: uid/gid **1000:1000**, Ubuntu 24.04.5, Docker overlay2 storage, **cgroup v2**.

| Mount | Mode | Why |
|---|---|---|
| whole project tree → `/work` | bind, `rw` | sources and build outputs live on the host: IDE, grep, git and file browsing all work unchanged; the container never owns the code |
| `data/` → `/work/data` | bind, **`ro`** | golden/frozen data must not be writable by a test or a CLI run |
| `reference/` → `/work/reference` | bind, **`ro`** | same protection for the golden values behind gates V0–V2 (§15) |
| `/opt/vrp-deps` | **named volume** | FetchContent source/build cache: survives container restarts, keeps 9 MB of archives plus a few hundred MB of built Catch2/oneTBB out of the project tree |
| `/opt/ccache` | **named volume** | compiler cache across `cpp-ci` runs without polluting the repo |
| `results/`, `figures/` | bind, `rw` | artifacts cross the boundary as files (§4 contract) and are readable immediately on the host |

* Run containers as the host user (`user: "1000:1000"`), otherwise files written into `results/`,
  `figures/`, `build-dev/` end up root-owned on the host.
* Build directories stay on the bind mount (`/work/build-dev`, `/work/build-ci`). On this Linux host with
  overlay2 that is near-native speed; if the project is ever developed through Docker Desktop
  (macOS/Windows), move `build-*/` into an anonymous volume or use `:delegated`/`cached` mount options,
  because compile-heavy workloads suffer badly on the cross-OS file bridge.
* `cpp-ci` mounts the source **read-only** with the build directory in a named volume (or builds from a
  snapshot copy) so nightly benchmark and parity numbers always come from an immutable tree, while
  `cpp-dev` uses the writable mount for the edit–compile loop.
* One canonical container path (`/work`) in every service, so paths recorded in `run.json` are identical
  for dev and CI runs.
* cgroup v2 is confirmed on this host, which is what makes the pinned oneTBB ≥2022.3 CPU-quota detection
  meaningful; `threads` stay explicitly pinned in `config.json` regardless, and
  `observed_default_concurrency` is logged.
* Git runs on the host, not inside containers (the archive under `GA/` is not a git repository yet; if it
  becomes one, host-side git avoids ownership and config surprises).
* `.dockerignore` excludes `build-*/`, `exports/`, `figures/`, `_backup/` so build contexts stay small.

Compose sketch (concept level):

```yaml
services:
  cpp-dev:
    image: vrp-cpp-dev@sha256:<digest>
    user: "1000:1000"
    volumes:
      - ../:/work
      - ../data:/work/data:ro
      - ../reference:/work/reference:ro
      - vrp-deps:/opt/vrp-deps
      - vrp-ccache:/opt/ccache
    environment:
      CATCH2_ARCHIVE: /work/docker/deps/catch2-3.16.1.tar.gz
      CXXOPTS_ARCHIVE: /work/docker/deps/cxxopts-3.3.1.tar.gz
      TBB_ARCHIVE: /work/docker/deps/onetbb-2023.2.0.tar.gz
      CMAKE_BUILD_PARALLEL_LEVEL: "16"
    cap_add: [SYS_PTRACE]          # gdb
    cpus: "16"
    memory: 8g
  cpp-ci:
    image: vrp-cpp-ci@sha256:<digest>
    user: "1000:1000"
    volumes:
      - ../:/work:ro
      - ci-build:/work/build-ci
      - vrp-deps:/opt/vrp-deps
      - vrp-ccache:/opt/ccache
    cpus: "8"                      # fixed budget so nightly numbers are comparable
    memory: 8g
  octave-parity:
    image: gnuoctave/octave@sha256:<digest>
    user: "1000:1000"
    volumes:
      - ../:/work
      - ../exports/code:/work/legacy:ro
      - ../reference:/work/reference
volumes:
  vrp-deps: {}
  vrp-ccache: {}
  ci-build: {}
```

(The `cpp-ci` service deliberately runs with a fixed `cpus` budget; performance gates V8 are meaningless
if the CPU allowance drifts between runs.)

**oneTBB version constraint coming from the container:** Ubuntu 24.04's newest `libtbb-dev` is 2021.11.0
(verified candidate `2021.11.0-2ubuntu2`), and oneTBB only gained cgroup v1/v2 CPU-quota detection in
**2022.3.0**. Since containers are CPU-limited, a distro 2021.11 build could size `task_arena` from
affinity alone and oversubscribe. Therefore oneTBB is also supplied through `FetchContent` (§16.3), and
thread counts are always pinned in `config.json`.

### 16.3 FetchContent dependency policy

| Dependency | Pin | CMake target | Notes |
|---|---|---|---|
| Catch2 | **v3.16.1** (latest stable v3) | `Catch2::Catch2WithMain`, `Catch2::Catch2` | archive `https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz`, `sha256 d16bd1b8…d777d` (full digest in the sketch below); compiled static library (cold build adds ~1–2 min); examples/benchmarks disabled; `catch_discover_tests()` registers each `TEST_CASE` as a CTest test, which is what the per-phase gates in §15.2 report on |
| cxxopts | **v3.3.1** | `cxxopts::cxxopts` (INTERFACE, header-only) | archive `…/jarro2783/cxxopts/archive/refs/tags/v3.3.1.tar.gz`, `sha256 3bfc7054…e2072`; used only by `src/app/`; no other target may parse CLI arguments |
| oneTBB | **2023.2.0** | `tbb` (its own CMake) | archive `…/oneapi-src/oneTBB/archive/refs/tags/v2023.2.0.tar.gz`, `sha256 80cb62e6…a30c`; linked only by `vrp_parallel_tbb`, behind `VRP_ENABLE_TBB` (§5.3) |

Pin style: **release archive `URL` + `URL_HASH SHA256=…`** rather than `GIT_TAG` — byte-exact, verifiable
offline, and no git binary required in the image. Version and digest change together in one commit, and
`docker/deps-manifest.json` records name / version / sha256 for audit.

Offline and CI behaviour (per the CMake `FetchContent` documentation):

* **Fresh offline build with a local archive:** override the URL,
  e.g. `-DCATCH2_ARCHIVE=/opt/deps/Catch2-3.16.1.tar.gz`, and keep
  `FETCHCONTENT_FULLY_DISCONNECTED` **off** so the declared `URL_HASH` is still verified against the
  local file.
* **Already-populated build tree:** `FETCHCONTENT_FULLY_DISCONNECTED=ON` is acceptable only when pins are
  unchanged; make a missing `FETCHCONTENT_SOURCE_DIR_<NAME>` an explicit configure-time error (CMake 3.28
  does not enforce this by itself; the newer `CMP0170` behaviour does).
* `FETCHCONTENT_UPDATES_DISCONNECTED` is **not** an offline switch (it only limits git updates) — never use
  it as the offline mechanism.
* Cache: `set(FETCHCONTENT_BASE_DIR /opt/vrp-deps)` bind-mounted as a persistent volume, or baked into a
  `deps-warm` image stage, so reconfigures do not re-download or rebuild Catch2 and oneTBB.
* CI must run one clean configure **with networking disabled** to prove the offline path works.

Build-config sketch (this is configuration shape, not implementation):

```cmake
include(FetchContent)
set(FETCHCONTENT_BASE_DIR "/opt/vrp-deps" CACHE PATH "dependency source/build cache")

FetchContent_Declare(Catch2
  URL "${CATCH2_ARCHIVE}"
  URL_HASH SHA256=d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d)   # v3.16.1
FetchContent_Declare(cxxopts
  URL "${CXXOPTS_ARCHIVE}"
  URL_HASH SHA256=3bfc70542c521d4b55a46429d808178916a579b28d048bd8c727ee76c39e2072)   # v3.3.1
FetchContent_Declare(tbb
  URL "${TBB_ARCHIVE}"
  URL_HASH SHA256=80cb62e62defeee67ea1885a6f72d97ac81404f8fde9cded62fb51524808a30c)   # v2023.2.0
  EXCLUDE_FROM_ALL)

FetchContent_MakeAvailable(Catch2 cxxopts)
if(VRP_ENABLE_TBB)
  FetchContent_MakeAvailable(tbb)
endif()
```

with `CATCH2_ARCHIVE` / `CXXOPTS_ARCHIVE` / `TBB_ARCHIVE` cache variables defaulting to the upstream
release tarballs and overridable to local paths for offline builds. The three digests above were computed
from the release tarballs (1 228 880 / 161 557 / 8 043 540 bytes) and are the values to commit to
`docker/deps-manifest.json`.

State today: the three archives are already downloaded and verified in
`work/port-cpp/docker/deps/` with `work/port-cpp/docker/deps-manifest.json` recording version, licence,
byte count and sha256 — so an offline FetchContent configure can be tested from day one.

Test and CLI wiring:

* one test executable per domain (`vrp_tests_core`, `vrp_tests_vrp`, …) or a single `vrp_tests` binary —
  either way it links `Catch2::Catch2WithMain` plus only the libraries under test, and
  `include(Catch)` + `catch_discover_tests(vrp_tests)` publishes them to CTest.
* `vrp-cli` links `cxxopts::cxxopts` and the domain libraries; no test code links cxxopts.
* Sanitizer builds are configuration variants (`-DVRP_SANITIZE=thread|address`), run nightly in `cpp-ci`.

Licences: Catch2 Boost Software License 1.0, cxxopts MIT, oneTBB Apache-2.0 — all compatible with the
project; pinned versions and digests recorded in `work/port-cpp/docs/third-party.md`.

### 16.4 Development loop (concept commands)

```
docker compose build cpp-dev
docker compose run --rm cpp-dev cmake -B build-dev -G Ninja -DVRP_ENABLE_TBB=ON
docker compose run --rm cpp-dev cmake --build build-dev
docker compose run --rm cpp-dev ctest --test-dir build-dev --output-on-failure      # gates V0-V4 here
docker compose run --rm cpp-dev ./build-dev/app/vrp-cli run --data data/ --config config/parity.json
docker compose run --rm cpp-dev ./build-dev/app/vrp-cli --help                      # cxxopts usage
docker compose run --rm cpp-dev gdb ./build-dev/app/vrp-cli
docker compose run --rm octave-parity octave --no-gui --quiet scripts/parity_splitter.m
```

Nightly/release: `cpp-ci` with a clean `build-ci/`, sanitizers, the benchmark suite, the statistical
sweeps, and the parallel determinism matrix — all on the digest-pinned image.

### 16.5 What this changes in the plan

* Phase 2 (C++ core, §11) starts with `docker/` (compose + Dockerfile + deps manifest) already in place,
  so the first compiled line is compiled in the environment that will produce the measured numbers.
* Gate execution environments recorded in §15.2: V0–V4 in `cpp-dev`/`cpp-ci` per commit; V4 golden
  regeneration in `octave-parity`; V5–V7 nightly in `cpp-ci`; V8 in `cpp-ci` with the pinned oneTBB.
* `run.json` gains `container_image_digest`, `oneTBB_version`, `requested_threads`,
  `observed_default_concurrency` — required to interpret any performance or parity claim (§5.3, §15.2).
* §12 decisions 2 and 8 are effectively closed by this chapter (containerised build, pinned threads,
  FetchContent-supplied oneTBB); the remaining open items stay as written.

### 16.6 Dependency ledger (single place to audit everything third-party)

Mirrored in `work/port-cpp/docs/third-party.md`; nothing here is installed globally.

**C++ — via `FetchContent`, archive + sha256 (§16.3):**

| Library | Version | Licence | Role |
|---|---|---|---|
| Catch2 | 3.16.1 | Boost Software License 1.0 | unit tests, CTest integration |
| cxxopts | 3.3.1 | MIT | CLI parsing in `src/app/` only |
| oneTBB | 2023.2.0 | Apache-2.0 | optional parallel backend (`vrp_parallel_tbb`), phase 11 |

The algorithm core itself uses **only the C++17 standard library** — no Eigen, no Boost, no graph or
optimisation libraries. That is a deliberate constraint so the core stays portable and auditable.

**Build toolchain — installed inside the container images, pinned by image digest:** gcc 13, CMake ≥3.28,
Ninja, gdb, valgrind, ccache. (Host equivalents — g++ 13.3, CMake 3.28, Catch2 3.4.0, libtbb-dev 2021.11
— are present but deliberately unused, §16.1.)

**Python — host project venv `.venv`, pinned `requirements.txt`.** Versions verified working on this
machine today (Python 3.12.3) and therefore the starting pins:

| Package | Verified version | Used for |
|---|---|---|
| numpy | 1.26.4 | conversion, validation, numeric checks |
| scipy | 1.11.4 | `io.loadmat`, `sparse.csgraph.dijkstra` (matrix/tree rebuild) |
| Pillow | 10.2.0 | map overlays, crops, PNG output |
| matplotlib | 3.6.3 | convergence/tour/cost plots |
| opencv-python | 4.6.0 | optional image diagnostics |
| pytest | to pin at setup | pytest suites, cross-language parity harness |

Optional, deliberately **outside** the base requirements: pandas, pyproj/shapely/folium (georeferencing
path, §10), plotly, and `ortools` 9.15.x (reference solver, test-only). One decision to record: whether
to pin numpy 1.x (as verified today) or move to numpy 2.x and re-verify the `.mat`/CSV tooling.

**Containers/images (pin by digest once chosen):** `vrp-cpp-dev`, `vrp-cpp-ci`, `gnuoctave/octave` for the
V4 parity harness (its Octave major version must be fixed and recorded, because the archived code is
2009-era MATLAB), optional python + ortools reference image.

**Legacy assets are data, not dependencies:** the MATLAB files in `exports/code/` are executed only inside
the octave-parity container to produce golden values; they are never a build-time dependency of C++ or
Python.

**Dependency archives:** `docker/deps/*.tar.gz` exist locally for offline builds but are not committed —
`docker/deps-manifest.json` plus a fetch script reproduce and verify them by sha256 (§17.2).

---

## 17. Git workflow and repository policy

### 17.1 Current state (verified on this machine)

* Git is initialised at the workspace root `/home/chris/tmp/GA` on branch `main`, **no commits yet**.
* Intended remote: `https://github.com/civcode/genetic-algorithm-vehicle-route-optimization` — public,
  default branch `main`, created today, still empty.
* **The local repository has no remote configured yet** (`git remote -v` is empty) — first action.
* `gh` CLI is authenticated as `civcode` (scopes include `repo`, `workflow`).
* No `.gitignore` yet, while untracked content includes `data/` (202 MB legacy archive), `exports/`
  (66 MB of generated artifacts), `work/` (9.1 MB, mostly dependency tarballs) and **`.env`**.

### 17.2 Tracked-scope matrix — decided before the first commit

| Path | Commit? | Reason |
|---|---|---|
| `work/port-cpp/**` (concept doc, config, `docker/`, `scripts/`, later `cpp/`, `python/`) | **yes** | the project itself |
| `docs/**` (`SESSION_NOTES.md`, `MANIFEST.md`, `OPTIMIZATION_OBJECTIVE.md`, `REPORT.md`) | **yes** | analysis and provenance record |
| `work/port-cpp/data/`, `work/port-cpp/reference/` (small CSV/JSON + `checksums.txt`) | **yes** | frozen contracts and golden values behind gates V0–V2 |
| frozen legacy MATLAB bundle (the 4.8 MB `exports/code/` set) → `legacy/matlab/` | **yes** | it is the source of the V4 parity reference; commit with its checksums |
| `docker/deps/*.tar.gz` | **no** | re-fetchable; `deps-manifest.json` + `scripts/fetch-deps.sh` verify by sha256 |
| `data/` (202 MB archive), `_backup/` | **no** | too large; immutability via checksums instead |
| generated images (`exports/*.png`, `exports/ppt_final/`, `exports/pptx_midterm/`) | **no** (Git LFS only if one must be kept) | tens of MB of derived output |
| `results/`, `figures/` | **selectively** | commit the small `run.json` / `solution.csv` that back a published claim; regenerate the rest |
| `build-dev/`, `build-ci/`, `.venv/`, `__pycache__/`, `*.asv` | **no** | derived |
| `.env` | **never** | secrets |

Naming trap to avoid: the workspace root already contains a 202 MB `data/` (the legacy archive), while the
project's frozen instance data lives at `work/port-cpp/data/` — only the latter is tracked.

### 17.3 Branch model

Trunk-based with short-lived branches, because progress here is defined by validation gates, not by long
integration branches:

| Branch | Role | Rules |
|---|---|---|
| `main` | always releasable; the state behind every published number | protected, no force-push, PR-only, tagged at milestones |
| `feat/<scope>-<name>` | one feature/phase piece (`feat/vrp-splitter-dp`, `feat/ga-engine`, `feat/reference-pack`) | from `main`, rebased, short-lived, squash-merged |
| `fix/<name>` | defect fixes and gate regressions | must add the test that previously failed |
| `perf/<name>` | phase-11 parallel work (`perf/tbb-backend`, `perf/trip-parallelism`) | must carry before/after timings from `cpp-ci` |
| `parity/<name>` | golden-value regeneration (`parity/octave-splitter`) | changes land in `reference/` with updated `checksums.txt` |
| `chore/`, `docs/` | tooling, config, documentation | normal PRs |

Milestone tags mirror the plan (§11): `v0.0-concept`, `v0.1-frozen-data` (phases 1 + 1b, V0–V2 green),
`v0.2-graph-exact` (V1–V2 in C++), `v0.3-splitter-parity` (V4), `v0.4-sequential-core` (V3–V5),
`v0.5-toolchain-visuals`, `v0.6-benchmarks-statistics` (V6–V7), `v0.7-parallel-tbb` (V8). Annotated tags,
`CHANGELOG.md` records which gates each tag satisfies.

Pull-request rules that keep the validation story honest:

1. every PR states which gates (V0–V8) it satisfies; CI runs them in `cpp-ci`;
2. required checks: build, C++ unit tests, pytest, gates V0–V4; nightly workflow runs V5–V7;
3. changes to the splitting DP, GA operators, RNG keying, or distance rounding are **parity-sensitive** and
   must attach the §15.2 evidence before merge;
4. changes to `data/` or `reference/` update `checksums.txt` (and `deps-manifest.json` if pins move) in the
   same commit;
5. Conventional Commits (`feat:`, `fix:`, `test:`, `perf:`, `build:`, `docs:`, `chore:`), imperative, with
   the affected gate/section in the body — e.g. `test(vrp): golden split boundaries for 20 fixed chromosomes (V4)`.

Traceability rule tying git to the gates: a measurement artifact (`results/run.json`, with
`container_image_digest`, oneTBB version, `requested_threads`, `observed_default_concurrency`) is committed
in the same commit that produced it, and the milestone tag names the commit a published number belongs to.

### 17.4 First git actions (before any C++ line exists)

1. `git remote add origin https://github.com/civcode/genetic-algorithm-vehicle-route-optimization.git`
2. write `.gitignore` per §17.2 — at minimum `data/`, `exports/`, `build-*/`, `.venv/`, `__pycache__/`,
   `*.asv`, `.env`, `work/port-cpp/docker/deps/*.tar.gz` — and review with `git add -n .` before committing;
3. add `LICENSE` (MIT recommended for the new code; third-party licences already recorded in §16.6 →
   `work/port-cpp/docs/third-party.md`), `README.md`, `CHANGELOG.md`, `CONTRIBUTING.md` (branch model + gate rules);
4. initial commit of the documentation set; tag `v0.0-concept`;
5. commit the frozen `reference/` pack and `legacy/matlab/` after phases 1 + 1b → tag `v0.1-frozen-data`;
6. optional CI in GitHub Actions running `docker compose run --rm cpp-ci …` with pinned image digests and a
   cache for `/opt/vrp-deps` (the `gh` token already has `workflow` scope).

### 17.5 Open git decisions

1. Scope: keep the whole `GA/` workspace as the repository with `data/` ignored (recommended — one provenance
   record) or make `work/port-cpp/` its own repository and keep the archive out of git entirely.
2. Licence for the new code (MIT recommended).
3. Git LFS only if presentation images or dependency archives must be versioned — decided at the first
   commit, never retrofitted.
4. Merge style: squash for features, merge commits for long phases.
5. Nightly V5–V7 runs in GitHub Actions, or local Docker jobs whose results are committed.
