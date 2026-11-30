# Run report: reference-smoke-7

- instance: `711` (188 stores + depot)
- config: `config/smoke.json`
- seed: `7`, backend: `sequential`
- tool: `vrp-cli 0.5.0` (compiler 13.3.0, tbb=off, NDEBUG)
- evaluations: 1031, wall time: 0.0 s
- cost unit: map pixel; presentation conversion 470.1 px/km
- data digest: `31ea2929becea81d7f443687514e658ba80c2f36349b36916d687660c0a10099`
- config digest: `0c9c9f7322cd3c3105be829deda0d462c454935bf24d9347664bf6980cf76090`

## Stages

| stage | population | generations | evaluations | wall (s) | best (px) | init | 2-opt |
|---|---|---|---|---|---|---|---|
| tsp | 12 | 60 | 449 | 0.00 | 40348 | NearestNeighbour | off |
| vrp | 12 | 60 | 582 | 0.02 | 54186 | Seeded | off |
| trips | 12 | 30 | 1451 | 0.00 | 54186 | RandomPermutation | off |

## Result

- TSP tour: 40348 px (85.83 km)
- VRP total: 54186 px (115.26 km) over 7 trips
- capacity: 500, total demand: 3200

| trip | stores | demand | length px | length km | operating time h |
|---|---|---|---|---|---|
| 0 | 24 | 457 | 12446 | 26.47 | 12.69 |
| 1 | 20 | 374 | 5244 | 11.15 | 5.44 |
| 2 | 34 | 499 | 9347 | 19.88 | 9.69 |
| 3 | 29 | 481 | 7369 | 15.67 | 7.66 |
| 4 | 26 | 499 | 4967 | 10.57 | 5.23 |
| 5 | 34 | 493 | 7316 | 15.56 | 7.66 |
| 6 | 21 | 397 | 7497 | 15.95 | 7.71 |

## Comparison with the published legacy results

```
compare: reference-smoke-7 (seed 7)
  TSP     : ours 40348 px vs published 31592 px (+27.7 %)
  VRP     : ours 54186 px (115.26 km) vs published 43712 px (92.98 km), +24.0 %
  V7 band : 43700-45200 px -> outside; trips 7 vs 7 (match)
  trips km: ours 10.57, 11.15, 15.56, 15.67, 15.95, 19.88, 26.47 vs published 9.48, 9.71, 10.01, 11.61, 15.47, 16.45, 20.25
```

## Figures

![convergence.png](figures/convergence.png)
![routes.png](figures/routes.png)
![trips.png](figures/trips.png)
