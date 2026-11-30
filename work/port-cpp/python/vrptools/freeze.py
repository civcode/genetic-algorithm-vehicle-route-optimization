"""Freeze golden values and expected bands into reference/ (gate evidence)."""
from __future__ import annotations

import json

import numpy as np

from .legacy import extract_matlab_config, load_benchmarks, load_optpath, load_skeleton, legacy_vrp_dir
from .paths import REFERENCE_DIR

# Numbers transcribed from the final presentation (exports/ppt_final/...md), kept as evidence bands.
DECK_BENCHMARK_RESULTS = {
    "source": "final presentation, Benchmark Data slide (p24) and Algorithm Selection slide (p25-26)",
    "instances": [
        {"name": "A-n32-k5", "customers": 31, "vehicles": 5, "optimal": 787.08, "sa": 812.4, "ga": 787.25, "ga_relative_error_pct": 0.02},
        {"name": "B-n39-k5", "customers": 38, "vehicles": 5, "optimal": 553.27, "sa": 620.8, "ga": 556.46, "ga_relative_error_pct": 0.58},
        {"name": "A-n45-k6", "customers": 44, "vehicles": 6, "optimal": 944.8, "sa": 976.4, "ga": 960.83, "ga_relative_error_pct": 1.69},
        {"name": "A-n80-k10", "customers": 79, "vehicles": 10, "optimal": 1766.5, "sa": 1954.4, "ga": 1811.36, "ga_relative_error_pct": 2.54},
        {"name": "F-n135-k7", "customers": 134, "vehicles": 7, "optimal": 1170.7, "sa": 1373.8, "ga": 1233.06, "ga_relative_error_pct": 5.32},
        {"name": "M-n200-k17", "customers": 199, "vehicles": 17, "optimal": 1373.0, "sa": 1733.6, "ga": 1384.7, "ga_relative_error_pct": 0.85},
    ],
    "ga_variance_by_run_set": {
        "A-n32-k5": 0.0979,
        "B-n39-k5": 10.6563,
        "A-n45-k6": 50.1965,
        "A-n80-k10": 114.653,
    },
    "sa_hyperparameters": {"initial_temperature": 1000, "final_temperature": 0.1, "cooling_schedule": "0.99**k"},
    "note": "no SA implementation exists in the archive; SA rows are documentation only",
}

PARITY_REFERENCE_DECISION = {
    "decided_utc": "2026-11-30",
    "authoritative": "cpp/config/parity_full.json",
    "authoritative_budgets": {"tsp": 250000, "vrp": 400000, "trips": 5000},
    "decision": (
        "parity_full is the authoritative 7-Eleven parity reference: the archived code's own crossover, "
        "mutation, ticket, elitism and 2-opt settings with search budgets large enough to converge. It "
        "reproduces both published figures (tour 31263 px against 31592 px, total 44229 px against 43712 px, "
        "7 trips), so implementation fidelity and the published result are the same claim, not competing ones."
    ),
    "variants": {
        "parity_code.json": "archived settings at the archived budgets: 46479 px, 6.3 % above the published total",
        "parity_code_big.json": "archived settings, stage 2 raised to 400000 generations: 44346 px",
        "parity_deck.json": "presentation deck budgets: 44558 px",
        "parity_code_trip2opt.json": "archived settings with 2-opt in the per-trip stage: 46003 px",
        "parity_code_two_opt.json": "archived but inactive stage-1 2-opt branch",
    },
    "finding": (
        "the archived driver script's written budgets are too small to produce the published numbers: stage 1 "
        "at 1000 generations costs ~15 ms and lands 21 % above the published tour, while the same settings at "
        "250000 generations cost ~3.6 s and land 1 % below it. The published tour could not have come from the "
        "archived budget."
    ),
}

DECK_711_RESULTS = {
    "source": "final presentation, 7-Eleven optimization result slides (p27-p30)",
    "tsp": {"optimal_tour_km": 67.2, "optimal_tour_px": 31592},
    "vrp": {
        "total_km": 92.98,
        "trips": 7,
        "trip_km": [10.01, 15.47, 9.48, 20.25, 11.61, 9.71, 16.45],
        "trip_operating_hours": [5.08, 7.60, 4.72, 9.87, 5.70, 5.00, 8.30],
        "test_run_totals_km": [92.88, 95.10, 95.01, 95.985, 94.36],
    },
    "ga_configuration": {
        "generations": [250000, 200000, 5000],
        "population_size": [20, 20, 20],
        "crossover_rate": [0.5, 0.6, 0.5],
        "swap_mutation_prob": [0.0005, 0.001, 0.0005],
        "inversion_mutation_prob": [0.07, 0.08, 0.07],
    },
}

LEGACY_TIME_MODEL = {
    "hypothesis": "operating_hours = distance_px * k1 + stores_on_trip * k2",
    "k1": 0.001,
    "k2": 0.01,
    "check": "sum(dist_km * px_per_km) * k1 + 188 * k2 ~= 45.59 h vs published 46.27 h (-1.5 %)",
    "status": "approximate; per-trip store counts implied by the table do not sum to 188 -> unresolved",
}


def freeze() -> dict:
    REFERENCE_DIR.mkdir(parents=True, exist_ok=True)

    dist, pred = load_optpath()
    skeleton = load_skeleton()
    with (REFERENCE_DIR / "optpath_min_length.csv").open("w", newline="") as fh:
        fh.write("node_id,min_path_length_px\n")
        for i, value in enumerate(dist):
            fh.write(f"{i + 1},{value if value >= 0 else -1:.6f}\n")
    with (REFERENCE_DIR / "optpath_predecessors.csv").open("w", newline="") as fh:
        fh.write("node_id,predecessor_node_id\n")
        for i, value in enumerate(pred):
            fh.write(f"{i + 1},{int(value)}\n")

    benchmarks = load_benchmarks()
    (REFERENCE_DIR / "benchmarks.json").write_text(
        json.dumps({"schema_version": 1, "instances": benchmarks}, indent=2) + "\n"
    )

    (REFERENCE_DIR / "published_results.json").write_text(
        json.dumps(
            {"schema_version": 1, "benchmark_results": DECK_BENCHMARK_RESULTS, "eleven_results": DECK_711_RESULTS,
             "legacy_time_model": LEGACY_TIME_MODEL},
            indent=2,
        ) + "\n"
    )

    code_config = extract_matlab_config(legacy_vrp_dir() / "xMain_tests_711.m")
    (REFERENCE_DIR / "config_legacy.json").write_text(
        json.dumps(
            {
                "schema_version": 1,
                "from_archived_code": code_config,
                "from_archived_benchmark_driver": extract_matlab_config(
                    legacy_vrp_dir() / "xMain_tests_benchmark2.m"
                ),
                "from_final_presentation": DECK_711_RESULTS["ga_configuration"],
                "parity_reference_decision": PARITY_REFERENCE_DECISION,
            },
            indent=2,
        ) + "\n"
    )

    graph_stats = {
        "skeleton_nodes": int(skeleton.nodes.shape[0]),
        "undirected_edges": len(skeleton.edges),
        "edge_length_px_min": round(min(d for _, _, d in skeleton.edges), 6),
        "edge_length_px_max": round(max(d for _, _, d in skeleton.edges), 6),
        "unreachable_nodes_legacy": int(sum(1 for v in dist if v < 0)),
    }
    (REFERENCE_DIR / "graph_facts.json").write_text(
        json.dumps({"schema_version": 1, **graph_stats}, indent=2) + "\n"
    )
    return graph_stats
