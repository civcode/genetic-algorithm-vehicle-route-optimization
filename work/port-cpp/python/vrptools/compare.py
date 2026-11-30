"""Compare a C++ run against the published legacy numbers and the gate bands (V5, V7).

The published values come from reference/published_results.json, which is the transcription of the final
presentation's result slides. Pixel costs are compared in pixels; the km figures are derived with the
frozen calibration PX_PER_KM and are only used for the presentation-facing columns.
"""
from __future__ import annotations

import json
from pathlib import Path

from .paths import PX_PER_KM, REFERENCE_DIR
from .results import RunResult, px_to_km

# Gate V7 band for the 7-Eleven total tour cost, derived in docs/OPTIMIZATION_OBJECTIVE.md from the
# published 92.98 km result plus the five test-run totals (43.7 - 45.2 kpx).
ELEVEN_TOTAL_BAND_PX = (43_700.0, 45_200.0)
ELEVEN_TRIPS = 7


def published() -> dict:
    return json.loads((REFERENCE_DIR / "published_results.json").read_text())


def _band(value: float, low: float, high: float) -> str:
    if low <= value <= high:
        return "inside"
    return "outside"


def compare_eleven(run: RunResult) -> dict:
    """7-Eleven comparison against the published TSP tour, VRP total and trip structure."""
    reference = published()["eleven_results"]
    tsp_px = float(reference["tsp"]["optimal_tour_px"])
    total_km = float(reference["vrp"]["total_km"])
    total_px = total_km * PX_PER_KM
    published_trips = [float(value) for value in reference["vrp"]["trip_km"]]

    ours_total = run.total_px
    low, high = ELEVEN_TOTAL_BAND_PX
    return {
        "gate": "V7",
        "instance": run.instance,
        "seed": run.seed,
        "tsp": {
            "published_px": tsp_px,
            "ours_px": run.tsp_px,
            "delta_px": run.tsp_px - tsp_px,
            "relative_pct": 100.0 * (run.tsp_px - tsp_px) / tsp_px,
        },
        "vrp": {
            "published_total_px": total_px,
            "published_total_km": total_km,
            "ours_total_px": ours_total,
            "ours_total_km": px_to_km(ours_total),
            "delta_px": ours_total - total_px,
            "relative_pct": 100.0 * (ours_total - total_px) / total_px,
            "gate_band_px": [low, high],
            "band_status": _band(ours_total, low, high),
            "published_trips": ELEVEN_TRIPS,
            "ours_trips": run.trips,
            "trip_count_match": run.trips == ELEVEN_TRIPS,
            "published_trip_km": published_trips,
            "ours_trip_km": run.trip_lengths_km,
            # Trip identity is not recoverable from the archive, so the comparison is on the sorted
            # distribution of trip lengths rather than on individual routes.
            "published_trip_km_sorted": sorted(published_trips),
            "ours_trip_km_sorted": sorted(run.trip_lengths_km),
            "sorted_trip_abs_diff_km": sum(
                abs(a - b) for a, b in zip(sorted(published_trips), sorted(run.trip_lengths_km))
            ),
        },
        "limit_violations": run.limit_violations,
    }


def compare_benchmarks(run: RunResult) -> dict | None:
    """Benchmark comparison (V5): our cost against the AUGER optimum and the archived GA result."""
    entry = next(
        (item for item in published()["benchmark_results"]["instances"] if item["name"] == run.instance),
        None,
    )
    if entry is None:
        return None

    optimum = float(entry["optimal"])
    archived_ga = float(entry["ga"])
    ours = run.total_px
    variance = published()["benchmark_results"]["ga_variance_by_run_set"].get(run.instance)
    return {
        "gate": "V5",
        "instance": run.instance,
        "seed": run.seed,
        "optimum": optimum,
        "archived_ga": archived_ga,
        "ours": ours,
        "error_vs_optimum_pct": 100.0 * (ours - optimum) / optimum,
        "archived_error_vs_optimum_pct": float(entry["ga_relative_error_pct"]),
        "delta_vs_archived_ga": ours - archived_ga,
        "archived_variance": variance,
        # V5 acceptance in work/port-cpp/roadmap.md: within the archived GA's stated error band plus the
        # run-to-run variance of that band.
        "acceptance_error_pct": float(entry["ga_relative_error_pct"]) + 2.0 * (
            (variance ** 0.5) if variance else 0.0
        ),
        "passes_v5": 100.0 * (ours - optimum) / optimum
        <= float(entry["ga_relative_error_pct"]) + 2.0 * ((variance ** 0.5) if variance else 0.0),
        "units": "cost unit of the instance matrix (AUGER coordinate scale, not map pixels)",
    }


def compare_run(run: RunResult, write: bool = True) -> dict:
    report: dict = {
        "schema_version": 1,
        "run": run.name,
        "config": run.config_name,
        "backend": run.backend,
        "seed": run.seed,
        "evaluations": run.evaluations,
        "wall_ms": run.wall_ms,
        "calibration_px_per_km": PX_PER_KM,
    }
    if run.instance == "711":
        report["eleven"] = compare_eleven(run)
    else:
        benchmarks = compare_benchmarks(run)
        if benchmarks is not None:
            report["benchmarks"] = benchmarks
    if write:
        (run.directory / "compare.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def render_compare(report: dict) -> str:
    lines = [f"compare: {report['run']} (seed {report['seed']})"]
    if "eleven" in report:
        eleven = report["eleven"]
        tsp, vrp = eleven["tsp"], eleven["vrp"]
        lines.append(
            f"  TSP     : ours {tsp['ours_px']:.0f} px vs published {tsp['published_px']:.0f} px "
            f"({tsp['relative_pct']:+.1f} %)"
        )
        lines.append(
            f"  VRP     : ours {vrp['ours_total_px']:.0f} px ({vrp['ours_total_km']:.2f} km) vs "
            f"published {vrp['published_total_px']:.0f} px ({vrp['published_total_km']:.2f} km), "
            f"{vrp['relative_pct']:+.1f} %"
        )
        lines.append(
            f"  V7 band : {vrp['gate_band_px'][0]:.0f}-{vrp['gate_band_px'][1]:.0f} px -> "
            f"{vrp['band_status']}; trips {vrp['ours_trips']} vs {vrp['published_trips']} "
            f"({'match' if vrp['trip_count_match'] else 'MISMATCH'})"
        )
        lines.append(
            f"  trips km: ours {', '.join(f'{value:.2f}' for value in vrp['ours_trip_km_sorted'])} "
            f"vs published {', '.join(f'{value:.2f}' for value in vrp['published_trip_km_sorted'])}"
        )
    if "benchmarks" in report:
        entry = report["benchmarks"]
        lines.append(
            f"  {entry['instance']}: ours {entry['ours']:.2f} vs optimum {entry['optimum']:.2f} "
            f"({entry['error_vs_optimum_pct']:+.2f} %), archived GA {entry['archived_ga']:.2f} "
            f"({entry['archived_error_vs_optimum_pct']:+.2f} %) -> V5 "
            f"{'PASS' if entry['passes_v5'] else 'FAIL'}"
        )
    return "\n".join(lines)
