# 7-Eleven VRP – final project code bundle

Copy of the MATLAB code used for the final "Vehicle routing problem for 7-Eleven stores"
project (Heuristic Methods course, NTUST/JKU, 2009), assembled from the archive at
`data/Documents/...`.

## Which copy is the "latest / final evaluation" code

| Directory in archive | Files dated | Verdict |
|---|---|---|
| `NTUST/3. Semester NTUST/xGA Matlab/matlab3/` | 2009-05-20 … **2009-06-14 20:55** | **final 711 evaluation code** (packaged as `matlab3.rar`, 2009-07-01 13:36) |
| `.../xGA Matlab/matlab2/` | 2009-06-13 … 2009-07-07 | earlier working copy; its `xMain_tests_711.m` is the *older* variant (500/5000/100 generations, no `x711_VRP_data.mat`, no `D/T/k1/k2`), later July edits are benchmark-only helpers |
| `JKU/.../Final Project/matlab/` | 2009-04-01 … 2009-05-15 | upstream map/graph-construction stage that produced the distance data |

Evidence that `matlab3` is the final version (diff `matlab2/xMain_tests_711.m` vs `matlab3/xMain_tests_711.m`):

- matlab3 adds `load x711_VRP_data.mat`, `benchmarkData = x711_VRP` (188 stores + depot),
- generation counts raised: TSP 500 → **1000**, VRP 5 000 → **100 000**, per-trip optimisation 100 → **1000**,
- matlab3 adds the VRP parameters `D = 9000`, `T = 8`, `k1 = 0.001`, `k2 = 0.01`
  and calls `splittingAlgorithmExtended(...)` + the 4-output `extractVRP_Solution(n,P,S,T,k1,k2)`
  (matlab2 has the 2-output `extractVRP_Solution(n,P,S)`),
- only matlab3 contains `generateVRP_711_data.m`, `x711_VRP_data.mat`, `two_opt_search.m`,
  `splittingAlgorithmExtended.m`, `plotVRP_Routes_711*.m`.

Solver sources (`ga_solver_V5.m`, `ga_solver_vrp_V2.m`, `splittingAlgorithm.m`,
`getTruckPathLength.m`, `plot*`) are byte-identical between matlab2 and matlab3 (`cmp`).

## Layout

```
exports/code/
├── README.md
├── final_711_vrp/            <- runnable: the final 711 VRP evaluation (from matlab3)
│   ├── xMain_tests_711.m     <- ENTRY POINT (run this)
│   ├── ga_solver_V5.m                  stage 1: TSP genetic algorithm
│   ├── two_opt_search.m                optional 2-opt local search for the TSP stage
│   ├── ga_solver_vrp_V2.m              stage 2: VRP genetic algorithm (chromosome = store order)
│   ├── splittingAlgorithm.m            capacity-only optimal split (fitness of a chromosome)
│   ├── splittingAlgorithmExtended.m    split with capacity + max distance D + max time T
│   ├── extractVRP_Solution.m           reconstruct trips + tour distances/durations
│   ├── getTruckPathLength.m            tour length from shortestPathMatrix (depot last index)
│   ├── constructShortestPathV2.m       rebuild one store-to-store path from shortestPathPredMatrix
│   ├── generateVRP_711_data.m          creates x711_VRP_data.mat (demands from M-n200-k17)
│   ├── plotResultsGA.m plotTSP.m plotTSP_LOS.m plotTSP_LOS_711.m
│   ├── plotVRP_Routes_711.m plotVRP_Routes_711_colour.m
│   ├── plotTruckPathLOSBenchmarkRoutes.m plotTruckPathLOSBenchmarkRoutes_711.m
│   ├── xMain_tests_benchmark2.m        benchmark validation driver (not part of the 711 run)
│   ├── x711_VRP_data.mat               189 nodes: 1 depot + 188 stores, capacity 500, demands
│   ├── final_data_edit.mat             nodeCoordList (2852x2), storeCoord (189x2),
│   │                                   storeCoordMapping, shortestPathMatrix (189x189),
│   │                                   shortestPathPredMatrix, optPathData
│   ├── nodeCoordList.mat               standalone node list copy
│   ├── data/final_edit_map_area.jpg    3520x2547 map used for plotting
│   └── benchmark/                      AUGER-style VRP benchmarks (.mat/.vrp/.opt)
│
├── map_graph_stage/          <- upstream stage that produced final_data*.mat (from JKU Final Project)
│   ├── main_buildGraph.m     (entry: red-tag detection -> skeleton -> node graph -> shortest paths)
│   ├── main_process_img.m getRedTagPositions.m center.m getSkeletonNodePositions.m
│   ├── getRoadSkeleton.m insertNewNodes.m insert_new_nodes.m getNewNodePositions.m
│   ├── getDistance.m getShortestPath.m getShortestPathMatrix.m constructShortestPath.m
│   ├── main_test_edited_image.m plotShortestPath.m plotShortestPathComplete.m
│   ├── storeCoordinateMappingt.txt   189 store -> road-node indices (depot = node 2437, first line)
│   ├── nodeCoordinateList.txt        2852 skeleton nodes (row, col)
│   ├── shortestPathMatrix.txt        189x189 ints, depot FIRST (older ordering)
│   └── shortestPathPredMatrix.txt    189x2852 predecessor nodes
│
└── legacy_matlab2/           provenance only, not needed to run the final evaluation
    ├── xMain_tests_711.m     earlier variant of the driver
    ├── getPathLength.m writeDataToFile.m mappingLin2Sub.m
    ├── storeCoord.txt        189 rows (row, col); depot is the LAST row
    ├── data.txt              189x189 shortest-path matrix == final_data_edit.mat version
    └── final_data_edit.mat
```

## How to run the final evaluation

In MATLAB (Image Processing Toolbox needed only for the map stage):

```matlab
cd exports/code/final_711_vrp
xMain_tests_711          % TSP -> VRP split -> per-trip optimisation -> plots
```

Flags at the top of `xMain_tests_711.m` select the stages:
`runTSP = 1`, `runVRP = 1`, `runOptimizeVRPTours = 1`.
Required files: `x711_VRP_data.mat`, `final_data_edit.mat`, `data/final_edit_map_area.jpg`.
(`benchmark/*.mat` are only loaded by the benchmark driver / `generateVRP_711_data.m`.)

To rebuild the 711 instance itself: run `generateVRP_711_data.m` (loads `benchmark/M-n200-k17.mat`,
tightness 0.9, 7 trucks -> total demand 3200, capacity 500).

## Index and unit conventions (verified against the data)

- `storeCoord` / `nodeCoordList` are image **row, column** pixel coordinates (not x,y);
  they fit the 2547x3520 map only in that order.
- `x711_VRP_data.mat`: depot is **first** (`storeCoord(1,:) = [1829 2757]`, demand 0).
  `xMain_tests_711.m` rotates coords/demand so the depot is **last (index 189)**,
  which is what `splittingAlgorithm` (`n+1`) and `getTruckPathLength` expect.
- `shortestPathMatrix` in `final_data_edit.mat` is depot-last and is exactly the text file
  `legacy_matlab2/data.txt`; `map_graph_stage/shortestPathMatrix.txt` is the same matrix with the
  depot first (older ordering) - do not mix them.
- All distances are map **pixels**; there is no travel-time matrix anywhere. Operating time is
  modelled as `distance * k1` (`k2 * stores` only appears in the reported `tourDuration`).

## Known limitations of this snapshot

- `D = 9000` px and `T = 8` (=> `cost < 8000` px) were chosen "to exclude these parameters from
  optimization", and `ga_solver_vrp_V2.m` evaluates the capacity-only splitter, so in practice only
  capacity binds.
- `benchmarkData.optimalCost` is empty for the 711 instance, so the reported error percentage is
  NaN for the 711 run (works for the benchmark instances).
- No simulated-annealing implementation exists in the project code (GA only).
- Raw input bitmaps of the map stage (`data/original_map.bmp`, `data/roi.bmp`,
  `data/roi_711_map_edit.bmp`, `data/all_map*.bmp`, `test_nodes.bmp`, …) were **not** archived,
  so `map_graph_stage` cannot be re-run end-to-end; its outputs (`final_data_edit.mat`,
  `*.txt` dumps) are included instead.
- MATLAB autosave files (`*.asv`) and scratch scripts (`Untitled*.m`, `testX*.m`,
  `color_model.m`, `remove_text.m`, …) were intentionally excluded.

## Original archive locations

- `data/Documents/NTUST/3. Semester NTUST/xGA Matlab/matlab3/` (+ `matlab3.rar`, 2009-07-01)
- `data/Documents/NTUST/3. Semester NTUST/xGA Matlab/matlab2/` (+ `matlab2.rar`)
- `data/Documents/JKU/xMechatronik_Semester/Taiwan/2. Semester NTUST/xHeuristic Methods/Final Project/matlab/`
