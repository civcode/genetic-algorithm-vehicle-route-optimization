"""Distance-metric bookkeeping for the AUGER benchmark gates.

Two different cost conventions meet in this project and they are easy to confuse:

* the legacy solver and the port both sum **unrounded Euclidean** distances for the benchmark instances, which
  is why the archived GA results (787.25, 1384.7) are fractional;
* CVRPLIB / TSPLIB `EUC_2D` rounds **every edge** to the nearest integer (`floor(d + 0.5)`) before summing, and
  its published optima (784, 944, 1763, 549, 1162, 1275) are on that metric.

The archive's own optimum table (787, 944, 1766, 553, 1170, 1373) is a third thing: the historical
AUGER-era upper bounds, several of which have since been improved. Gates V5/V6 are deliberately parity gates -
"does the port reproduce the archived GA's quality against the bounds the archive used" - so they keep the
archive's numbers. This module adds the missing side of the ledger: the same solutions re-scored on the
CVRPLIB metric against the current best-known costs, reported as information, not as a gate.

Re-scoring is pure analysis over stored solutions; no optimisation happens here.
"""
from __future__ import annotations

import csv
import json
import math
from pathlib import Path
from typing import Any

from .paths import DATA_DIR, REFERENCE_DIR

# TSPLIB95 EUC_2D as CVRPLIB applies it to the Augerat sets.
def tsplib_euc2d(row_a: float, col_a: float, row_b: float, col_b: float) -> int:
    return math.floor(math.hypot(row_a - row_b, col_a - col_b) + 0.5)


# CVRPLIB best known costs on the rounded EUC_2D metric, checked 2026-12-06 against
# https://galgos.inf.puc-rio.br/cvrplib/en/cvrp (proven optima for sets A, B, F and the CMT M set).
CVRPLIB_BEST_KNOWN = {
    "A-n32-k5": 784.0,
    "A-n45-k6": 944.0,
    "A-n80-k10": 1763.0,
    "B-n39-k5": 549.0,
    "F-n135-k7": 1162.0,
    "M-n200-k17": 1275.0,
}

METRIC_REFERENCE = {
    "schema_version": 1,
    "port_metric": "unrounded Euclidean over the frozen benchmark distance matrix (matches the legacy solver, "
                   "whose benchmark results are fractional)",
    "cvrplib_metric": "TSPLIB95 EUC_2D: floor(hypot + 0.5) per edge, summed - CVRPLIB publishes its optima on "
                      "this metric",
    "cvrplib_source": "https://galgos.inf.puc-rio.br/cvrplib/en/cvrp",
    "cvrplib_best_known": CVRPLIB_BEST_KNOWN,
    "archive_optimum_note": "reference/published_results.json keeps the optimum table the legacy .mat files "
                            "carried (787, 944, 1766, 553, 1170, 1373). Those are historical AUGER-era bounds; "
                            "CVRPLIB has since improved A-n32-k5 to 784, A-n80-k10 to 1763, B-n39-k5 to 549, "
                            "F-n135-k7 to 1162 and M-n200-k17 to 1275.",
    "gate_meaning": "V5/V6 measure the port against the archive's own bounds and the archive's own GA numbers, "
                    "so they answer 'does the port behave like the legacy solver'. Comparison against modern "
                    "best-known costs is reported here as information only.",
}


def load_instance_coordinates(instance: str) -> dict[int, tuple[float, float]]:
    path = DATA_DIR / "benchmarks" / f"{instance}.instance.csv"
    if not path.is_file():
        raise FileNotFoundError(f"no benchmark instance contract for {instance}")
    coordinates: dict[int, tuple[float, float]] = {}
    with path.open(newline="") as handle:
        for row in csv.DictReader(handle):
            coordinates[int(row["id"])] = (float(row["row_px"]), float(row["col_px"]))
    return coordinates


def rounded_metric_cost(solution: dict[str, Any], coordinates: dict[int, tuple[float, float]]) -> float:
    """Re-cost a stored solution with per-edge nearest-integer rounding (CVRPLIB metric)."""
    total = 0.0
    for route in solution["routes"]:
        sequence = [0] + [int(store) for store in route["store_ids"]] + [0]
        for a, b in zip(sequence, sequence[1:]):
            row_a, col_a = coordinates[a]
            row_b, col_b = coordinates[b]
            total += tsplib_euc2d(row_a, col_a, row_b, col_b)
    return total


def score_run(run_directory: Path, *, instance: str | None = None) -> dict[str, Any]:
    solution = json.loads((Path(run_directory) / "solution.json").read_text())
    instance = instance or solution.get("instance")
    if not instance:
        raise ValueError(f"{run_directory}: no instance recorded, pass one explicitly")
    coordinates = load_instance_coordinates(instance)
    exact = solution["total_px"]
    rounded = rounded_metric_cost(solution, coordinates)
    best_known = CVRPLIB_BEST_KNOWN.get(instance)
    return {
        "run": Path(run_directory).name,
        "instance": instance,
        "exact_metric_px": exact,
        "cvrplib_metric_px": rounded,
        "metric_offset_px": round(rounded - exact, 2),
        "cvrplib_best_known": best_known,
        "cvrplib_gap_pct": round(100.0 * (rounded - best_known) / best_known, 2) if best_known else None,
    }


def score_sweep(sweep_directory: Path) -> dict[str, Any]:
    """Score every run of a sweep on both metrics and summarise the CVRPLIB-metric picture."""
    sweep_directory = Path(sweep_directory)
    summary_path = sweep_directory / "summary.json"
    if not summary_path.is_file():
        raise FileNotFoundError(f"{sweep_directory} has no summary.json")
    summary = json.loads(summary_path.read_text())
    results_dir = summary_path.parent
    instance = summary["instance"]

    scores: list[dict[str, Any]] = []
    for record in summary["runs"]:
        bundle = record.get("run")
        directory = results_dir.parent / bundle if bundle else None
        if directory is None or not (directory / "solution.json").is_file():
            continue
        scores.append(score_run(directory, instance=instance))

    if not scores:
        raise RuntimeError(f"no scorable runs in {sweep_directory} (were the per-seed bundles pruned?)")

    rounded = sorted(score["cvrplib_metric_px"] for score in scores)
    best_known = CVRPLIB_BEST_KNOWN.get(instance)
    return {
        "instance": instance,
        "config_stem": summary.get("config_stem") or Path(summary["config"]).stem,
        "runs": len(scores),
        "exact_px_min": rounded and min(score["exact_metric_px"] for score in scores),
        "cvrplib_px_min": rounded[0],
        "cvrplib_px_mean": round(sum(rounded) / len(rounded), 2),
        "metric_offset_px": round(scores[0]["metric_offset_px"], 2),
        "cvrplib_best_known": best_known,
        "gap_vs_best_known_pct": {
            "best": round(100.0 * (rounded[0] - best_known) / best_known, 2) if best_known else None,
            "mean": round(100.0 * (sum(rounded) / len(rounded) - best_known) / best_known, 2) if best_known else None,
        },
    }


def write_metric_reference(path: Path | None = None) -> Path:
    path = path or REFERENCE_DIR / "benchmark_metric.json"
    path.write_text(json.dumps(METRIC_REFERENCE, indent=2) + "\n")
    return path


def render_scores(rows: list[dict[str, Any]]) -> str:
    header = f"{'instance':12s} {'config':16s} {'runs':>4s} {'exact min':>10s} {'cvrp min':>9s} " \
             f"{'cvrp mean':>10s} {'offset':>7s} {'BKS':>7s} {'best %':>8s} {'mean %':>8s}"
    lines = [header, "-" * len(header)]
    for row in rows:
        gap = row["gap_vs_best_known_pct"]
        lines.append(
            f"{row['instance']:12s} {row['config_stem']:16s} {row['runs']:4d} {row['exact_px_min']:10.1f} "
            f"{row['cvrplib_px_min']:9.1f} {row['cvrplib_px_mean']:10.2f} {row['metric_offset_px']:7.1f} "
            f"{row['cvrplib_best_known']:7.0f} {gap['best']:+8.2f} {gap['mean']:+8.2f}"
        )
    return "\n".join(lines)
