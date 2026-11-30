"""Tests for the M6 Python toolchain: artifact reading, comparison, figures, reports."""
from __future__ import annotations

import json
import math
from pathlib import Path

import pytest

from vrptools.compare import ELEVEN_TOTAL_BAND_PX, compare_run, published
from vrptools.mapplot import expand_legs, load_nodes, load_road_graph, load_store_positions, load_store_to_skeleton
from vrptools.paths import DATA_DIR, PX_PER_KM, RESULTS_DIR
from vrptools.plots import plot_all
from vrptools.report import render_report
from vrptools.results import find_run, iter_runs, load_run, px_to_km
from vrptools.runner import summarise

REFERENCE_RUN = RESULTS_DIR / "reference-parity_code-20090614"


@pytest.fixture(scope="module")
def run():
    if not (REFERENCE_RUN / "run.json").is_file():
        pytest.skip("reference run bundle missing; run `vrptools run` first")
    return load_run(REFERENCE_RUN)


def test_reference_run_bundle_is_readable(run):
    assert run.instance == "711"
    assert run.trips == 7
    assert len(run.stages) == 3
    assert [stage.name for stage in run.stages] == ["tsp", "vrp", "trips"]
    assert run.stages[1].generations == 100000
    assert len(run.stages[1].history) > 100
    assert run.backend == "sequential"
    assert run.evaluations > 1_000_000
    # solution.csv carries one row per leg and the depot brackets every route.
    rows = run.csv_rows()
    assert len(rows) == sum(len(route.store_ids) + 1 for route in run.routes)
    assert all(float(row["truck_demand"]) <= 500.0 for row in rows)
    assert rows[0]["from_id"] == "0"


def test_run_costs_are_consistent_across_artifacts(run):
    assert run.total_px == pytest.approx(sum(route.tour_distance_px for route in run.routes), abs=1e-6)
    assert run.trip_lengths_px == [route.tour_distance_px for route in run.routes]
    # Every store served exactly once, demand conserved.
    served = [store for route in run.routes for store in route.store_ids]
    assert sorted(served) == list(range(1, 189))
    assert sum(route.truck_demand for route in run.routes) == pytest.approx(3200.0)
    assert px_to_km(run.total_px) * PX_PER_KM == pytest.approx(run.total_px)


def test_compare_against_published_numbers(run):
    reference = published()["eleven_results"]
    report = compare_run(run, write=False)
    eleven = report["eleven"]
    assert eleven["tsp"]["published_px"] == 31592
    assert eleven["tsp"]["delta_px"] == pytest.approx(run.tsp_px - 31592.0)
    assert eleven["vrp"]["published_total_km"] == 92.98
    assert eleven["vrp"]["ours_total_px"] == pytest.approx(run.total_px)
    assert eleven["vrp"]["published_total_px"] == pytest.approx(92.98 * PX_PER_KM)
    assert eleven["vrp"]["ours_trips"] == 7
    assert eleven["vrp"]["trip_count_match"]
    assert len(eleven["vrp"]["ours_trip_km_sorted"]) == 7
    assert eleven["vrp"]["sorted_trip_abs_diff_km"] >= 0.0
    assert eleven["vrp"]["band_status"] in {"inside", "outside"}
    if eleven["vrp"]["band_status"] == "inside":
        assert ELEVEN_TOTAL_BAND_PX[0] <= run.total_px <= ELEVEN_TOTAL_BAND_PX[1]


def test_benchmark_comparison_is_only_for_benchmark_instances(run):
    report = compare_run(run, write=False)
    assert "benchmarks" not in report          # the 711 run has no AUGER entry
    assert report["calibration_px_per_km"] == pytest.approx(PX_PER_KM)


def test_figures_are_written(run, tmp_path, monkeypatch):
    monkeypatch.setattr(run, "directory", tmp_path)
    paths = plot_all(run)
    assert {path.name for path in paths} == {"convergence.png", "trips.png"}
    for path in paths:
        assert path.is_file()
        assert path.stat().st_size > 5000


def test_markdown_report_covers_the_run(run, tmp_path, monkeypatch):
    monkeypatch.setattr(run, "directory", tmp_path)
    text = render_report(run)
    for heading in ("# Run report:", "## Stages", "## Result", "## Comparison with the published legacy results"):
        assert heading in text
    for line in ("| tsp |", "| vrp |", "| trips |"):
        assert line in text
    assert "map pixel" in text
    assert "capacity" in text


def test_route_geometry_matches_the_frozen_distance_matrix():
    """The drawn route geometry and the cost matrix must come from the same skeleton."""
    coords = load_nodes()
    graph = load_road_graph(coords)
    mapping = load_store_to_skeleton()
    positions = load_store_positions()

    matrix_header = (DATA_DIR / "distance_matrix.csv").read_text().splitlines()[0].split(",")[1:]
    assert matrix_header == [str(i) for i in range(189)]

    legs = [(0, 1), (0, 84), (1, 2)]
    paths = expand_legs(graph, mapping, legs)
    for store_from, store_to in legs:
        chain = paths[(store_from, store_to)]
        assert chain[0] == mapping[store_from]
        assert chain[-1] == mapping[store_to]
        assert len(chain) >= 2
        drawn = sum(
            math.hypot(coords[chain[i], 0] - coords[chain[i + 1], 0], coords[chain[i], 1] - coords[chain[i + 1], 1])
            for i in range(len(chain) - 1)
        )
        stored = float((DATA_DIR / "distance_matrix.csv").read_text().splitlines()[store_from + 1].split(",")[store_to + 1])
        # The stored matrix is the integer-rounded legacy value, so 1 px of slack is expected.
        assert drawn == pytest.approx(stored, abs=1.0)
        assert positions[store_from][0] > 0 and positions[store_to][1] > 0


def test_sweep_statistics_over_synthetic_records():
    records = [
        {"total_px": 46000, "trips": 7, "evaluations": 10, "wall_ms": 100, "limit_violations": []},
        {"total_px": 47000, "trips": 7, "evaluations": 20, "wall_ms": 200, "limit_violations": []},
        {"total_px": 48000, "trips": 8, "evaluations": 30, "wall_ms": 300, "limit_violations": ["route 2 over D"]},
    ]
    stats = summarise(records)
    assert stats["count"] == 3
    assert stats["total_px_min"] == 46000 and stats["total_px_max"] == 48000
    assert stats["total_px_median"] == 47000
    assert stats["trips_mode"] == 7 and stats["trips_max"] == 8
    assert stats["evaluations_total"] == 60
    assert stats["runs_with_limit_violations"] == 1
    assert stats["total_px_stdev"] > 0


def test_iter_runs_finds_committed_bundles():
    names = [run.name for run in iter_runs()]
    assert "reference-parity_code-20090614" in names
    assert all((RESULTS_DIR / name / "run.json").is_file() for name in names)
    assert find_run("reference-parity_code-20090614").seed == 20090614


def test_acceptance_band_converts_archived_variance_to_percent():
    """The archived run-set variance is in cost units, so it must be scaled by the optimum."""
    from vrptools.compare import acceptance_band, published

    entry = {item["name"]: item for item in published()["benchmark_results"]["instances"]}["A-n80-k10"]
    variance = published()["benchmark_results"]["ga_variance_by_run_set"]["A-n80-k10"]
    expected = entry["ga_relative_error_pct"] + 2.0 * (100.0 * variance ** 0.5 / entry["optimal"])
    assert acceptance_band(entry) == pytest.approx(expected)
    # 114.65 cost units of variance on a 1766.5 optimum is 0.61 %, not 11.2 %.
    assert acceptance_band(entry) < 5.0


def test_gate_status_covers_every_gate():
    from vrptools.gatestatus import BENCHMARK_INSTANCES, build_gate_status, render_gate_status

    status = build_gate_status()
    gates = status["gates"]
    assert set(gates) == {
        "V0_data_integrity", "V1_dijkstra_tree", "V2_store_matrix", "V3_tour_cost",
        "V4_splitter_parity", "V5_benchmark_best", "V6_benchmark_mean", "V7_711_sanity",
        "V8_parallel_determinism",
    }
    for gate in ("V0_data_integrity", "V1_dijkstra_tree", "V2_store_matrix", "V3_tour_cost", "V4_splitter_parity"):
        assert gates[gate]["status"] == "pass"
    v8 = gates["V8_parallel_determinism"]
    assert v8["status"] in {"pass", "partial", "not_implemented"}
    for bench in v8.get("matrices", []):
        assert bench["deterministic"], "gate V8 only passes if every thread budget reproduces the sequential run"
        assert bench["best_speedup"] is not None
    rows = gates["V5_benchmark_best"]["rows"]
    assert [row["instance"] for row in rows] == list(BENCHMARK_INSTANCES)
    assert all(row["acceptance_band_pct"] >= row["archived_ga_error_pct"] for row in rows)
    # V5/V6 are parity gates against the archive's own bounds, and a partial gate must name what is missing.
    v5_detail = gates["V5_benchmark_best"]["detail"]
    assert "parity gate" in v5_detail.lower() and "missing:" in v5_detail
    instances = {row["instance"] for row in rows}
    for gate_id in ("V5_benchmark_best", "V6_benchmark_mean"):
        gate = gates[gate_id]
        tail = gate["detail"].split("missing: ", 1)[1]
        named = [name.strip() for name in tail.split(",") if name.strip() and name.strip() != "none"]
        assert set(named) <= instances
        if gate["status"] == "partial":
            assert named, f"{gate_id} is partial but names no missing instance"
    rendered = render_gate_status(status)
    assert "M-n200-k17" in rendered and "band" in rendered
    assert gates["V7_711_sanity"]["runs"], "the 711 candidate bundles should be present"
    assert all(run["trips"] == 7 for run in gates["V7_711_sanity"]["runs"])


def test_sweep_command_uses_the_cli_sweep_with_a_thread_budget():
    from vrptools.runner import _sweep_command

    command = _sweep_command("benchmark.json", [1000, 1001], instance="A-n32-k5", generations=None,
                             parallel_seeds=8, threads=None, build=True)
    assert "vrp-cli sweep --config config/benchmark.json" in command
    assert "--seed 1000 --seeds 2 --parallel-seeds 8" in command
    assert "--instance A-n32-k5" in command
    assert "-DVRP_ENABLE_TBB=ON" in command


def test_parallel_seed_sweep_builds_the_same_summary(tmp_path, monkeypatch):
    import subprocess
    import types

    from vrptools import results, runner

    captured: dict[str, str] = {}

    def fake_docker(*args, timeout):
        captured["command"] = " ".join(args)
        stem, label = "benchmark", "A-n32-k5"
        for seed in (1000, 1001, 1002):
            directory = runner.RESULTS_DIR / f"{stem}-{label}-{seed}"
            directory.mkdir(parents=True, exist_ok=True)
            (directory / "run.json").write_text("{}")
        return subprocess.CompletedProcess(args=[], returncode=0, stdout="", stderr="")

    def fake_load_run(directory: Path):
        seed = int(directory.name.rsplit("-", 1)[1])
        total = 800.0 + seed % 3
        return types.SimpleNamespace(
            name=directory.name, seed=seed, instance="A-n32-k5", tsp_px=500.0, total_px=total, trips=5,
            trip_lengths_px=[100.0, 100.0, 100.0, 100.0, 100.0], evaluations=1234, wall_ms=10.0,
            limit_violations=[],
        )

    monkeypatch.setattr(runner, "_docker", fake_docker)
    monkeypatch.setattr(results, "load_run", fake_load_run)
    monkeypatch.setattr(runner, "RESULTS_DIR", tmp_path)

    summary = runner.sweep(config="benchmark.json", seeds=[1000, 1001, 1002], instance="A-n32-k5",
                           parallel_seeds=6)

    assert "vrp-cli sweep" in captured["command"]
    assert "--parallel-seeds 6" in captured["command"]
    assert summary["parallel_seeds"] == 6
    assert summary["run_directories"] == ["benchmark-A-n32-k5-1000", "benchmark-A-n32-k5-1001",
                                          "benchmark-A-n32-k5-1002"]
    assert summary["statistics"]["count"] == 3
    assert summary["statistics"]["total_px_min"] == 800.0
    assert summary["statistics"]["total_px_max"] == 802.0
    assert (tmp_path / "benchmark-A-n32-k5-sweep" / "summary.json").is_file()


def test_parallel_seed_sweep_fails_loudly_when_a_bundle_is_missing(tmp_path, monkeypatch):
    import subprocess

    from vrptools import runner

    monkeypatch.setattr(runner, "_docker",
                        lambda *args, timeout: subprocess.CompletedProcess(args=[], returncode=0,
                                                                           stdout="", stderr=""))
    monkeypatch.setattr(runner, "RESULTS_DIR", tmp_path)

    with pytest.raises(RuntimeError, match="produced no run.json"):
        runner.sweep(config="smoke.json", seeds=[7, 8], instance="711", parallel_seeds=4)
