"""Units, calibration and the archived operating-time model.

The archive publishes exactly one pixel/kilometre pair - the TSP tour, 67.2 km and 31 592 px - so that pair
is the calibration anchor. Everything else measured in pixels (route costs, trip lengths) is a map distance,
and any kilometre figure is a consequence of this anchor.

The operating-time model is a separate question. `extractVRP_Solution.m` reports

    tourDuration(i) = tourDistances(i) * k1 + length(trip_i) * k2

with k1 = 0.001 h/px and k2 = 0.01 h/stop (xMain_tests_711.m lines 41-43). The presentation also publishes
per-trip lengths and operating hours, which gives a second, independent handle on the scale:

    hours / km  =  k1 * px_per_km + k2 * (stores / km)

The second term is a free knob - the per-trip store counts are not published - so the hours cannot pin the
scale on their own. What they can do is bound it: every plausible store density puts the time-model scale
within about 2 % of the TSP anchor, which is the useful result, and the operating-time model is then
consistent with the published table instead of merely asserted.
"""
from __future__ import annotations

import json
from pathlib import Path
from typing import Any

from .compare import published
from .paths import REFERENCE_DIR, RESULTS_DIR

ANCHOR_TSP_KM = 67.2
ANCHOR_TSP_PX = 31592.0

# k1/k2 from xMain_tests_711.m lines 41-43.
K1_HOURS_PER_PX = 0.001
K2_HOURS_PER_STOP = 0.01

# Published lengths carry two decimals (±0.005 km ≈ ±2.4 px ≈ ±0.0024 h) and hours two decimals
# (±0.005 h), so a per-trip residual below this is indistinguishable from presentation rounding.
ROUNDING_TOLERANCE_H = 0.008


def anchor_px_per_km() -> dict[str, Any]:
    scale = ANCHOR_TSP_PX / ANCHOR_TSP_KM
    return {
        "px_per_km": round(scale, 4),
        "source": "final presentation: optimal TSP tour 67.2 km = 31 592 px (the only px/km pair in the archive)",
        "implied_speed_km_per_h": round(1.0 / (K1_HOURS_PER_PX * scale), 4),
    }


def hours_regression(trip_km: list[float], trip_hours: list[float]) -> dict[str, Any]:
    """Least-squares fit of the published operating hours on the published trip lengths."""
    n = len(trip_km)
    mean_km = sum(trip_km) / n
    mean_h = sum(trip_hours) / n
    sxx = sum((km - mean_km) ** 2 for km in trip_km)
    sxy = sum((km - mean_km) * (h - mean_h) for km, h in zip(trip_km, trip_hours))
    slope = sxy / sxx
    intercept = mean_h - slope * mean_km
    ss_tot = sum((h - mean_h) ** 2 for h in trip_hours)
    ss_res = sum((h - (slope * km + intercept)) ** 2 for km, h in zip(trip_km, trip_hours))
    return {
        "slope_hours_per_km": round(slope, 5),
        "intercept_hours": round(intercept, 5),
        "r_squared": round(1.0 - ss_res / ss_tot, 5),
        "hours_total": round(sum(trip_hours), 3),
        "km_total": round(sum(trip_km), 3),
        "hours_per_km_total": round(sum(trip_hours) / sum(trip_km), 5),
        "reading": "the published table is hours = slope * km + intercept, and the two terms separate cleanly",
    }


def decode_regression(regression: dict[str, Any], *, total_stores: int, trips: int) -> dict[str, Any]:
    """Read the fitted hours table back through k1 and k2.

    The slope is the distance term, so slope / k1 is a px/km estimate. The intercept is the per-trip stop
    term, so intercept / k2 is the average number of stops per trip. Both come out where the archive says
    they should, which is the strongest evidence in this file that the operating-time model is the one the
    published table actually used.
    """
    stops_implied = regression["intercept_hours"] / K2_HOURS_PER_STOP
    stops_published = total_stores / trips
    return {
        "distance_term_px_per_km": round(regression["slope_hours_per_km"] / K1_HOURS_PER_PX, 2),
        "stops_per_trip_implied_by_intercept": round(stops_implied, 2),
        "stops_per_trip_published": round(stops_published, 2),
        "agreement_pct": round(100.0 * (stops_implied / stops_published - 1.0), 2),
        "reading": f"slope / k1 = {regression['slope_hours_per_km'] / K1_HOURS_PER_PX:.1f} px/km and "
                   f"intercept / k2 = {stops_implied:.1f} stops per trip against {stops_published:.1f} "
                   f"published stores per trip",
    }


def implied_scale_family(*, hours_per_km: float, densities: tuple[float, ...] = (1.0, 1.5, 2.0, 2.022, 2.5, 3.0)) -> list[dict[str, Any]]:
    """px_per_km implied by the published hours for a range of store densities.

    hours/km = k1 * px_per_km + k2 * density  ->  px_per_km = (hours/km - k2 * density) / k1
    """
    rows = []
    for density in densities:
        rows.append({
            "stops_per_km": density,
            "px_per_km": round((hours_per_km - K2_HOURS_PER_STOP * density) / K1_HOURS_PER_PX, 2),
        })
    return rows


def uniform_density_consistency(*, px_per_km: float, total_stores: int, total_km: float,
                                hours_per_km: float) -> dict[str, Any]:
    density = total_stores / total_km
    predicted = K1_HOURS_PER_PX * px_per_km + K2_HOURS_PER_STOP * density
    return {
        "stores": total_stores,
        "total_km": total_km,
        "stops_per_km": round(density, 4),
        "predicted_hours_per_km": round(predicted, 5),
        "published_hours_per_km": round(hours_per_km, 5),
        "deviation_pct": round(100.0 * (predicted / hours_per_km - 1.0), 2),
        "reading": "with the adopted scale and stores spread evenly over the served distance, the archived "
                   "time model reproduces the published operating hours within a couple of percent",
    }


def integer_stop_fit(
    *,
    trip_km: list[float],
    trip_hours: list[float],
    total_stores: int,
    grid: tuple[float, float, float] = (400.0, 560.0, 0.05),
) -> dict[str, Any]:
    """Constrained integer check on the same equation.

    For each candidate scale the per-trip stop count is forced to an integer and the totals are required to
    match either reading of the archived code: the plain store count, or `length(trip_i)`, which counts the
    leading depot entry as an extra stop. It is a consistency check, not a measurement: k2 = 0.01 h per stop
    is coarse enough that many (scale, stop-count) pairs reproduce the published hours, so a single hit does
    not determine the scale. It does say the published table is not internally contradictory.
    """
    trips = len(trip_km)
    conventions = {"stores_only": total_stores, "depot_counted": total_stores + trips}
    best_by_convention: dict[str, dict[str, Any] | None] = {name: None for name in conventions}
    hits_by_convention: dict[str, list[float]] = {name: [] for name in conventions}
    best_any: dict[str, Any] | None = None

    steps = int((grid[1] - grid[0]) / grid[2]) + 1
    for index in range(steps):
        scale = grid[0] + index * grid[2]
        stops = [int(round((hours - K1_HOURS_PER_PX * scale * km) / K2_HOURS_PER_STOP))
                 for km, hours in zip(trip_km, trip_hours)]
        residual = max(abs(hours - K1_HOURS_PER_PX * km * scale - K2_HOURS_PER_STOP * stop)
                       for km, hours, stop in zip(trip_km, trip_hours, stops))
        record = {
            "px_per_km": round(scale, 2),
            "max_residual_h": round(residual, 6),
            "stops_per_trip": stops,
            "stops_total": sum(stops),
        }
        if best_any is None or residual < best_any["max_residual_h"]:
            best_any = record
        for name, expected in conventions.items():
            if sum(stops) != expected:
                continue
            hits_by_convention[name].append(round(scale, 2))
            if best_by_convention[name] is None or residual < best_by_convention[name]["max_residual_h"]:
                best_by_convention[name] = dict(record, convention=name)

    return {
        "best_by_convention": best_by_convention,
        "scales_per_convention": hits_by_convention,
        "best_fit_unconstrained": best_any,
        "grid": {"start": grid[0], "stop": grid[1], "step": grid[2]},
        "tolerance_h": ROUNDING_TOLERANCE_H,
        "caveat": "k2 is 0.01 h per stop while a trip is 5-10 h, so the stop term is a coarse knob: an exact "
                  "integer match pins the scale only when the store counts are already known. Treat this as a "
                  "consistency check on the published table, not as a second calibration.",
    }


def published_band_px(*, px_per_km: float) -> dict[str, Any]:
    """Gate V7 band derived from the presentation's reported test runs, not from a chosen margin."""
    totals = published()["eleven_results"]["vrp"]["test_run_totals_km"]
    values = sorted(total * px_per_km for total in totals)
    return {
        "test_run_totals_km": totals,
        "test_run_totals_px": [round(value, 1) for value in values],
        "min_px": round(values[0], 1),
        "max_px": round(values[-1], 1),
        "mean_px": round(sum(values) / len(values), 1),
        "spread_pct": round(100.0 * (values[-1] / values[0] - 1.0), 2),
        "source": "final presentation slide 27: five reported 711 test runs, 92.88 - 95.985 km",
        "reading": "the archived GA itself varies by about 3 % run to run on 711, which is a wider band than "
                   "any solver-tolerance margin we would invent",
    }


def authoritative_run_check(*, px_per_km: float, run_directory: str = "reference-parity_full-20090614") -> dict[str, Any]:
    """Compare the port's own trip table with the published one in the units the presentation used."""
    path = RESULTS_DIR / run_directory / "solution.json"
    if not path.is_file():
        return {"status": "missing", "path": str(path)}
    solution = json.loads(path.read_text())
    rows = []
    for route in solution["routes"]:
        km = route["tour_distance_px"] / px_per_km
        hours_stores_only = route["tour_distance_px"] * K1_HOURS_PER_PX + route["stores"] * K2_HOURS_PER_STOP
        hours_depot = hours_stores_only + K2_HOURS_PER_STOP
        rows.append({
            "stores": route["stores"],
            "tour_distance_px": route["tour_distance_px"],
            "tour_distance_km": round(km, 3),
            "operating_time_h_port": route["operating_time_h"],
            "operating_time_h_depot_counted": round(hours_depot, 3),
            "hours_per_km": round(hours_depot / km, 4),
        })
    table = published()["eleven_results"]["vrp"]
    published_hours = table["trip_operating_hours"]
    published_km = table["trip_km"]
    return {
        "status": "ok",
        "run": run_directory,
        "trips": rows,
        "total_px": solution["total_px"],
        "total_km": round(solution["total_px"] / px_per_km, 3),
        "stores_total": sum(row["stores"] for row in rows),
        "published_hours_total": round(sum(published_hours), 2),
        "port_hours_total": round(sum(row["operating_time_h_depot_counted"] for row in rows), 3),
        "published_hours_per_km": {
            "min": round(min(h / km for h, km in zip(published_hours, published_km)), 4),
            "max": round(max(h / km for h, km in zip(published_hours, published_km)), 4),
            "mean": round(sum(published_hours) / sum(published_km), 4),
        },
        "port_hours_per_km": {
            "min": round(min(row["hours_per_km"] for row in rows), 4),
            "max": round(max(row["hours_per_km"] for row in rows), 4),
            "mean": round(sum(row["operating_time_h_depot_counted"] for row in rows)
                          / sum(row["tour_distance_km"] for row in rows), 4),
        },
    }


def calibrate(*, total_stores: int = 188) -> dict[str, Any]:
    anchor = anchor_px_per_km()
    table = published()["eleven_results"]["vrp"]
    trip_km = table["trip_km"]
    trip_hours = table["trip_operating_hours"]
    total_km = table["total_km"]

    regression = hours_regression(trip_km, trip_hours)
    decoded = decode_regression(regression, total_stores=total_stores, trips=table["trips"])
    hours_per_km = sum(trip_hours) / sum(trip_km)
    fit = integer_stop_fit(trip_km=trip_km, trip_hours=trip_hours, total_stores=total_stores)
    consistency = uniform_density_consistency(px_per_km=anchor["px_per_km"], total_stores=total_stores,
                                              total_km=total_km, hours_per_km=hours_per_km)
    family = implied_scale_family(hours_per_km=hours_per_km)
    scales = [row["px_per_km"] for row in family]
    band = published_band_px(px_per_km=anchor["px_per_km"])
    check = authoritative_run_check(px_per_km=anchor["px_per_km"])

    return {
        "schema_version": 1,
        "px_per_km": {
            "adopted": anchor["px_per_km"],
            "adopted_source": anchor["source"],
            "implied_speed_km_per_h_at_adopted": anchor["implied_speed_km_per_h"],
            "time_model_scale_family": family,
            "time_model_scale_range_px_per_km": [min(scales), max(scales)],
            "time_model_agreement_pct": round(100.0 * (min(scales) / anchor["px_per_km"] - 1.0), 2),
            "time_model_fit": fit,
            "uncertainty_note": "the only published px/km pair is the TSP anchor; the operating-hours table "
                                "agrees with it within a couple of percent for any plausible store density, so "
                                "kilometre figures in this project carry roughly a 2 % calibration uncertainty",
        },
        "operating_time_model": {
            "archived_formula": "tourDuration(i) = tourDistances(i)*k1 + length(trip_i)*k2",
            "formula_source": "legacy/matlab/final_711_vrp/extractVRP_Solution.m line 34",
            "k1_hours_per_px": K1_HOURS_PER_PX,
            "k2_hours_per_stop": K2_HOURS_PER_STOP,
            "constants_source": "legacy/matlab/final_711_vrp/xMain_tests_711.m lines 41-43 (T = 8, k1 = 0.001, "
                                "k2 = 0.01)",
            "archived_stop_count": "length(trip_i) counts the leading depot entry, so the archived report adds "
                                   "one stop per trip; the port reports stores only and records both readings",
            "feasibility_use": "splittingAlgorithmExtended.m tests cost*k1 < T only - k2 never enters "
                               "feasibility, and the archived GA fitness path uses the capacity-only splitter",
            "active_in_ga": False,
            "hours_regression": regression,
            "regression_decoded": decoded,
            "uniform_density_consistency": consistency,
        },
        "v7_band_px": band,
        "authoritative_run_check": check,
    }


def write_calibration(path: Path | None = None) -> Path:
    path = path or REFERENCE_DIR / "calibration.json"
    path.write_text(json.dumps(calibrate(), indent=2) + "\n")
    return path


def render_calibration(summary: dict[str, Any]) -> str:
    px = summary["px_per_km"]
    model = summary["operating_time_model"]
    consistency = model["uniform_density_consistency"]
    band = summary["v7_band_px"]
    low, high = px["time_model_scale_range_px_per_km"]

    lines = [
        f"adopted px_per_km        : {px['adopted']:.2f}  ({px['implied_speed_km_per_h_at_adopted']:.2f} km/h "
        f"effective at k1)",
        f"hours fit on published   : {model['hours_regression']['slope_hours_per_km']:.4f} h/km "
        f"(intercept {model['hours_regression']['intercept_hours']:+.3f} h, "
        f"R^2 {model['hours_regression']['r_squared']:.4f})",
        f"regression decoded       : slope/k1 = {model['regression_decoded']['distance_term_px_per_km']:.1f} px/km, "
        f"intercept/k2 = {model['regression_decoded']['stops_per_trip_implied_by_intercept']:.1f} stops per trip "
        f"(published {model['regression_decoded']['stops_per_trip_published']:.1f}, "
        f"{model['regression_decoded']['agreement_pct']:+.2f} %)",
        f"time-model scale band    : {low:.1f} - {high:.1f} px/km over 1-3 stops/km "
        f"({px['time_model_agreement_pct']:+.2f} % floor vs the anchor)",
        f"uniform density check    : {consistency['predicted_hours_per_km']:.4f} h/km predicted vs "
        f"{consistency['published_hours_per_km']:.4f} published ({consistency['deviation_pct']:+.2f} %)",
    ]
    best = px["time_model_fit"]["best_by_convention"]["stores_only"]
    if best:
        lines.append(f"integer stop fit           : {best['px_per_km']:.2f} px/km, stores {best['stops_per_trip']} "
                     f"(total {best['stops_total']}, max residual {best['max_residual_h']:.4f} h) - consistency "
                     f"check only")
    lines.append(f"gate V7 band from runs     : {band['min_px']:.0f} - {band['max_px']:.0f} px "
                 f"(mean {band['mean_px']:.0f}, spread {band['spread_pct']:.2f} %)")
    check = summary["authoritative_run_check"]
    if check.get("status") == "ok":
        lines.append(f"authoritative run          : {check['total_px']:.0f} px = {check['total_km']:.2f} km, "
                     f"{len(check['trips'])} trips, {check['stores_total']} stores")
        lines.append(f"  hours/km published       : {check['published_hours_per_km']['mean']:.4f} "
                     f"({check['published_hours_per_km']['min']:.4f} - {check['published_hours_per_km']['max']:.4f})")
        lines.append(f"  hours/km port            : {check['port_hours_per_km']['mean']:.4f} "
                     f"({check['port_hours_per_km']['min']:.4f} - {check['port_hours_per_km']['max']:.4f})")
    return "\n".join(lines)
