# Vehicle Routing Optimization

**Date:** 2026-11-30

## Objectives

- Allocate vehicles to serve all stores while minimizing operational costs.
- Optimize the visiting sequence of all vehicles.
- Methods:
  - Genetic Algorithm (GA)
  - Simulated Annealing (SA)

## Objective Function

Minimize the total traveling distance of all vehicles:

$$
\min \sum_{k=1}^{m} \sum_{i=0}^{n_k}
d_{\pi_{i,k},\pi_{i+1,k}}
$$

## Constraints

### 1. Vehicle Range

$$
\sum_{i=0}^{n_k} d_{\pi_{i,k},\pi_{i+1,k}}
\leq D
\quad \forall k=1,2,\ldots,m
$$

### 2. Vehicle Capacity

$$
\sum_{i=0}^{n_k} c_{\pi_{i,k}}
\leq C_k
\quad \forall k=1,2,\ldots,m
$$

### 3. Operating Time

$$
\sum_{i=0}^{n_k} t_{\pi_{i,k},\pi_{i+1,k}}
\leq T
\quad \forall k=1,2,\ldots,m
$$

### 4. Customer Coverage

All customers must be served:

$$
\sum_{k=1}^{m} n_k = n
$$

## Notation

| Symbol | Description |
|---|---|
| $m$ | Number of vehicles |
| $n$ | Total number of customers |
| $n_k$ | Number of customers assigned to vehicle $k$ |
| $k$ | Vehicle index |
| $i$ | Position in the visiting sequence |
| $\pi_{i,k}$ | Customer at position $i$ in the route of vehicle $k$ |
| $d_{a,b}$ | Traveling distance between locations $a$ and $b$ |
| $t_{a,b}$ | Traveling time between locations $a$ and $b$ |
| $c_a$ | Demand of customer $a$ |
| $D$ | Maximum vehicle range |
| $C_k$ | Maximum capacity of vehicle $k$ |
| $T$ | Maximum operating time |
