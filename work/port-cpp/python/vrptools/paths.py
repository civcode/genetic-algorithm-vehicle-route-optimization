"""Paths and shared constants for the vrptools legacy-data toolchain.

Layout assumed:
    <repo>/                      repository root
      data/                      legacy archive (not committed)
      legacy/matlab/             frozen copy of the MATLAB sources (committed)
      work/port-cpp/             this project
        data/                    generated, frozen data contracts
        reference/               golden values and expected bands
"""
from __future__ import annotations

from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[2]          # work/port-cpp
REPO_ROOT = PROJECT_ROOT.parents[1]                          # repository root

DATA_DIR = PROJECT_ROOT / "data"
REFERENCE_DIR = PROJECT_ROOT / "reference"
RESULTS_DIR = PROJECT_ROOT / "results"

# Legacy MATLAB inputs, in lookup order.
LEGACY_VRP_CANDIDATES = [
    REPO_ROOT / "legacy" / "matlab" / "final_711_vrp",
    REPO_ROOT / "exports" / "code" / "final_711_vrp",
]

# The adjacency (connNodesMatrix) lives only in the JKU graph-construction workspace dump.
LEGACY_GRAPH_DIR = (
    REPO_ROOT
    / "data/Documents/JKU/xMechatronik_Semester/Taiwan/2. Semester NTUST/"
    "xHeuristic Methods/Final Project/matlab"
)
LEGACY_GRAPH_FILES = ["final_data.mat", "final_data4.mat"]

# Conventions frozen from the archive audit (docs/SESSION_NOTES.md).
MAP_IMAGE = "final_edit_map_area.jpg"
MAP_HEIGHT = 2547
MAP_WIDTH = 3520
COORD_CONVENTION = "row_col"          # storeCoord / nodeCoordList are (row, col)
DEPOT_ID = 0                          # canonical index: depot first, 0-based
NO_NODES = 189
NO_SKELETON_NODES = 2852
MAX_SNAP_OFFSET_PX = 25.0             # legacy max observed: 21.9 px

# Working calibration derived from the final presentation (E9): 67.2 km == 31592 px.
PX_PER_KM = 31592 / 67.2


def legacy_vrp_dir() -> Path:
    for candidate in LEGACY_VRP_CANDIDATES:
        if (candidate / "final_data_edit.mat").is_file() and (candidate / "x711_VRP_data.mat").is_file():
            return candidate
    raise FileNotFoundError(
        "legacy VRP workspace not found; expected final_data_edit.mat and x711_VRP_data.mat in "
        + " or ".join(str(c) for c in LEGACY_VRP_CANDIDATES)
    )


def legacy_graph_file() -> Path:
    for name in LEGACY_GRAPH_FILES:
        candidate = LEGACY_GRAPH_DIR / name
        if candidate.is_file():
            return candidate
    raise FileNotFoundError(f"connNodesMatrix source not found under {LEGACY_GRAPH_DIR}")
