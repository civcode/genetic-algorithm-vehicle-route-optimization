"""Regression tests for the coordinate conventions used by the map figures.

Everything in data/ uses (row_px, col_px) because the legacy coordinates are MATLAB matrix indices, while
PIL draws in (x, y) = (column, row). The route polylines were once drawn with the two swapped, which
mirrored them about the image diagonal: the store dots stayed correct while the routes wandered off the
streets. These tests pin both the data-side convention and the drawing-side conversion.
"""

from __future__ import annotations

import math

import numpy as np
import pytest
from PIL import Image, ImageDraw
from scipy import ndimage

from vrptools.mapplot import (
    _image_xy,
    load_nodes,
    load_store_positions,
    load_store_to_skeleton,
    map_image_path,
    study_area_box,
)

DEPOT_ROW, DEPOT_COL = 1829.0, 2757.0


def test_image_xy_converts_row_col_to_x_y():
    assert _image_xy((10.0, 80.0)) == (80, 10)

    # A line from (row 10, col 80) to (row 60, col 20) must land at x = col, y = row. Drawn with the
    # unswapped order it would mirror across the diagonal and miss the expected pixel.
    canvas = Image.new("L", (100, 100))
    ImageDraw.Draw(canvas).line([_image_xy((10, 80)), _image_xy((60, 20))], fill=255)
    midpoint_x, midpoint_y = (80 + 20) // 2, (10 + 60) // 2
    assert canvas.getpixel((midpoint_x, midpoint_y)) == 255
    assert canvas.getpixel((midpoint_y, midpoint_x)) == 0


def test_data_coordinates_are_row_col_not_transposed():
    coords = load_nodes()
    positions = load_store_positions()
    mapping = load_store_to_skeleton()

    direct, transposed = [], []
    for store, (row, col) in positions.items():
        node_row, node_col = coords[mapping[store]]
        direct.append(math.hypot(row - node_row, col - node_col))
        transposed.append(math.hypot(row - node_col, col - node_row))
    assert max(direct) < 30.0, "a store must sit on its mapped skeleton node"
    # Stores that happen to sit near the image diagonal are ambiguous on their own, so the assertion is on
    # the population: the transposed reading is wrong by hundreds of pixels for almost every store.
    assert sum(1 for d in transposed if d > 100.0) >= len(transposed) - 8, "transposed reading must be wrong"
    assert np.median(transposed) > 500.0, "the transposed reading is not a small perturbation"


def test_depot_coordinate_lands_on_the_depot_polygon_of_the_map():
    pixels = np.asarray(Image.open(map_image_path()).convert("RGB")).astype(np.int16)
    R, G, B = pixels[..., 0], pixels[..., 1], pixels[..., 2]
    labels, count = ndimage.label((B > 150) & (B - R > 60) & (B - G > 40))
    sizes = ndimage.sum(np.ones_like(B), labels, range(1, count + 1))
    rows, cols = np.nonzero(labels == int(np.argmax(sizes)) + 1)

    assert rows.min() <= DEPOT_ROW <= rows.max()
    assert cols.min() <= DEPOT_COL <= cols.max(), "the depot belongs inside the blue depot polygon"


def test_study_area_crop_covers_the_mapped_region():
    base = Image.open(map_image_path())
    left, upper, right, lower = study_area_box(base)
    assert (right - left) * (lower - upper) > 1_000_000
    assert left <= DEPOT_COL <= right and upper <= DEPOT_ROW <= lower
