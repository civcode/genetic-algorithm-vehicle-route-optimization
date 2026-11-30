"""Validate the frozen data contracts: schema plus physical sanity checks."""
from __future__ import annotations

import csv
import json
from pathlib import Path

import numpy as np

from .legacy import load_instance, load_shortest_path_matrix, load_skeleton
from .paths import (
    DATA_DIR,
    DEPOT_ID,
    MAP_HEIGHT,
    MAP_WIDTH,
    MAX_SNAP_OFFSET_PX,
    NO_NODES,
    NO_SKELETON_NODES,
)


def _read_matrix(path: Path) -> np.ndarray:
    with path.open() as fh:
        rows = list(csv.reader(fh))
    return np.array([[int(v) for v in row[1:]] for row in rows[1:]], dtype=np.int64)


def validate(write_report: bool = True) -> dict:
    checks: list[dict] = []
    errors: list[str] = []

    def check(name: str, ok: bool, detail: str = "") -> None:
        checks.append({"name": name, "ok": bool(ok), "detail": detail})
        if not ok:
            errors.append(f"{name}: {detail}")

    inst = load_instance()
    skeleton = load_skeleton()
    matrix = load_shortest_path_matrix()

    check("node_count", inst.rows.shape[0] == NO_NODES, f"got {inst.rows.shape[0]}")
    check("skeleton_node_count", skeleton.nodes.shape[0] == NO_SKELETON_NODES,
          f"got {skeleton.nodes.shape[0]}")
    check("road_edges_present", len(skeleton.edges) > 0, f"{len(skeleton.edges)} edges")

    check("depot_role", inst.roles[DEPOT_ID] == "depot", inst.roles[DEPOT_ID])
    check("depot_demand_zero", inst.demand[DEPOT_ID] == 0, f"demand={inst.demand[DEPOT_ID]}")
    check("one_depot", inst.roles.count("depot") == 1, f"roles={inst.roles.count('depot')}")

    in_bounds = (inst.rows[:, 0] < MAP_HEIGHT) & (inst.rows[:, 1] < MAP_WIDTH)
    check("store_coords_in_map_bounds", bool(in_bounds.all()),
          f"out of {MAP_HEIGHT}x{MAP_WIDTH}: {int((~in_bounds).sum())}")
    node_bounds = (skeleton.nodes[:, 0] < MAP_HEIGHT) & (skeleton.nodes[:, 1] < MAP_WIDTH)
    check("skeleton_nodes_in_map_bounds", bool(node_bounds.all()),
          f"out of bounds: {int((~node_bounds).sum())}")

    check("all_store_demands_positive", bool((inst.demand[1:] > 0).all()),
          f"non-positive: {int((inst.demand[1:] <= 0).sum())}")
    check("demand_fits_declared_fleet", inst.total_demand <= inst.capacity * inst.fleet_hint,
          f"demand {inst.total_demand} vs {inst.capacity}x{inst.fleet_hint}")

    check("matrix_square", matrix.shape[0] == matrix.shape[1] == NO_NODES, str(matrix.shape))
    check("matrix_symmetric", np.array_equal(matrix, matrix.T), "")
    check("matrix_zero_diagonal", not matrix.diagonal().any(), "")
    off = matrix[np.triu_indices(NO_NODES, 1)]
    check("matrix_no_zero_offdiagonal", int((off == 0).sum()) == 0,
          f"zeros={int((off == 0).sum())}")

    check("store_node_ids_in_range",
          bool(((inst.mapping >= 1) & (inst.mapping <= skeleton.nodes.shape[0])).all()), "")
    snap = np.hypot(
        skeleton.nodes[inst.mapping - 1, 0] - inst.rows[:, 0],
        skeleton.nodes[inst.mapping - 1, 1] - inst.rows[:, 1],
    )
    check("snap_offset_within_threshold", float(snap.max()) <= MAX_SNAP_OFFSET_PX,
          f"max {snap.max():.1f} px, mean {snap.mean():.1f} px")

    lengths = np.hypot(
        skeleton.nodes[[u - 1 for u, _, _ in skeleton.edges], 0]
        - skeleton.nodes[[v - 1 for _, v, _ in skeleton.edges], 0],
        skeleton.nodes[[u - 1 for u, _, _ in skeleton.edges], 1]
        - skeleton.nodes[[v - 1 for _, v, _ in skeleton.edges], 1],
    )
    stored = np.array([d for _, _, d in skeleton.edges])
    check("edge_weights_match_node_coordinates", float(np.abs(lengths - stored).max()) < 1e-9,
          f"max diff {np.abs(lengths - stored).max():.2e}")

    if write_report:
        DATA_DIR.mkdir(parents=True, exist_ok=True)
        report = {
            "schema_version": 1,
            "ok": not errors,
            "checks": checks,
            "errors": errors,
            "stats": {
                "total_demand": inst.total_demand,
                "capacity": inst.capacity,
                "min_pairwise_px": int(off.min()),
                "mean_pairwise_px": round(float(off.mean()), 2),
                "max_pairwise_px": int(off.max()),
                "max_snap_offset_px": round(float(snap.max()), 2),
                "min_edge_px": round(min(d for _, _, d in skeleton.edges), 3),
                "max_edge_px": round(max(d for _, _, d in skeleton.edges), 3),
            },
        }
        (DATA_DIR / "validation_report.json").write_text(json.dumps(report, indent=2) + "\n")
        return report

    return {"ok": not errors, "errors": errors}
