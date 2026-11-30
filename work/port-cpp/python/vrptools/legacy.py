"""Load the legacy MATLAB data and normalise it to the canonical model.

Canonical conventions (see work/port-to-cpp-concept.md §4.3 and §15.3):
  * depot has id 0, stores are 1..188, indices are 0-based;
  * coordinates are (row_px, col_px) of the 2547x3520 map image;
  * costs are map pixels; internal arithmetic is float64, integerisation happens at output only;
  * legacy files disagree about where the depot sits, so the loaders normalise explicitly and
    record which source they came from.
"""
from __future__ import annotations

import hashlib
import json
from dataclasses import dataclass, field
from pathlib import Path
from typing import Iterable

import numpy as np
from scipy.io import loadmat

from .paths import (
    DEPOT_ID,
    LEGACY_VRP_CANDIDATES,
    MAP_HEIGHT,
    MAP_IMAGE,
    MAP_WIDTH,
    legacy_graph_file,
    legacy_vrp_dir,
)


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


@dataclass
class Instance:
    """189-node VRP instance in canonical order (depot first)."""

    rows: np.ndarray              # (row_px, col_px) int64, shape (189, 2)
    roles: list[str]              # "depot" or "store"
    demand: np.ndarray            # int64, shape (189,)
    mapping: np.ndarray           # 1-based skeleton node id per canonical index
    capacity: int
    fleet_hint: int
    total_demand: int
    sources: dict = field(default_factory=dict)


@dataclass
class Skeleton:
    nodes: np.ndarray             # (row_px, col_px) int64, shape (2852, 2)
    edges: list[tuple[int, int, float]]   # undirected (u, v, length_px) 1-based legacy node ids
    source: str


def _as_int(arr) -> np.ndarray:
    return np.asarray(arr, dtype=np.int64)


def load_instance() -> Instance:
    """Read the 7-Eleven instance and normalise depot-first ordering."""
    base = legacy_vrp_dir()
    vrp = loadmat(base / "x711_VRP_data.mat")["x711_VRP"][0, 0]
    edit = loadmat(base / "final_data_edit.mat")

    # x711_VRP_data.mat: depot already first (storeCoord[0] == depot, demand 0).
    coords = _as_int(vrp["storeCoord"])
    demand = _as_int(vrp["demandData"]).ravel()
    capacity = int(vrp["capacity"][0, 0])
    fleet_hint = int(vrp["noOfTrucks"][0, 0])

    # final_data_edit.mat keeps the depot last; move it to the front to match `coords`.
    edit_coords = _as_int(edit["storeCoord"])
    mapping_edit = _as_int(edit["storeCoordMapping"]).ravel()
    expected = np.vstack([edit_coords[-1:], edit_coords[:-1]])
    if not np.array_equal(coords, expected):
        raise ValueError("storeCoord order mismatch between x711_VRP_data.mat and final_data_edit.mat")
    mapping = np.concatenate(([mapping_edit[-1]], mapping_edit[:-1]))

    roles = ["depot"] + ["store"] * (coords.shape[0] - 1)
    if demand[DEPOT_ID] != 0:
        raise ValueError(f"depot demand must be 0, got {demand[DEPOT_ID]}")

    sources = {
        "x711_VRP_data.mat": sha256(base / "x711_VRP_data.mat"),
        "final_data_edit.mat": sha256(base / "final_data_edit.mat"),
        "legacy_dir": str(base.relative_to(legacy_vrp_dir().parents[2])),
    }
    return Instance(
        rows=coords,
        roles=roles,
        demand=demand,
        mapping=mapping,
        capacity=capacity,
        fleet_hint=fleet_hint,
        total_demand=int(demand.sum()),
        sources=sources,
    )


def load_shortest_path_matrix() -> np.ndarray:
    """Stored legacy store-store matrix (uint16), reordered depot-first."""
    base = legacy_vrp_dir()
    mat = _as_int(loadmat(base / "final_data_edit.mat")["shortestPathMatrix"])
    order = np.concatenate(([mat.shape[0] - 1], np.arange(mat.shape[0] - 1)))
    return mat[np.ix_(order, order)]


def load_optpath() -> tuple[np.ndarray, np.ndarray]:
    """Legacy shortest-path tree from the depot skeleton node (optPathData).

    minPathLength uses -1 for unreachable nodes; optPredecessor uses 0 for "none".
    """
    base = legacy_vrp_dir()
    op = loadmat(base / "final_data_edit.mat")["optPathData"][0, 0]
    dist = np.asarray(op["minPathLength"], dtype=np.float64).ravel()
    pred = np.asarray(op["optPredecessor"], dtype=np.int64).ravel()
    return dist, pred


def load_skeleton() -> Skeleton:
    """Node list from final_data_edit.mat, adjacency from the JKU workspace dump."""
    nodes = _as_int(loadmat(legacy_vrp_dir() / "final_data_edit.mat")["nodeCoordList"])
    graph_path = legacy_graph_file()
    conn = _as_int(loadmat(graph_path)["connNodesMatrix"])

    edges: dict[tuple[int, int], float] = {}
    n = nodes.shape[0]
    for u in range(n):
        for raw in conn[u]:
            v = int(raw)
            if v <= 0:
                continue
            v -= 1
            if not 0 <= v < n:
                continue
            a, b = (u, v) if u <= v else (v, u)
            if a == b:
                continue
            key = (a, b)
            if key not in edges:
                edges[key] = float(np.hypot(nodes[a, 0] - nodes[b, 0], nodes[a, 1] - nodes[b, 1]))
    ordered = sorted(((a + 1, b + 1, d) for (a, b), d in edges.items()))
    return Skeleton(nodes=nodes, edges=ordered, source=graph_path.name)


def load_benchmarks(names: Iterable[str] | None = None) -> list[dict]:
    """AUGER benchmark instances with published optimums and optimal route sets."""
    base = legacy_vrp_dir() / "benchmark"
    if names is None:
        names = sorted(p.stem for p in base.glob("*.mat"))
    out: list[dict] = []
    for name in names:
        mat = loadmat(base / f"{name}.mat", squeeze_me=True, struct_as_record=False)
        key = next(k for k in mat if not k.startswith("__"))
        s = mat[key]
        record = {"name": name, "source": f"benchmark/{name}.mat", "sha256": sha256(base / f"{name}.mat")}
        for attr in ("dimension", "capacity", "noOfTrucks", "optimalCost"):
            if hasattr(s, attr):
                value = np.asarray(getattr(s, attr)).ravel()
                record[attr] = int(value[0]) if value.size == 1 else None
        if hasattr(s, "routesSolution"):
            routes = np.asarray(getattr(s, "routesSolution"), dtype=object).ravel()
            record["optimal_routes"] = [[int(x) for x in np.asarray(r).ravel()] for r in routes]
        if hasattr(s, "optimalCost"):
            value = np.asarray(getattr(s, "optimalCost"), dtype=np.float64).ravel()
            record["optimal_cost"] = float(value[0]) if value.size else None
        out.append(record)
    return out


def extract_matlab_config(script: Path) -> dict:
    """Pull numeric GA/VRP settings out of the archived driver script (documentation aid)."""
    import re

    text = script.read_text(errors="ignore")
    pattern = re.compile(
        r"^\s*(noOfGenerations\w*|populationSize|crossoverRate|mutationRateInit|mutationDelta|"
        r"periodAlt|ticketRateInit|ticketRateHigh|mutationProb\w*|noOfTrucks|W|D|T|k1|k2)\s*=\s*([0-9.eE+-]+)\s*;",
        re.M,
    )
    settings: dict[str, list[str]] = {}
    for key, value in pattern.findall(text):
        settings.setdefault(key, []).append(value)
    return {"source": str(script), "settings": settings}


def map_meta() -> dict:
    return {
        "image": MAP_IMAGE,
        "height_px": MAP_HEIGHT,
        "width_px": MAP_WIDTH,
        "coordinate_convention": "row_col",
        "note": "pixel coordinates only; no georeferencing exists in the archive",
        "px_per_km_estimate": round(31592 / 67.2, 3),
        "px_per_km_source": "final presentation: optimal TSP tour 67.2 km == 31592 px",
    }
