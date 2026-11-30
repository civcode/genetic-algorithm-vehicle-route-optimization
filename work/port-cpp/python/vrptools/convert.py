"""Convert the legacy MATLAB workspace into frozen plain-text data contracts."""
from __future__ import annotations

import csv
import json
from pathlib import Path

import numpy as np

from .legacy import (
    extract_matlab_config,
    load_instance,
    load_shortest_path_matrix,
    load_skeleton,
    map_meta,
)
from .paths import DATA_DIR, legacy_vrp_dir


def _write_csv(path: Path, header: list[str], rows: list[list]) -> None:
    with path.open("w", newline="") as fh:
        writer = csv.writer(fh)
        writer.writerow(header)
        writer.writerows(rows)


def convert() -> dict:
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    inst = load_instance()
    skeleton = load_skeleton()
    matrix = load_shortest_path_matrix()

    _write_csv(
        DATA_DIR / "instance.csv",
        ["id", "role", "row_px", "col_px", "demand"],
        [[i, inst.roles[i], int(inst.rows[i, 0]), int(inst.rows[i, 1]), int(inst.demand[i])]
         for i in range(inst.rows.shape[0])],
    )
    _write_csv(
        DATA_DIR / "store_to_node.csv",
        ["store_id", "skeleton_node_id"],
        [[i, int(inst.mapping[i])] for i in range(inst.mapping.size)],
    )
    _write_csv(
        DATA_DIR / "road_nodes.csv",
        ["node_id", "row_px", "col_px"],
        [[i + 1, int(skeleton.nodes[i, 0]), int(skeleton.nodes[i, 1])]
         for i in range(skeleton.nodes.shape[0])],
    )
    _write_csv(
        DATA_DIR / "road_edges.csv",
        ["u", "v", "length_px"],
        [[u, v, f"{d:.6f}"] for u, v, d in skeleton.edges],
    )
    _write_csv(
        DATA_DIR / "distance_matrix.csv",
        [""] + [str(i) for i in range(matrix.shape[1])],
        [[i] + [int(v) for v in matrix[i]] for i in range(matrix.shape[0])],
    )

    meta = {
        "schema_version": 1,
        "node_count": int(matrix.shape[0]),
        "skeleton_node_count": int(skeleton.nodes.shape[0]),
        "road_edge_count": len(skeleton.edges),
        "depot_id": 0,
        "depot_row_px": int(inst.rows[0, 0]),
        "depot_col_px": int(inst.rows[0, 1]),
        "capacity": inst.capacity,
        "fleet_hint_from_legacy": inst.fleet_hint,
        "total_demand": inst.total_demand,
        "index_convention": "0-based, depot id 0, stores 1..188",
        "coordinate_convention": "row_px, col_px (image row first)",
        "cost_unit": "map pixel",
        "distance_matrix_note": (
            "stored legacy matrix (uint16, rounded); internal computation must use double "
            "arithmetic from full-precision edge weights"
        ),
        "edge_weight_precision": "6 decimals in road_edges.csv; recompute hypot(row,col) for exact parity",
        "map": map_meta(),
        "legacy_sources": inst.sources,
        "legacy_graph_source": skeleton.source,
        "legacy_config_from_code": extract_matlab_config(legacy_vrp_dir() / "xMain_tests_711.m"),
    }
    (DATA_DIR / "instance_meta.json").write_text(json.dumps(meta, indent=2) + "\n")
    return meta
