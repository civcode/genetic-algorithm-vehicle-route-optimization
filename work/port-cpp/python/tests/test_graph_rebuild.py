"""V1/V2 graph tests: rebuilt distances must reproduce the legacy golden tree."""
import json

from vrptools.legacy import load_optpath
from vrptools.paths import REFERENCE_DIR
from vrptools.rebuild import rebuild


def test_rebuild_report_ok():
    report = rebuild(write_report=False)
    assert report["ok"], json.dumps(report, indent=2)


def test_v1_tree_matches_legacy_exactly():
    v1 = rebuild(write_report=False)["v1_single_source_tree"]
    assert v1["max_abs_diff_px"] < 1e-6
    assert v1["predecessor_agreement"] > 0.999
    assert v1["unreachable_python"] == v1["unreachable_legacy"] == 39


def test_v2_matrix_within_legacy_rounding():
    v2 = rebuild(write_report=False)["v2_pairwise_matrix"]
    assert v2["max_abs_diff_px"] <= 1.0
    assert v2["share_within_1_px"] == 1.0


def test_frozen_optpath_matches_legacy_loader():
    rows = list((REFERENCE_DIR / "optpath_min_length.csv").open())[1:]
    legacy, _ = load_optpath()
    assert len(rows) == legacy.size
    for line, expected in zip(rows, legacy):
        assert abs(float(line.split(",")[1]) - float(expected)) < 1e-6
