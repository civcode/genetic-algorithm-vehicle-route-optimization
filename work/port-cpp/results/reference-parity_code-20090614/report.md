# Run report: reference-parity_code-20090614

- instance: `711` (188 stores + depot)
- config: `config/parity_code.json`
- seed: `20090614`, backend: `sequential`
- tool: `vrp-cli 0.5.0` (compiler 13.3.0, tbb=off)
- evaluations: 1638904, wall time: 178.1 s
- cost unit: map pixel; presentation conversion 470.1 px/km
- data digest: `31ea2929becea81d7f443687514e658ba80c2f36349b36916d687660c0a10099`
- config digest: `5e58c5cad209591a57ba444052c73d6deb49df3ed587a1eb03849135296cae3d`

## Stages

| stage | population | generations | evaluations | wall (s) | best (px) | init | 2-opt |
|---|---|---|---|---|---|---|---|
| tsp | 20 | 1000 | 12482 | 0.05 | 38205 | NearestNeighbour | off |
| vrp | 20 | 100000 | 1626422 | 177.95 | 46677 | Seeded | off |
| trips | 20 | 1000 | 77060 | 0.11 | 46479 | RandomPermutation | off |

## Result

- TSP tour: 38205 px (81.27 km)
- VRP total: 46479 px (98.87 km) over 7 trips
- capacity: 500, total demand: 3200

| trip | stores | demand | length px | length km | operating time h |
|---|---|---|---|---|---|
| 0 | 25 | 498 | 6152 | 13.09 | 6.40 |
| 1 | 32 | 477 | 7006 | 14.90 | 7.33 |
| 2 | 35 | 489 | 8107 | 17.24 | 8.46 |
| 3 | 28 | 497 | 9238 | 19.65 | 9.52 |
| 4 | 29 | 500 | 8124 | 17.28 | 8.41 |
| 5 | 12 | 253 | 2832 | 6.02 | 2.95 |
| 6 | 27 | 486 | 5020 | 10.68 | 5.29 |

## Comparison with the published legacy results

```
compare: reference-parity_code-20090614 (seed 20090614)
  TSP     : ours 38205 px vs published 31592 px (+20.9 %)
  VRP     : ours 46479 px (98.87 km) vs published 43712 px (92.98 km), +6.3 %
  V7 band : 43700-45200 px -> outside; trips 7 vs 7 (match)
  trips km: ours 6.02, 10.68, 13.09, 14.90, 17.24, 17.28, 19.65 vs published 9.48, 9.71, 10.01, 11.61, 15.47, 16.45, 20.25
```

## Figures

![convergence.png](figures/convergence.png)
![routes.png](figures/routes.png)
![routes_crop.png](figures/routes_crop.png)
![trips.png](figures/trips.png)
