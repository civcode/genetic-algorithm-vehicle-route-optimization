"""Export the archived AUGER benchmark instances as plain-text contracts (canonical depot-first).

Why this exists: the splitting golden values (reference/split_golden.csv) were produced from these
benchmark workspaces, and the C++ side must be able to load the identical instance without reading
MATLAB files. The values are written in the legacy driver's own arithmetic (sqrt(dRow^2 + dCol^2)) so
that parity comparisons are not polluted by library differences.
"""
from __future__ import annotations

import json
from pathlib import Path

import numpy as np

from .legacy import legacy_vrp_dir, sha256
from .paths import DATA_DIR

BENCHMARK_DIR = DATA_DIR / "benchmarks"


def benchmark_names() -> list[str]:
    return sorted(p.stem for p in (legacy_vrp_dir() / "benchmark").glob("*.mat"))


def export_benchmarks(names: list[str] | None = None) -> list[dict]:
    source_dir = legacy_vrp_dir() / "benchmark"
    names = names or benchmark_names()
    BENCHMARK_DIR.mkdir(parents=True, exist_ok=True)

    records: list[dict] = []
    for name in names:
        from scipy.io import loadmat

        mat = loadmat(source_dir / f"{name}.mat", squeeze_me=True, struct_as_record=False)
        key = next(k for k in mat if not k.startswith("__"))
        struct = mat[key]
        while hasattr(struct, 'dtype') and getattr(struct, 'dtype', None) is not None:
            pass  # mat_struct keeps fields via getattr; nothing to unwrap

        def field(attr: str) -> np.ndarray:
            value = np.asarray(getattr(struct, attr))
            while value.dtype == object and value.shape == (1, 1):
                value = np.asarray(value[0, 0])
            return value

        coords = field("storeCoord").astype(np.float64)      # original order: index 0 is the depot
        demand = field("demandData").astype(np.float64).ravel()
        capacity = int(field("capacity").ravel()[0])
        dimension = int(field("dimension").ravel()[0])
        fleet = int(field("noOfTrucks").ravel()[0]) if hasattr(struct, "noOfTrucks") else 0
        optimal = float(field("optimalCost").ravel()[0]) if hasattr(struct, "optimalCost") else float("nan")

        if dimension != coords.shape[0] or coords.shape[0] != demand.size:
            raise ValueError(f"{name}: dimension/storeCoord/demandData disagree")

        n = coords.shape[0] - 1

        # Canonical model: depot at index 0, stores 1..n in the archived order. The legacy drivers
        # rotate the depot to the last position; canonical store i is legacy store i.
        dist = np.zeros((n + 1, n + 1), dtype=np.float64)
        for i in range(n + 1):
            d_row = coords[i, 0] - coords[:, 0]
            d_col = coords[i, 1] - coords[:, 1]
            dist[i, :] = np.sqrt(d_row * d_row + d_col * d_col)

        with (BENCHMARK_DIR / f"{name}.instance.csv").open("w", newline="") as fh:
            fh.write("id,role,row_px,col_px,demand\n")
            fh.write(f"0,depot,{coords[0, 0]:.6f},{coords[0, 1]:.6f},0\n")
            for i in range(1, n + 1):
                fh.write(f"{i},store,{coords[i, 0]:.6f},{coords[i, 1]:.6f},{demand[i]:.0f}\n")

        with (BENCHMARK_DIR / f"{name}.matrix.csv").open("w", newline="") as fh:
            fh.write("," + ",".join(str(i) for i in range(n + 1)) + "\n")
            for i in range(n + 1):
                fh.write(f"{i}," + ",".join(f"{v:.17g}" for v in dist[i]) + "\n")

        record = {
            "name": name,
            "nodes": n + 1,
            "stores": n,
            "capacity": capacity,
            "fleet_hint_from_legacy": fleet,
            "total_demand": int(demand.sum()),
            "optimal_cost_from_archive": optimal,
            "edge_weight_type": str(field("edge_weight_type")).strip() if hasattr(struct, "edge_weight_type") else "",
            "source": f"legacy/matlab/final_711_vrp/benchmark/{name}.mat",
            "source_sha256": sha256(source_dir / f"{name}.mat"),
            "matrix_note": "Euclidean sqrt(dRow^2 + dCol^2) in double, canonical depot-first indices",
        }
        (BENCHMARK_DIR / f"{name}.meta.json").write_text(json.dumps(record, indent=2) + "\n")
        records.append(record)

    (BENCHMARK_DIR / "index.json").write_text(
        json.dumps({"schema_version": 1, "instances": records}, indent=2) + "\n"
    )
    return records
