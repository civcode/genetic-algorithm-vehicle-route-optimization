"""Benchmark distance-metric tests.

The port sums unrounded Euclidean distances; CVRPLIB rounds every edge. The tests pin the rounding rule and
check that re-scoring a stored solution on the CVRPLIB metric is consistent with the cost the run reported.
"""
from __future__ import annotations

import json
from pathlib import Path

import pytest

from vrptools import benchmetrics


def test_euc2d_rounds_each_edge_to_nearest():
    assert benchmetrics.tsplib_euc2d(0.0, 0.0, 0.0, 3.4) == 3
    assert benchmetrics.tsplib_euc2d(0.0, 0.0, 0.0, 3.5) == 4      # floor(d + 0.5)
    assert benchmetrics.tsplib_euc2d(0.0, 0.0, 3.0, 4.0) == 5


def test_rounded_metric_recosts_a_solution_edge_by_edge():
    coordinates = {0: (0.0, 0.0), 1: (0.0, 3.4), 2: (0.0, 7.0)}
    solution = {"routes": [{"store_ids": [1, 2]}, {"store_ids": []}]}
    # depot -> 1 -> 2 -> depot  =  3 + 4 + 7
    assert benchmetrics.rounded_metric_cost(solution, coordinates) == 14.0


def test_best_known_table_covers_the_gate_instances():
    for instance in ("A-n32-k5", "A-n45-k6", "A-n80-k10", "B-n39-k5", "F-n135-k7", "M-n200-k17"):
        assert benchmetrics.CVRPLIB_BEST_KNOWN[instance] > 0


def test_score_run_agrees_with_the_run_on_the_port_metric(results_dir: Path):
    directory = results_dir / "benchmark_pop40-A-n32-k5-20090614"
    if not (directory / "solution.json").is_file():
        pytest.skip("per-seed bundle not present")
    score = benchmetrics.score_run(directory, instance="A-n32-k5")

    solution = json.loads((directory / "solution.json").read_text())
    assert score["exact_metric_px"] == solution["total_px"]
    # Rounding every edge cannot move the cost by more than half a unit per leg.
    legs = sum(len(route["store_ids"]) + 1 for route in solution["routes"])
    assert abs(score["metric_offset_px"]) <= 0.5 * legs
    assert score["cvrplib_best_known"] == 784.0


def test_score_sweep_summarises_every_seed(results_dir: Path):
    sweep = results_dir / "benchmark_pop40-A-n32-k5-sweep"
    if not (sweep / "summary.json").is_file():
        pytest.skip("sweep summary not present")
    summary = benchmetrics.score_sweep(sweep)
    assert summary["instance"] == "A-n32-k5"
    assert summary["runs"] == 30
    assert summary["cvrplib_px_min"] <= summary["cvrplib_px_mean"]
    assert summary["gap_vs_best_known_pct"]["best"] <= summary["gap_vs_best_known_pct"]["mean"]


@pytest.fixture
def results_dir() -> Path:
    from vrptools.paths import RESULTS_DIR

    return RESULTS_DIR
