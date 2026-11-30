# Changelog

All notable changes to this project are documented here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
release tags `v0.x-<milestone>` as defined in §17.3 of `work/port-to-cpp-concept.md`.

## [Unreleased]

### Added (independent reference solver, test-only)
- `tools/ortools_reference.py` + `scripts/ortools-ref.sh` + a profile-gated `ortools` compose service
  (`docker/Dockerfile.ortools`, `python:3.12-slim`, `ortools==9.14.6206`). Google OR-Tools' routing model runs
  against the frozen distance matrices to put an independently computed cost under the port's answers. It is
  outside the `vrptools` package, is never imported by the port, and feeds no gate.
- `results/ortools-reference.json` (120 s guided-local-search bound per instance, unrounded metric):
  A-n32-k5 787.0819 - exactly the archive's stored optimum, which validates the frozen instance data and the
  cost convention; B-n39-k5 553.1565, which is *below* the archive's stored 553.2674 and confirms the archive's
  table holds upper bounds rather than proven optima; M-n200-k17 1329.22.
- Against the port's `benchmark_pop40` best of 30 seeds: equal on A-n32-k5 and B-n39-k5, port better on
  A-n80-k10 (−1.34 %) and F-n135-k7 (−3.08 %), OR-Tools better on A-n45-k6 (+0.32 %) and M-n200-k17 (+2.68 %).
- **711 finding:** OR-Tools reaches 42 499 px with seven vehicles, 2.8 % below the legacy's published
  43 712 px. The published term-project solution is a strong GA result, not an optimum, and the port's
  authoritative 44 229 px sits 4.1 % above a modern solver on the same frozen map data. Gate V7 is unchanged -
  it measures parity with the published band, not distance from an optimum - and the gap is now documented
  rather than assumed away.

### Added (M9 units, calibration, time model, export and benchmark metric, `v0.9-units-and-geo`)
- `vrptools calibrate` → `reference/calibration.json`: the adopted 470.12 px/km anchor (67.2 km = 31 592 px,
  the only px/km pair in the archive), the archived `k1`/`k2` operating-time model, and an independent
  confirmation of it. Regressing the deck's seven trip hours on its seven trip lengths gives 0.4775 h/km with
  R² 0.9972 and intercept 0.268 h, so slope/k1 = 477.5 px/km (1.6 % from the anchor) and intercept/k2 = 26.8
  stops per trip against 26.9 published. Gate V7's band is now derived from the deck's five reported 711 runs
  (92.88–95.985 km → 43 665–45 124 px) rather than a chosen margin, and `compare`/`gate-status` read it from
  the artifact.
- `vrptools export <run> --format geojson|kml` (`python/vrptools/geoexport.py`): route geometry along the road
  skeleton, in the map's own pixel CRS unless `reference/geo_calibration.json` supplies anchors. Two anchors
  determine a similarity transform exactly, more are least-squares fitted with residuals reported, and a
  calibrated export emits WGS84 plus a KML GroundOverlay of the legacy study map. The archive contains no
  georeferencing, so nothing is invented: the placeholder calibration says `calibrated: false`.
- `vrptools bench-metrics` → `reference/benchmark_metric.json`: re-scores stored benchmark solutions on the
  CVRPLIB `EUC_2D` metric (`floor(d + 0.5)` per edge) against current best-known costs (784, 944, 1763, 549,
  1162, 1275) and records that the archive's own optimum table (787, 944, 1766, 553, 1170, 1373) is historical
  AUGER-era bounds. Gates V5/V6 stay parity gates against the archive's numbers; modern gaps are information.
  This resolves an apparent "0.6 % below the optimum" on M-n200-k17, which came from comparing an unrounded
  cost with a rounded historical bound.
- `benchmark_pop40.json` (population 40): 30-seed sweeps put 6/6 AUGER instances in band at the best run, and
  the intra-generation parallel ceiling rises to 6.81× at 16 threads - the plateau tracks population size, not
  thread count.
- Gate V5 is now **pass** (6/6 with population 40); V6 remains partial with M-n200-k17's mean +1.77 % against
  its +0.85 % archived band. `gate-status` says explicitly that V5/V6 are parity gates and reports the slowest
  and best intra-generation speed-ups instead of one number.
- 9 new pytest cases (calibration, geoexport, benchmetrics): 41 Python tests, C++ unchanged, `ci.sh --tbb` green.

### Added (M8 follow-up: concurrent seed sweeps)
- `vrp-cli sweep` runs one configuration over a seed range (`--seeds`, `--parallel-seeds`) and writes one
  artifact bundle per seed plus a `sweep.json` summary. `vrp::run_sweep` parallelises *between* seeds and
  keeps every pipeline sequential inside, which is why a swept seed is bit-identical to that seed run alone.
- `vrptools sweep --parallel-seeds K` uses that single-container path; `vrptools seed-bench` produces the
  gate V8 matrix for this axis (`results/parallel-seeds-*-bench.json`), comparing every seed's cost signature
  across worker counts.
- Measured seed scaling on M-n200-k17 (`benchmark.json`, 8 seeds): 50 184 ms → 25 215 ms (2 workers) →
  13 026 ms (4) → 6 615 ms (8, 7.59×) → 6 628 ms (16). 16 workers cannot beat 8 seeds, and every worker
  count gives identical costs, trips and evaluation counts.
- Gate V5/V6 evidence moved from 10 seeds to 30 seeds on all six AUGER instances, for both the archived
  benchmark budgets and `benchmark_large`. Now in band: 5/6 at best run and 5/6 at mean run with
  `benchmark_large`; 5/6 best and 3/6 mean with the archived budgets. `M-n200-k17` stays the documented
  deviation: best +1.00 % (was +1.32 %) against the 0.85 % band, whose width comes from the archived
  run-set variance of 0.0.
- `vrptools gate-status` now reports the seed count it actually scored, lists the seed-axis matrix under
  gate V8, and separates the intra-generation plateau from seed-level scaling.
- Tests: 3 Catch2 cases tagged `[sweep]` (277 assertions, swept-vs-standalone equality in both builds) and
  3 new `vrptools` cases for command construction, summary assembly and the missing-bundle failure. CI green
  with `scripts/ci.sh --no-tbb` and `--tbb`; 65 C++ cases, 28 Python tests.

### Added (M8 parallel backend, `v0.8-parallel-tbb`)
- oneTBB 2023.2.0 through `FetchContent` is now a real build variant (`cmake -DVRP_ENABLE_TBB=ON`,
  `scripts/ci.sh --tbb`): `vrp_parallel_tbb` became a static library that compiles the backend translation
  unit, and `TBB_WITH_HWLOC`/`TCM_BUILD`/`TCM_TEST` are pinned off so the pinned image needs no HWLOC.
- The GA generation loop runs in two phases: `parallel_for` over crossover pairs (each pair's crossover plus
  its two fitness evaluations from that pair's own keyed stream), then a sequential pass applying the archived
  replacement rules in pair order; the same split for mutation per individual. `evaluations` is a relaxed
  atomic because the count is fixed by the algorithm.
- `set_thread_budget()` (oneTBB `global_control`) makes `vrp-cli --threads` effective, and `run.json` records
  `backend`, `threads_requested` and `threads_observed`.
- `vrptools parallel-bench` (`python/vrptools/parallelbench.py`) produces the gate V8 matrix: one run per
  backend and thread budget, compared exactly (tour cost, total, trips, per-trip lengths, evaluation count),
  plus the speed-up. Gate V8 in `reference/gate-status.json` is generated from those bundles.
- Four Catch2 cases for the seam (`tests/test_parallel_backend.cpp`): range coverage, `reduce_sum` agreement,
  `set_thread_budget` reporting, and bit-identical GA runs at 1/2/4/8 threads including the local-search
  phase. 65 cases pass in the TBB-enabled CI build.
- CMake project version 0.8.0.

### Measured (M8)
- Gate V8 passes: sequential and tbb produce identical results at 1/2/4/8/16 threads in three matrices —
  711 `parity_code` (60 745 ms → 12 698 ms at 8 threads), 711 `parity_full` (309 198 ms → 67 056 ms),
  M-n200-k17 `benchmark` (15 064 ms → 3 134 ms).
- Scaling plateaus at ~4.8× at 8 threads and is marginally worse at 16, because population 20 exposes only
  ~20 independent evaluations per generation while selection, replacement, elitism and ticket decisions stay
  sequential by design. V8 acceptance is therefore stated against the measured plateau (≥3×).

### Decided (7-Eleven parity reference, accepted 2026-11-30)
- `cpp/config/parity_full.json` (archived settings, budgets 250000 / 400000 / 5000) is now the authoritative
  7-Eleven parity reference: tour 31 263 px against the published 31 592 px (−1.0 %), total 44 229 px =
  94.08 km against the published 92.98 km (+1.2 %), 7 trips, inside the 43 700–45 200 px band. Gate V7 is
  therefore **pass**, and `reference/config_legacy.json` replaces `decision_required` with
  `parity_reference_decision` (generated by `vrptools freeze`).
- New measurements behind that decision: `parity_code` (archived budgets 1000 / 100000 / 1000) gives 46 479 px
  (+6.3 %) and a tour 21 % above the published one; `parity_code_big` (archived settings, stage 2 raised to
  400000 generations) gives 44 346 px. Raising only the budget closes the gap, so the archived settings and the
  published result were never in conflict — the archived driver's written budgets are too small to have
  produced the published numbers.
- `results/reference-parity_full-20090614/` is tracked as the evidence bundle.

### Added (M7 quality and parity, `v0.7-quality-and-parity`)
- `vrptools gate-status` and `python/vrptools/gatestatus.py`: regenerate `reference/gate-status.json`
  (gates V0–V8 with the benchmark rows and the 7-Eleven candidates) from the stored artifacts instead of
  transcribing them; `README.md` now carries the same table.
- Benchmark configurations that separate fidelity from quality: `benchmark.json` mirrors the archived
  benchmark driver (`xMain_tests_benchmark2.m`: 50 / 10 000 / 1 000 generations, stage-1 2-opt every
  generation with 15 nearest neighbours because `p.two_opt_search = 1` at line 27 selects that branch),
  `benchmark_tuned.json` (3 000 / 30 000 / 5 000), `benchmark_large.json` (3 000 / 120 000 / 10 000) and
  `benchmark_xlarge.json` (5 000 / 250 000 / 20 000 at population 30) are our budgets.
- `reference/config_legacy.json` now also records `from_archived_benchmark_driver`, the parameter set used
  for the AUGER benchmark runs in the archived project.
- `vrptools compare` scores a sweep directory (`summary.json`) as well as a single run and writes
  `sweep_compare.json`; `vrptools sweep` labels its output with the instance.
- Two pytest cases for the acceptance band and the gate table (21 Python cases total).
- 10-seed sweeps for the six AUGER instances are stored under `results/benchmark*-<instance>-sweep/`.

### Found (M7)
- The acceptance band has to convert the archived run-set variance from cost units to a percentage of the
  optimum before adding it to the archived relative error (`vrptools.compare.acceptance_band`); adding the
  raw variance gave bands around 11 % too wide on A-n80-k10 and made gates meaningless.
- Sweep run directories named `<config>-<seed>` collide across instances: sweeping six instances overwrote
  its own runs and two different configurations appeared to produce identical results. Directory names now
  include the instance (`<config>-<instance>-<seed>/`).
- 2-opt in stage 2 makes the VRP stage worse: it optimises the cyclic tour length while selection uses the
  split cost. All benchmark configurations keep stage-2 2-opt disabled.
- M-n200-k17 stays outside its band (+0.85 %, because the archived figure is a single run with variance
  0.0): best of ten seeds is +3.44 % at the archived budgets, +2.47 % at 30 000 generations, +1.32 % at
  120 000 and +1.97 % at 250 000 with population 30. Recorded as a measured deviation.
- A-n80-k10 passes V5 with every configuration but its mean only comes inside the 3.75 % band with
  `benchmark_large` (+3.61 % against +4.77 % at the archived budgets).
- Gate V7: 7 trips in all configurations; totals 46 479 px (`parity_code`), 46 003 px
  (`parity_code_trip2opt`) and 44 558 px (`parity_deck`, inside the 43 700–45 200 px band). The archived
  code budgets are 1.5–2.5× smaller than the deck budgets, so the published 92.98 km is reproduced only by
  the deck configuration.

### Added
- M6 Python toolchain outputs (`v0.6-toolchain-visuals`): `vrptools run` and `vrptools sweep` drive
  `vrp-cli` inside the `cpp-dev` container and collect runs under `work/port-cpp/results/<name>/`;
  `vrptools compare` scores a run against `reference/published_results.json` (gates V5 and V7, including
  the 43 700–45 200 px band for the 7-Eleven total and the sorted trip-length distribution), `vrptools plot`
  writes convergence (best/mean/worst per generation, log scale) and per-trip distance/load/operating-time
  charts, `vrptools map` draws the routes on the legacy 2547×3520 map with one colour per truck, a depot
  marker, store numbers and an optional depot crop — routes follow the road skeleton (weights recomputed
  as `hypot(dRow, dCol)`) instead of straight lines — and `vrptools report` writes the Markdown summary
  beside `run.json`. `vrptools.runner.summarise` computes the sweep statistics gate V6 consumes.
- Committed reference run bundles `work/port-cpp/results/reference-parity_code-20090614/` and
  `results/reference-smoke-7/` (run.json, solution.json, solution.csv, compare.json, report.md); figure
  PNGs stay ignored.
- Nine pytest cases for the toolchain (19 total): artifact consistency across `run.json`,
  `solution.json` and `solution.csv`, comparison arithmetic against the published numbers, report
  contents, figure generation, and a cross-check that the drawn route geometry reproduces the frozen
  distance matrix within the stored rounding.

### Found
- Road-skeleton ids are 1-based with id 0 unused, so node tables must be indexed by id rather than by row
  order; `vrptools map` now builds a `(max_id+1) × 2` coordinate array like the C++ `RoadGraph`.
- Costs in `run.json` are exact integers because the frozen `distance_matrix.csv` carries the legacy
  integer-rounded matrix. The graph-rebuilt distances are fractional and are used for parity checks
  (`verify-graph`), not for the GA cost function — the stored matrix is the authoritative cost contract.
- `vrptools run` initially passed a relative CMake source directory, which resolved to `/work/cpp/cpp`
  inside the container.


### Added
- M5 GA engine and sequential three-stage pipeline (`v0.5-sequential-pipeline`): `vrp_genetic`
  (flat-row `Population`, keyed RNG `StreamKey{run_seed, stage, generation, index, op}`, roulette on the
  inverse cost fraction, two-cut segment-exchange crossover, swap and inversion mutation, ticket-rate
  acceptance, the archived `bufChrom` elitism step, double-buffered generations, opt-in adaptive
  schedule), `vrp_graph` 2-opt with nearest-neighbour index lists plus split tour-cost helpers
  (`cyclic_tour_length_px` / `path_length_px`), `vrp_pipeline::run_pipeline` for stages TSP → VRP-split →
  per-trip optimisation with per-stage reports, `vrp_io` (dependency-free JSON reader/writer, FIPS 180-4
  SHA-256, run-configuration loader, `run.json` / `solution.json` / `solution.csv` writers carrying
  config and data digests), `vrp-cli` commands `run`, `tsp`, `vrp`, `trips`, `check` with
  `--config/--instance/--seed/--generations/--backend/--threads/--out/--init/--two-opt/--verbose`, the run
  configurations `parity_code`, `parity_code_two_opt`, `parity_deck`, `benchmark`, `smoke` in
  `work/port-cpp/cpp/config/`, and 30 new Catch2 cases (61 total, release `-Werror` and ASan).
- `reference/config_legacy.json` now records the per-stage archived settings with source line numbers,
  extracted by `vrptools freeze` from the driver's own section comments (`vrptools` M5 update).

### Found
- The archived GA's elitism (`p.chrom(idxWorst(1)) = bufChrom`) is load-bearing: without it a faithful
  port of the same operators decays (population mean 39.9 kpx → 109 kpx by generation 101), and the
  convergence tests now assert that `min(objVal)` never increases.
- `vrptools` extraction picked up stage 3 only after the `pL.` assignment prefix was handled; stage 3
  never re-assigns `p.population` and inherits 20 from the stage-2 block.
- Chromosome genes must be store ids, not list positions: the first implementation double-mapped them,
  which injected the depot into tours and dropped the last store.
- The archive's `two_opt_search.m` is a bounded swap (only neighbours closer than the examined edge, one
  reversed pass when a pass finds nothing), not a general 2-opt; `p.two_opt_search = 0` means it is
  inactive in the parity configuration.
- The hand-written SHA-256 needed correction: round constants `0x81c2c92e`, `0x682e6ff3`, `0x748f82ee`
  and σ1's `SHR(10)`, verified against OpenSSL `crypto/sha/sha256.c` and `sha256sum` test vectors.
- First full-archived-budget run of the port (seed 20261130, 180 s, 1 637 397 evaluations): 7 trips,
  total 46 378 px, TSP 35 982 px — 6 % and 14 % above the published 43.7 kpx / 31 592 px results, which
  is gate V7 tuning work for M7.


### Added
- M4 splitting parity (`v0.4-splitter-parity`): `vrp_vrp` splitting DP mirroring `splittingAlgorithm.m`
  and `splittingAlgorithmExtended.m` (incremental telescoping tour cost, legacy strict `<` tie-breaking,
  `1e100` infeasibility sentinel), route extraction matching `extractVRP_Solution.m` without its trailing
  junk trip, `compare_split_with_golden` in `vrp_pipeline`, `vrp-cli verify-split`, `vrptools benchmarks`
  (plain-text benchmark contracts in `data/benchmarks/`), the Octave golden harness
  `octave/golden_split.m` + `scripts/golden-split.sh`, and `reference/split_golden.csv` (
  249 rows) plus `reference/split_golden_instances.csv`.

### Found
- `splittingAlgorithmExtended.m` only tests `cost * k1 < T`; the documented per-stop `k2` term is absent
  from the constraint even though `extractVRP_Solution.m` uses it for reporting tour durations.
- The extended splitter reports its `1e100` sentinel whenever no admissible segment can cover a store
  (a D/T limit that is tighter than the cheapest out-and-back tour of the farthest store), instead of
  returning a partial solution. This explains the archived drivers setting `D = 9000`, `T = 8`.
- `extractVRP_Solution.m` allocates `trip{1..n}` and then writes `trip{tours+1}`, relying on MATLAB's
  implicit cell growth; Octave raises "out of bound", so that cross-check is skipped for 2 golden rows.
- Relative paths in `compose.yaml` resolve against the directory containing the compose file: the legacy
  mount had to become `../../../legacy/matlab` (Docker had silently created empty `work/legacy/matlab`
  and `work/port-cpp/legacy` mount points, since removed).

### Added
- M3 C++ core and graph (`v0.3-core-and-graph`): `core` unit types and limits (`Pixel`, `Demand`,
  `Capacity`, `CostLimits`, `TimeModel`, `kDepotId`, `VrpInstance`), `graph` road-skeleton loading with
  CSR plus binary-heap Dijkstra and predecessor tables, store-to-store matrix rebuild, path
  reconstruction, `cyclic_tour_length_px` mirroring `getTruckPathLength.m` (gate V3), `pipeline/parity`
  report, strict CSV loaders for `road_nodes`, `road_edges`, `store_to_node` and the `optPathData`
  reference, and `vrp-cli verify-graph` (gates V1+V2 in C++, non-zero exit on failure).

### Found
- Edge weights must be recomputed from coordinates: the 6-decimal `road_edges.csv` text deviates from
  `hypot(dRow, dCol)` by up to 5.0e-7 px, which stays inside the V1 tolerance only because the graph is
  rebuilt from `road_nodes.csv`.
- Running Dijkstra once per store leaves a matrix that is asymmetric in the last ulps (12472 pairs,
  worst delta < 1e-9 px). The port keeps it raw and asserts the magnitude instead of symmetrising.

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
- **V1 in C++** (`vrp-cli verify-graph`): tree max difference 0.000000 px vs `optPathData`, 100 %
  predecessor agreement, 39 unreachable nodes matched, source node 2437.
- **V2 in C++**: rebuilt store matrix max 0.500 px, mean 0.249 px, 100 % within 1 px; depot→store 1
  = 2964.728887 px. **V3**: depot-closed tour cost verified against `getTruckPathLength.m` semantics.
- **M3 build**: 25 Catch2 cases pass in `cpp-ci` release with `-Werror` and under AddressSanitizer.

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
