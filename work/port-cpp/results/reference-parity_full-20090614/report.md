# Run report: parity_full-20090614

- instance: `711` (188 stores + depot)
- config: `config/parity_full.json`
- seed: `20090614`, backend: `sequential`
- tool: `vrp-cli 0.7.0` (compiler 13.3.0, tbb=off, NDEBUG)
- evaluations: 9648817, wall time: 246.5 s
- cost unit: map pixel; presentation conversion 470.1 px/km
- data digest: `31ea2929becea81d7f443687514e658ba80c2f36349b36916d687660c0a10099`
- config digest: `64cedd13c5594fbaf8f5d0074908a55970037076664812f222d921e574c0d0ab`

## Stages

| stage | population | generations | evaluations | wall (s) | best (px) | init | 2-opt |
|---|---|---|---|---|---|---|---|
| tsp | 20 | 250000 | 3142523 | 3.74 | 31263 | NearestNeighbour | off |
| vrp | 20 | 400000 | 6506294 | 242.66 | 44521 | Seeded | off |
| trips | 20 | 5000 | 389979 | 0.14 | 44229 | RandomPermutation | off |

## Result

- TSP tour: 31263 px (66.50 km)
- VRP total: 44229 px (94.08 km) over 7 trips
- capacity: 500, total demand: 3200

| trip | stores | demand | length px | length km | operating time h |
|---|---|---|---|---|---|
| 0 | 11 | 258 | 2911 | 6.19 | 3.02 |
| 1 | 29 | 461 | 7081 | 15.06 | 7.37 |
| 2 | 26 | 490 | 5160 | 10.98 | 5.42 |
| 3 | 29 | 495 | 5465 | 11.62 | 5.75 |
| 4 | 32 | 497 | 8416 | 17.90 | 8.74 |
| 5 | 32 | 500 | 8178 | 17.40 | 8.50 |
| 6 | 29 | 499 | 7018 | 14.93 | 7.31 |

## Comparison with the published legacy results

```
compare: parity_full-20090614 (seed 20090614)
  TSP     : ours 31263 px vs published 31592 px (-1.0 %)
  VRP     : ours 44229 px (94.08 km) vs published 43712 px (92.98 km), +1.2 %
  V7 band : 43700-45200 px -> inside; trips 7 vs 7 (match)
  trips km: ours 6.19, 10.98, 11.62, 14.93, 15.06, 17.40, 17.90 vs published 9.48, 9.71, 10.01, 11.61, 15.47, 16.45, 20.25
```

## Figures

![convergence.png](figures/convergence.png)
![routes.png](figures/routes.png)
![trips.png](figures/trips.png)
