# 7‑Eleven VRP / Genetic Algorithm project — investigation report

**Date:** 2026‑11‑29  
**Investigated mount:** `/mnt/mycloud` (read‑only; nothing in the mount was modified)  
**Deliverables:** this report + `/home/chris/tmp/GA/data/` (240 files, 202 MB, source paths preserved)

---

## 1. Result in one line

The missing capacity‑constrained multi‑vehicle GA implementation **exists** on the drive. It was never stored with the rest of the Heuristic‑Methods project, but under the **3rd‑semester GA folder**:

```
/mnt/mycloud/Documents/NTUST/3. Semester NTUST/xGA Matlab/
├── matlab2/      133 files total in this tree → 9.1 MB (newest edits 2009‑07‑07)
├── matlab3/      4.2 MB (2009‑06‑14, contains the extended splitting algorithm)
├── matlab2.rar   3.6 MB
└── matlab3.rar   1.7 MB
```

`matlab3/` is the complete 7‑Eleven solver; `matlab2/` is a slightly later snapshot with benchmark‑tuning extras. The union of the two is the final implementation.

---

## 2. Why it had been missed

| Assumption from the earlier inventory | Reality |
|---|---|
| Project code lives in `2. Semester NTUST/xHeuristic Methods/Final Project/matlab/` | That folder only contains **map/street‑graph construction** (`main_buildGraph.m`, `getShortestPath.m`, `getShortestPathMatrix.m`, image processing) |
| "Separate GA code … not confirmed to solve the VRP" | Correct — `homework/hw 4/matlab/ga_solver.m`, `main_ga.m`, `main_ga_variable_length.m` implement a binary‑coded GA for **Schaffer's function** (examined in full; no VRP logic) |
| Vehicle demands / capacities may be inside `big_map_data*.mat`, `final_data*.mat` | They are **not**. Those files hold only graph data (`storeCoord` 189×2, `skelNodeCoord` 1206×2, `nodeCoordList` 2852×2, `connNodesMatrix`, `shortestPathMatrix` 189×189, `roadSkeleton`). VRP data is in `xGA Matlab/matlab3/x711_VRP_data.mat` |

### Search coverage performed

* All three extracted copies of `xHeuristic Methods` (`usb/usb_consolidated/EigeneDateien`, `Documents/JKU/xMechatronik_Semester/Taiwan`, `_backup/dell_latitude_Rhea-ubuntu-22/Documents/Genetic-Algorithm`) compared file‑by‑file → identical except lock files.
* `Documents/JKU/xMechatronik_Semester/Taiwan/2. Semester NTUST.rar` fully listed, incl. nested `matlab.rar` and `selection.rar` → only map/image code, no VRP solver.
* Full‑text search of 14 862 `.m` files for `capacit|vehicle|depot|chromosom|crossover|VRP|subtour|numVehicles|demand|shortestPathMatrix|…`.
* Content listing of **all 3 633 archives** (`.zip/.rar/.7z/.tar*`) on the mount → the only VRP/GA project archives are `matlab2.rar` and `matlab3.rar`; everything else was unrelated (GTSAM/SLAM, Udacity, ARDrone, etc.).
* Master file inventories `xFileLists/mycloud-file-list.txt` and `xFileLists/file-list.txt` mined for `Heuristic Methods` and `Repair Shodan 2009` copies → same code set as the extracted copies.
* Disk‑image archives (`macrium/*.mrimg`) were **not** searched, per instruction.

---

## 3. Implementation inventory

`data/Documents/NTUST/3. Semester NTUST/xGA Matlab/` (sizes from source; dates 2009)

| File | Size | Role |
|---|---|---|
| `matlab3/ga_solver_vrp_V2.m` | 33 474 B | **Capacity‑constrained multi‑vehicle GA** (identical copy in `matlab2/`) |
| `matlab3/ga_solver_V5.m` | 31 209 B | TSP‑stage GA; optional integrated 2‑opt (`p.two_opt_search`, applied every `p.period_two_opt` generations) |
| `matlab3/splittingAlgorithm.m` | 2 339 B | Prins (2003) optimal split — capacity constraint only |
| `matlab3/splittingAlgorithmExtended.m` | 3 738 B | Split extended with **truck cruising range `D`** and **operating time `T`** |
| `matlab3/extractVRP_Solution.m` | 805 B | Recovers trips from the split predecessor vector `P`; computes trip distance and duration |
| `matlab3/xMain_tests_711.m` | 13 705 B | **7‑Eleven driver** (graph load, TSP stage, VRP stage, trip‑optimisation stage, plots) |
| `matlab3/xMain_tests_benchmark2.m`, `matlab2/xMain_tests_benchmark2.m` (2009‑07‑05) | 11 392 / 11 493 B | Benchmark driver (Augerat/Christofides instances) |
| `matlab3/generateVRP_711_data.m` | 2 075 B | Builds the 7‑Eleven VRP instance |
| `matlab3/two_opt_search.m` | 2 475 B | 2‑opt improvement over a tour (uses `shortestPathMatrix`) |
| `matlab3/constructShortestPathV2.m`, `matlab3/getTruckPathLength.m`, `matlab2/getPathLength.m`, `matlab2/mappingLin2Sub.m` | ≤ 840 B | Path reconstruction / length helpers |
| `matlab3/plotResultsGA.m`, `plotVRP_Routes_711.m`, `plotVRP_Routes_711_colour.m`, `plotTruckPathLOSBenchmarkRoutes_711.m`, `plotTSP_LOS_711.m` | 3.2 – 11.7 kB | Convergence and route plots (LOS = level‑of‑service road colouring) |
| `matlab3/final_data_edit.mat` | 159 kB | Edited street graph actually consumed by the solver |
| `matlab3/x711_VRP_data.mat` | 1 242 B | The 7‑Eleven VRP instance (see §6) |
| `matlab{2,3}/benchmark/` | — | `A-n32-k5`, `A-n45-k6`, `A-n80-k10`, `B-n39-k5`, `F-n135-k7`, `M-n200-k17` in `.vrp` + `.mat` + `.opt` form |
| `matlab2/data.txt` (167 kB), `storeCoord.txt`, `storeCoord32.txt`, `data10-1/2.txt`, `nodeCoordList.mat` | — | Intermediate graph/store dumps |
| `xGA Matlab/matlab2/images/*.bmp`, `images/two_opt/*.bmp`, `data/final_edit_map_area.jpg` | — | Saved result figures (route maps) |

`.asv` MATLAB autosave siblings are present for most files (useful: they preserve intermediate revisions).

---

## 4. How the solver works (from the source, cross‑checked with the final presentation)

Three‑stage pipeline, exactly as on slide 22 of the final presentation:

1. **Stage 1 – TSP:** `ga_solver_V5(p)` over all 189 nodes gives a good visiting sequence (`p.populationInitMode = 'NearestNeighbour'`). This tour is the starting chromosome for the VRP stage.
2. **Stage 2 – VRP:** `ga_solver_vrp_V2(p, param, benchmarkData, …)` — chromosome is a **single permutation of customers with no trip delimiters**; fitness = cost of the *optimal split* of that permutation. Vehicle count is therefore **not** an explicit gene: it emerges from the split (`noOfTrucks = length(routesSolution)`).
3. **Stage 3 – trip optimisation:** a short GA (`ga_solver_V5(pL)` with `pL.periodAlt = pL.generations/10`) / 2‑opt pass that shortens each individual trip; final solution extracted with `extractVRP_Solution`.

### Encoding and operators (`ga_solver_vrp_V2.m`)

* **Delimiter‑free chromosome** (the presentation explicitly rejects delimiters like `[1 4 – 3 7 5 – 2 7]`).
* **Fitness:** dynamic‑programming split (Prins 2003): shortest‑path DAG over the sequence, where an arc `i→j` is allowed only while the running trip respects all constraints; `cumCost = V(n+1)` is the GA objective.
* **Crossover:** order crossover (OX), applied to a random subset selected with `p.crossoverRate`.
* **Mutation:** independent **swap** (`p.mutationProbSwap`, `p.mutationSwap=1`) and **inversion** (`p.mutationProbInversion`, `p.mutationInversion=1`) operators.
* **Replacement / selection:** parent–child competition with a **"free ticket" probability** — a child replaces its parent if `objChild < min(objParent1,objParent2)` **or** `rand <= p.ticketRate` (`p.ticketRateInit`, `p.ticketRateHigh`); this is the "Free Ticket Rate" listed in the header comment.
* **Two‑opt hook:** `ga_solver_V5` can run `two_opt_search` every `p.period_two_opt` generations on the best tour (`p.neighboursToCheck` neighbour list).

### Constraint handling — `splittingAlgorithmExtended.m`

```matlab
while j<=n+1 & loadVal<W & cost < D & (cost*k1) < T
    ...
    if loadVal <= W & cost <= D & (cost*k1) < T
        if V(i-1) + cost < V(j), V(j) = V(i-1)+cost; P(j) = i-1; end
```

* `W` = truck capacity, `D` = maximum truck distance, `T` = maximum operating time.
* Trip cost is updated incrementally in O(1) per extension: `cost = cost − d(depot,prev) + d(prev,cur) + d(depot,cur)`.
* Documented operating‑time model: `t_operation = cost*k1 + n_tour*k2` (`k1` time per distance, `k2` time per store).
* **Important detail:** inside the split loop only `cost*k1 < T` is enforced (the `n_tour` term is commented out in the loop), whereas the *reported* durations use both terms: `tourDuration(i) = tourDistances(i)*k1 + length(routesSolution{i})*k2` in `extractVRP_Solution.m`. So the constraint is applied on distance‑time only, while the presentation's table reports the full time model.

---

## 5. Experiment parameters recovered

### 5.1 From the code (`matlab3/xMain_tests_711.m`)

| Parameter | TSP stage | VRP stage | Trip‑opt stage |
|---|---|---|---|
| Generations | `noOfGenerationsTSP = 1000` | `noOfGenerationsVRP = 100000` | `noOfGenerationsOPT = 1000` |
| Population | 20 (alt. block: 10) | 20 | 20 |
| Crossover rate | 0.5 (alt. block: 0.8) | 0.6 | 0.5 |
| Swap mutation prob. | 0.0005 (alt. 0.008) | 0.001 | — |
| Inversion mutation prob. | 0.07 (alt. 0.05) | 0.08 | — |
| Mutation switches | swap 1 / inversion 1 | swap 1 / inversion 1 | — |
| Ticket rate | `ticketRateInit = 0.2` (2‑opt variant: 0.6) | 0.1 | 0.2 |
| Init mode | `NearestNeighbour` | from TSP solution | `RandomPermutation` |
| 2‑opt | `p.two_opt_search = 0` (1 = enabled) | 0 | `periodAlt = generations/10` |
| Constraints | `D = 9000` px, `T = 8` h, `k1 = 0.001`, `k2 = 0.01`, `W = capacity` | | |

Note: `D = 9000` is deliberately loose ("`<9000` will have effect"), i.e. in the saved configuration the **range constraint is effectively inactive**, and time is limited by `cost*0.001 < 8 h`.

### 5.2 From the final presentation (slide 26) — the configuration used for the reported 7‑Eleven run

> No of Generations: **250k – 200k – 5k**  
> Population Size: **20 – 20 – 20**  
> Crossover Rate: **0.5 – 0.6 – 0.5**  
> Swap Mutation prob.: **0.0005 – 0.001 – 0.0005**  
> Inversion Mutation prob.: **0.07 – 0.08 – 0.07**

These match the code exactly **except the generation counts** (code snapshot: 1 000 / 100 000 / 1 000). The saved source is therefore a shorter/debug configuration, not the exact one used for the published numbers.

---

## 6. Experiment inputs (previously "unverified") — now verified

### 6.1 7‑Eleven instance (`matlab3/x711_VRP_data.mat`)

| Field | Value |
|---|---|
| `name` | `7-Eleven VRP` |
| `dimension` | **189** (188 stores + depot at index 1) |
| `capacity` | **500** |
| `noOfTrucks` | **7** |
| `demandData` | depot 0; stores 1…41; **sum = 3200** |
| actual tightness | 3200 / (7 × 500) = **0.914** (target was 0.9) |
| `storeCoord` | pixel coordinates, x 416–2178, y 253–3334 |
| `routesSolution`, `optimalCost` | **empty** — no VRP optimum known for this instance |

Construction logic (`generateVRP_711_data.m`):

```matlab
truckCapacity = 500; noOfTrucks = 7; tightness = 0.9; noOfStores = 188;
% demands are sampled from the M-n200-k17 benchmark demand vector
idx = ceil(rand*200);  demandVector(i) = benchmarkData.demandData(idx);
demandVector = [0, demandVector];          % depot convention: position 1
x711_VRP.storeCoord = [storeCoord(end,:); storeCoord(1:end-1,:)];
```

So **store demands are synthetic** (drawn from the `M-n200-k17` instance), while store coordinates and the distance matrix come from the reconstructed street graph. This also means the demands in `x711_VRP_data.mat` are one realisation of a random draw — regenerating the file with a different RNG state yields a different instance.

### 6.2 Benchmarks (`benchmark/`)

| Instance | Customers | Vehicles | Capacity | Optimum in `.opt` | "Optimal" quoted in presentation |
|---|---|---|---|---|---|
| A‑n32‑k5 | 31 | 5 | 100 | **784** | 787.08 |
| B‑n39‑k5 | 38 | 5 | — | **549** | 553.27 |
| A‑n45‑k6 | 44 | 6 | — | **944** | 944.8 |
| A‑n80‑k10 | 79 | 10 | — | **1763** | 1766.5 |
| F‑n135‑k7 | 134 | 7 | — | **1162** | 1170.7 |
| M‑n200‑k17 | 199 | 17 | 200 | 1373 (comment) | 1373 |

The small differences are because the project recomputed distances on its own street graph (`EUC_2D` in the `.vrp` file vs. road‑network distances), not because the benchmark data differs.

### 6.3 Reported results (from the presentation, for cross‑checking a re‑run)

* Benchmark GA solutions: **787.25 / 556.46 / 960.82 / 1811.36 / 1233.06 / 1384.7** (relative errors 0.02 % … 5.32 %).
* SA solutions: 812.4 / 620.8 / 976.4 / 1954.4 / 1373.8 / 1733.6 → GA chosen for the 7‑Eleven problem.
* 7‑Eleven: TSP tour **67.2 km (31 592 px)**; VRP total **92.98 km** in 7 trips (lengths 10.01 / 15.47 / 9.48 / 20.25 / 11.61 / 9.71 / 16.45 km; operating times 5.08 / 7.6 / 4.72 / 9.87 / 5.7 / 5.0 / 8.3 h); 5 test runs 92.88–95.985 km.
* Scale factor implied by the numbers: **≈ 2.13 m per pixel**.

---

## 7. Duplicate copies of the project artefacts on the drive

`Vehicle routing problem for 711 stores-final.ppt` (2014‑10‑05) exists in five places; four are byte‑identical (md5 `f6bd89095125…`):

* `Documents/JKU/xMechatronik_Semester/Taiwan/2. Semester NTUST/xHeuristic Methods/`
* `_backup/dell_latitude_Rhea-ubuntu-22/Documents/Genetic-Algorithm/xHeuristic Methods/`
* `usb/usb_consolidated/misc/T400/xProjectSummary/Heuristic Methods/`
* `usb/usb_consolidated/misc/xProjectSummary/Heuristic Methods/`
* `_backup/_references/xProjectSummary/Heuristic Methods/` — **different md5** (`de1ac47e0a74…`, 10 979 328 B); copied as the variant.

No copy of the *solver source* exists outside `xGA Matlab` (matlab2/, matlab3/, matlab2.rar, matlab3.rar).

---

## 8. Still missing / open caveats

1. **Random seeds are not set** — `rand('seed',1)` is commented out in both drivers, and the 7‑Eleven demands themselves are random. Exact reproduction of the published runs is therefore impossible; only statistical reproduction (≈92–96 km) is realistic.
2. **Generation counts differ** between the saved code (1 000 / 100 000 / 1 000) and the presentation (250 k / 200 k / 5 k). Use the presentation values to reproduce the published figures.
3. **No saved GA run output**: no `.mat`/log with the final 7‑Eleven route set or convergence arrays; only the BMP/JPG result figures. `routesSolution`/`optimalCost` are empty in the instance file.
4. **`k2` is not enforced in the split loop** (see §4) even though it is declared and used for reporting — a real inconsistency worth deciding on if the code is re‑run or extended.
5. **`matlab3.rar` cannot be decompressed with the installed 7‑zip build** ("Unsupported Method"; RAR5). The extracted `matlab3/` directory on disk is complete, but if the archive is needed intact, use a newer `unrar`, `bsdtar`, or `7zz`.
6. Map assets (`all_map.psd`, 27 MB `*.bmp` skeletons, `*.fig` figures, ~500 MB total) were intentionally **not** copied — they belong to the map‑reconstruction stage, not to the solver.

---

## 9. What was copied to `/home/chris/tmp/GA/data`

Paths mirror the source paths under `/mnt/mycloud`. 240 files, 202 MB.

```
data/
├── Documents/NTUST/3. Semester NTUST/xGA Matlab/          <- the implementation (133 files, 19 MB, complete tree)
│   ├── matlab2/   (code, benchmark/, data/, images/, *.mat, *.txt, *.rar siblings)
│   ├── matlab3/   (code incl. splittingAlgorithmExtended.m, benchmark/, x711_VRP_data.mat)
│   ├── matlab2.rar
│   └── matlab3.rar
└── Documents/JKU/xMechatronik_Semester/Taiwan/2. Semester NTUST/xHeuristic Methods/
    ├── Vehicle routing problem for 711 stores-final.ppt            (2014 final presentation)
    ├── Final Project/Proposal GA 7-Eleven edit.doc                 (problem definition)
    ├── Final Project/Scratchpaper.txt, openstreetmaps.txt
    ├── Final Project/Midterm Presentation/                         (chromosome.ppt, pptx, midterm ppt, .xls, rar)
    ├── Final Project/matlab/*.m|*.asv|*.mat|*.txt                  (street-graph construction, shortest paths, dumps)
    ├── Final Project/matlab/data/for presentation/                 (map images used in the talk)
    ├── Final Project/matlab/data/selection/selection.rar
    └── homework/hw 4 … hw 5                                        (GA-for-Schaffer and SA/Tabu code + assignments)
_backup/_references/xProjectSummary/Heuristic Methods/Vehicle routing problem for 711 stores-final.ppt   (variant copy)
```

**Deliberately excluded:** the four other byte‑identical copies of the final presentation, the 595 MB of raster map assets (`*.bmp`, `*.psd`, `*.fig`) in `Final Project/matlab/data/`, `all_map.zip`/`map_road.zip`/`pictures.rar`/`test-*.rar` (image‑processing work), `homework/hw 5/final_data.mat` (duplicate of the map data), `depth_first/` (unrelated homework), and all Macrium disk images.

---

## 10. Suggested next steps

1. Run `matlab3/xMain_tests_711.m` in MATLAB (Octave is likely *not* enough: the code uses `figure`/`uimenu`, `.fig` handling and handle graphics heavily) with the presentation's generation counts, and check whether total tour length lands in the 92.9–96 km band.
2. If exact reproduction matters, fix the RNG seed and re‑generate `x711_VRP_data.mat` once, then archive that instance — currently only one realisation survives.
3. Decide whether `k2` should be part of the split feasibility test (currently only `cost*k1 < T`), because the reported operating times include the per‑store term.
4. Compare GA results on the six benchmarks against the `.opt` files now available in `benchmark/` (they were on the drive all along).
