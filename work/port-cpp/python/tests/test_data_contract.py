"""V0/V2 data-contract tests against the frozen data set."""
import csv
import json
from pathlib import Path

import numpy as np
import pytest

from vrptools.paths import DATA_DIR, MAP_HEIGHT, MAP_WIDTH, NO_NODES
from vrptools.validate import _read_matrix, validate


def test_frozen_files_exist():
    for name in ("instance.csv", "store_to_node.csv", "road_nodes.csv", "road_edges.csv",
                 "distance_matrix.csv", "instance_meta.json", "validation_report.json"):
        assert (DATA_DIR / name).is_file(), f"missing {name}"


def test_validation_report_ok():
    report = json.loads((DATA_DIR / "validation_report.json").read_text())
    assert report["ok"], report["errors"]


def test_validate_returns_no_errors():
    assert validate(write_report=False)["ok"]


def test_instance_shape_and_depot():
    rows = list(csv.DictReader((DATA_DIR / "instance.csv").open()))
    assert len(rows) == NO_NODES
    assert rows[0]["role"] == "depot"
    assert int(rows[0]["demand"]) == 0
    assert (int(rows[0]["row_px"]), int(rows[0]["col_px"])) == (1829, 2757)
    assert all(int(r["row_px"]) < MAP_HEIGHT and int(r["col_px"]) < MAP_WIDTH for r in rows)
    assert sum(int(r["demand"]) for r in rows) == 3200


def test_store_to_node_depot_maps_to_legacy_source_node():
    rows = list(csv.DictReader((DATA_DIR / "store_to_node.csv").open()))
    assert rows[0]["store_id"] == "0"
    assert rows[0]["skeleton_node_id"] == "2437"


def test_distance_matrix_is_symmetric_and_nonzero():
    matrix = _read_matrix(DATA_DIR / "distance_matrix.csv")
    assert matrix.shape == (NO_NODES, NO_NODES)
    assert np.array_equal(matrix, matrix.T)
    off = matrix[np.triu_indices(NO_NODES, 1)]
    assert (off > 0).all()
    # values recorded during the archive audit
    assert off.min() == 15
    assert off.max() == 3661
