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
                "decision_required": "which configuration is the parity reference (see concept §12)",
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
