#!/usr/bin/env python3
"""Independent reference solutions with Google OR-Tools - test-only, not part of the port.

Why this exists: the archive's benchmark optimum table is historical AUGER-era data, and the 7-Eleven instance
has no published optimum at all. OR-Tools gives an independently produced cost for the same frozen distance
matrices, so the port's numbers can be compared against something that is not a claim made by the legacy
project.

Boundary: this script lives outside the `vrptools` package on purpose. It is never imported by the toolchain
or by the C++ port, and no result here feeds a gate. Gates V5/V6 measure parity with the archive; this file is
the "how good is it actually, in absolute terms" side of the ledger.

Run it in the pinned container (no host install):

    scripts/ortools-ref.sh --time-limit 120
    scripts/ortools-ref.sh --instances 711 --time-limit 300
"""
from __future__ import annotations

import argparse
import csv
import datetime
import json
import math
import os
import time
from pathlib import Path

from ortools.constraint_solver import pywrapcp, routing_enums_pb2

ROOT = Path(__file__).resolve().parents[1]
DATA_DIR = Path(os.environ.get("VRP_DATA_DIR", ROOT / "data"))
OUT_DEFAULT = Path(os.environ.get("VRP_RESULTS_DIR", ROOT / "results")) / "ortools-reference.json"

BENCHMARKS = ("A-n32-k5", "B-n39-k5", "A-n45-k6", "A-n80-k10", "F-n135-k7", "M-n200-k17")

# CVRPLIB best known costs on the rounded EUC_2D metric (see python/vrptools/benchmetrics.py).
CVRPLIB_BEST_KNOWN = {"A-n32-k5": 784.0, "A-n45-k6": 944.0, "A-n80-k10": 1763.0,
                      "B-n39-k5": 549.0, "F-n135-k7": 1162.0, "M-n200-k17": 1275.0}
ARCHIVE_BOUNDS = {"711": 43712.0, "A-n32-k5": 787.0, "A-n45-k6": 944.0, "A-n80-k10": 1766.0,
                  "B-n39-k5": 553.0, "F-n135-k7": 1170.0, "M-n200-k17": 1373.0}


def read_matrix(path: Path) -> list[list[float]]:
    with path.open(newline="") as handle:
        rows = list(csv.reader(handle))
    header = rows[0]
    size = len(header) - 1
    matrix = [[0.0] * size for _ in range(size)]
    for row in rows[1:]:
        i = int(row[0])
        for column in range(1, size + 1):
            matrix[i][int(header[column])] = float(row[column])
    return matrix


def read_instance(path: Path) -> dict[int, int]:
    demands: dict[int, int] = {}
    with path.open(newline="") as handle:
        for record in csv.DictReader(handle):
            demands[int(record["id"])] = int(float(record["demand"]))
    return demands


def solve(instance: str, *, time_limit: int, scale: int) -> dict:
    if instance == "711":
        demands_map = read_instance(DATA_DIR / "instance.csv")
        matrix = read_matrix(DATA_DIR / "distance_matrix.csv")
        meta = json.loads((DATA_DIR / "instance_meta.json").read_text())
        capacity = int(meta["capacity"])
        total_demand = int(meta["total_demand"])
        vehicles = math.ceil(total_demand / capacity)
    else:
        demands_map = read_instance(DATA_DIR / "benchmarks" / f"{instance}.instance.csv")
        matrix = read_matrix(DATA_DIR / "benchmarks" / f"{instance}.matrix.csv")
        meta = json.loads((DATA_DIR / "benchmarks" / f"{instance}.meta.json").read_text())
        capacity = int(meta["capacity"])
        total_demand = int(meta["total_demand"])
        vehicles = int(meta.get("fleet_hint_from_legacy") or math.ceil(total_demand / capacity))

    size = len(matrix)
    integer = [[int(round(value * scale)) for value in row] for row in matrix]
    demands = [demands_map[node] for node in range(size)]

    manager = pywrapcp.RoutingIndexManager(size, vehicles, 0)
    routing = pywrapcp.RoutingModel(manager)

    def cost(i: int, j: int) -> int:
        return integer[manager.IndexToNode(i)][manager.IndexToNode(j)]

    routing.SetArcCostEvaluatorOfAllVehicles(routing.RegisterTransitCallback(cost))

    def demand_of(i: int) -> int:
        return demands[manager.IndexToNode(i)]

    routing.AddDimensionWithVehicleCapacity(
        routing.RegisterUnaryTransitCallback(demand_of), 0, [capacity] * vehicles, True, "Capacity"
    )

    params = pywrapcp.DefaultRoutingSearchParameters()
    params.first_solution_strategy = routing_enums_pb2.FirstSolutionStrategy.PATH_CHEAPEST_ARC
    params.local_search_metaheuristic = routing_enums_pb2.LocalSearchMetaheuristic.GUIDED_LOCAL_SEARCH
    params.time_limit = datetime.timedelta(seconds=time_limit)

    started = time.perf_counter()
    solution = routing.SolveWithParameters(params)
    elapsed_ms = (time.perf_counter() - started) * 1000.0

    if solution is None:
        return {"instance": instance, "status": "no solution", "vehicles": vehicles, "capacity": capacity}

    routes: list[list[int]] = []
    scaled_total = 0.0
    exact_total = 0.0
    for vehicle in range(vehicles):
        index = routing.Start(vehicle)
        route: list[int] = []
        legs = 0.0
        while not routing.IsEnd(index):
            node = manager.IndexToNode(index)
            route.append(node)
            next_index = solution.Value(routing.NextVar(index))
            legs += matrix[node][manager.IndexToNode(next_index)]
            index = next_index
        route.append(manager.IndexToNode(index))
        if len(route) > 1:
            routes.append(route)
            scaled_total += sum(integer[a][b] for a, b in zip(route, route[1:]))
            exact_total += legs

    record = {
        "instance": instance,
        "status": "solved",
        "vehicles_used": len(routes),
        "vehicles_available": vehicles,
        "capacity": capacity,
        "cost_scale": scale,
        "time_limit_s": time_limit,
        "runtime_ms": round(elapsed_ms, 1),
        "cost_exact_metric": round(exact_total, 4),
        "objective_scaled": scaled_total,
        "route_costs_exact": [round(sum(matrix[a][b] for a, b in zip(route, route[1:])), 4) for route in routes],
        "archive_bound": ARCHIVE_BOUNDS.get(instance),
        "archive_gap_pct": (round(100.0 * (exact_total - ARCHIVE_BOUNDS[instance]) / ARCHIVE_BOUNDS[instance], 2)
                            if instance in ARCHIVE_BOUNDS else None),
    }
    if instance in CVRPLIB_BEST_KNOWN:
        best = CVRPLIB_BEST_KNOWN[instance]
        record["cvrplib_best_known"] = best
        record["cvrplib_gap_pct_unrounded_cost"] = round(100.0 * (exact_total - best) / best, 2)
    return record


def main() -> int:
    parser = argparse.ArgumentParser(description="OR-Tools reference costs for the frozen contracts (test-only)")
    parser.add_argument("--instances", default=",".join(BENCHMARKS),
                        help="comma separated instance names, or '711' or 'all'")
    parser.add_argument("--time-limit", type=int, default=120, help="solver time limit per instance, seconds")
    parser.add_argument("--scale", type=int, default=1000,
                        help="cost multiplier so OR-Tools sees integers (1 keeps the 711 pixel matrix as-is)")
    parser.add_argument("--out", default=str(OUT_DEFAULT))
    args = parser.parse_args()

    requested = args.instances.strip()
    if requested == "all":
        instances = ["711", *BENCHMARKS]
    else:
        instances = [name.strip() for name in requested.split(",") if name.strip()]

    records = []
    for instance in instances:
        scale = 1 if instance == "711" else args.scale
        record = solve(instance, time_limit=args.time_limit, scale=scale)
        records.append(record)
        cost = record.get("cost_exact_metric")
        print(f"{instance:12s} {record['status']:12s} cost {cost if cost is not None else '-':>12} "
              f"vehicles {record.get('vehicles_used', '-')}/{record.get('vehicles_available', '-')} "
              f"{record.get('runtime_ms', '-')} ms")

    payload = {
        "schema_version": 1,
        "kind": "external_reference_only",
        "note": "Google OR-Tools routing model run against the frozen distance matrices. These are "
                "metaheuristic upper bounds produced under a time limit, not proofs of optimality, and they "
                "are not used by gates V0-V8. The port's optimisation is entirely in C++.",
        "ortools_note": "costs are reported on the port's unrounded metric; CVRPLIB best-known costs are on "
                        "the rounded EUC_2D metric, so the two are close but not identical",
        "records": records,
    }
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(payload, indent=2) + "\n")
    print(f"reference -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
