"""Rebuild distances from the road skeleton and compare against the legacy values (gates V1/V2)."""
from __future__ import annotations

import json

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra

from .legacy import load_instance, load_optpath, load_shortest_path_matrix, load_skeleton
from .paths import NO_NODES, REFERENCE_DIR


def _graph(skeleton) -> coo_matrix:
    """CSR graph with weights recomputed from node coordinates (full precision)."""
    nodes = skeleton.nodes
    rows = np.array([u - 1 for u, _, _ in skeleton.edges], dtype=np.int64)
    cols = np.array([v - 1 for _, v, _ in skeleton.edges], dtype=np.int64)
    weights = np.hypot(nodes[rows, 0] - nodes[cols, 0], nodes[rows, 1] - nodes[cols, 1])
    return coo_matrix(
        (np.concatenate([weights, weights]),
         (np.concatenate([rows, cols]), np.concatenate([cols, rows]))),
        shape=(nodes.shape[0], nodes.shape[0]),
    ).tocsr()


def rebuild(write_report: bool = True) -> dict:
    inst = load_instance()
    skeleton = load_skeleton()
    graph = _graph(skeleton)

    legacy_dist, legacy_pred = load_optpath()
    src = int(inst.mapping[0]) - 1                      # skeleton node of the depot

    dist, pred = dijkstra(graph, indices=src, directed=False, return_predecessors=True)
    dist = np.asarray(dist, dtype=np.float64).ravel()
    pred = np.asarray(pred, dtype=np.int64).ravel()

    reachable = np.isfinite(dist)
    legacy_reachable = legacy_dist >= 0
    finite = reachable & legacy_reachable
    tree_diff = np.abs(dist[finite] - legacy_dist[finite])

    pred_mask = legacy_reachable & (legacy_pred > 0) & reachable & (pred >= 0)
    pred_agreement = float((pred[pred_mask] == legacy_pred[pred_mask] - 1).mean())

    # V2: pairwise store-store matrix rebuilt from the graph vs the stored legacy matrix.
    store_nodes = inst.mapping[1:] - 1
    all_nodes = np.concatenate(([src], store_nodes))
    full = dijkstra(graph, indices=all_nodes, directed=False)
    full = np.asarray(full, dtype=np.float64)[:, inst.mapping - 1]
    legacy_matrix = load_shortest_path_matrix()
    matrix_diff = np.abs(full - legacy_matrix)
    iu = np.triu_indices(NO_NODES, 1)

    report = {
        "schema_version": 1,
        "v1_single_source_tree": {
            "source_skeleton_node": src + 1,
            "finite_entries_python": int(reachable.sum()),
            "unreachable_python": int((~reachable).sum()),
            "unreachable_legacy": int((~legacy_reachable).sum()),
            "unreachable_match": bool(int((~reachable).sum()) == int((~legacy_reachable).sum())),
            "max_abs_diff_px": float(tree_diff.max()),
            "mean_abs_diff_px": float(tree_diff.mean()),
            "share_within_0_01_px": float((tree_diff < 0.01).mean()),
            "predecessor_agreement": pred_agreement,
        },
        "v2_pairwise_matrix": {
            "max_abs_diff_px": float(matrix_diff[iu].max()),
            "mean_abs_diff_px": float(matrix_diff[iu].mean()),
            "share_within_1_px": float((matrix_diff[iu] <= 1.0).mean()),
            "rebuilt_min_px": float(full[iu].min()),
            "rebuilt_mean_px": round(float(full[iu].mean()), 2),
            "rebuilt_max_px": float(full[iu].max()),
        },
        "weights_note": "edge weights recomputed as hypot(dRow, dCol) from road_nodes.csv coordinates",
    }
    report["ok"] = bool(
        report["v1_single_source_tree"]["max_abs_diff_px"] < 1e-6
        and report["v1_single_source_tree"]["predecessor_agreement"] > 0.999
        and report["v1_single_source_tree"]["unreachable_match"]
        and report["v2_pairwise_matrix"]["max_abs_diff_px"] <= 1.0
    )

    if write_report:
        REFERENCE_DIR.mkdir(parents=True, exist_ok=True)
        (REFERENCE_DIR / "rebuild_report.json").write_text(json.dumps(report, indent=2) + "\n")
    return report
