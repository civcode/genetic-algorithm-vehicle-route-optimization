"""Calibration and operating-time model tests.

The calibration is derived from published numbers, so the tests feed the same equations synthetic published
data and check that the module recovers the scale and the stop counts it was built from.
"""
from __future__ import annotations

import pytest

from vrptools import calibrate
from vrptools.compare import eleven_total_band_px

K1, K2 = calibrate.K1_HOURS_PER_PX, calibrate.K2_HOURS_PER_STOP


def synthetic_table(*, px_per_km: float, stores_per_trip: int) -> tuple[list[float], list[float]]:
    trip_km = [10.01, 15.47, 9.48, 20.25, 11.61, 9.71, 16.45]
    hours = [km * px_per_km * K1 + stores_per_trip * K2 for km in trip_km]
    return trip_km, [round(value, 2) for value in hours]


def test_regression_recovers_the_scale_and_the_stop_term():
    trip_km, trip_hours = synthetic_table(px_per_km=470.0, stores_per_trip=27)
    regression = calibrate.hours_regression(trip_km, trip_hours)

    assert regression["slope_hours_per_km"] == pytest.approx(0.4701, abs=1e-3)   # 470 px/km * 0.001 h/px
    assert regression["r_squared"] > 0.999
    assert regression["intercept_hours"] == pytest.approx(0.27, abs=0.02)        # 27 stops * 0.01 h

    decoded = calibrate.decode_regression(regression, total_stores=7 * 27, trips=7)
    assert decoded["distance_term_px_per_km"] == pytest.approx(470.1, abs=2.0)
    assert decoded["stops_per_trip_implied_by_intercept"] == pytest.approx(27.0, abs=1.0)
    assert abs(decoded["agreement_pct"]) < 1.0


def test_integer_stop_fit_accepts_the_matching_convention_only():
    trip_km, trip_hours = synthetic_table(px_per_km=470.0, stores_per_trip=27)
    fit = calibrate.integer_stop_fit(trip_km=trip_km, trip_hours=trip_hours, total_stores=7 * 27)

    stores_only = fit["best_by_convention"]["stores_only"]
    assert stores_only is not None
    assert stores_only["stops_total"] == 7 * 27
    assert stores_only["max_residual_h"] <= fit["tolerance_h"]
    assert stores_only["px_per_km"] == 470.0


def test_band_conversion_is_monotonic_in_distance():
    band = calibrate.published_band_px(px_per_km=470.0)
    km = band["test_run_totals_km"]
    px = band["test_run_totals_px"]
    assert px == sorted(px)
    assert min(px) == round(min(km) * 470.0, 1)
    assert max(px) == round(max(km) * 470.0, 1)
    assert band["spread_pct"] > 0.0


def test_gate_band_follows_the_calibration_artifact():
    summary = calibrate.calibrate()
    low, high = eleven_total_band_px()
    assert (low, high) == (summary["v7_band_px"]["min_px"], summary["v7_band_px"]["max_px"])

    check = summary["authoritative_run_check"]
    if check.get("status") == "ok":
        assert check["stores_total"] == 188
        assert check["total_px"] > 0
        # The port and the presentation must agree on hours per kilometre to within the calibration spread.
        assert abs(check["port_hours_per_km"]["mean"] / check["published_hours_per_km"]["mean"] - 1.0) < 0.03
