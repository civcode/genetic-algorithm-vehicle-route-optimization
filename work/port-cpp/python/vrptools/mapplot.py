"""Draw a run's routes on the legacy 7-Eleven map, one colour per truck.

Routes are drawn along the road skeleton rather than as straight lines between stores: every leg is
expanded into the shortest path over `road_nodes.csv` / `road_edges.csv`, with the edge weights
recomputed from the node coordinates so the drawn geometry matches the C++ graph (docs/SESSION_NOTES.md:
full-precision weights are required for exact parity).
"""
from __future__ import annotations

import csv
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import dijkstra

from .legacy import map_image_path
from .paths import DATA_DIR, MAP_HEIGHT, MAP_WIDTH
from .results import RunResult

ROUTE_LINE_WIDTH = 10  # px at the native 3520x2547 map resolution

TRIP_COLORS = [
    (228, 26, 28), (55, 126, 184), (77, 175, 74), (152, 78, 152),
    (255, 127, 0), (166, 86, 40), (224, 138, 174), (44, 160, 44),
    (112, 112, 112), (31, 119, 180), (255, 187, 120), (188, 189, 34),
]


def load_nodes() -> np.ndarray:
    """Node coordinates indexed directly by skeleton node id.

    The skeleton ids are 1-based (id 0 is unused), so the array is sized max(id)+1 and unused ids hold
    NaN. Indexing directly keeps the same convention as the C++ RoadGraph.
    """
    entries: list[tuple[int, float, float]] = []
    with (DATA_DIR / "road_nodes.csv").open(newline="") as handle:
        for record in csv.DictReader(handle):
            entries.append((int(record["node_id"]), float(record["row_px"]), float(record["col_px"])))
    if not entries:
        raise ValueError("road_nodes.csv is empty")
    highest = max(node_id for node_id, _, _ in entries)
    coords = np.full((highest + 1, 2), np.nan, dtype=np.float64)
    for node_id, row_px, col_px in entries:
        coords[node_id] = (row_px, col_px)
    return coords


def load_road_graph(coords: np.ndarray) -> csr_matrix:
    """CSR skeleton graph with weights recomputed as hypot(dRow, dCol), matching vrp_core."""
    node_count = coords.shape[0]
    rows: list[int] = []
    cols: list[int] = []
    data: list[float] = []
    with (DATA_DIR / "road_edges.csv").open(newline="") as handle:
        for record in csv.DictReader(handle):
            u = int(record["u"])
            v = int(record["v"])
            if not (0 <= u < node_count and 0 <= v < node_count):
                raise ValueError(f"road edge {u}-{v} references a node outside road_nodes.csv")
            if np.isnan(coords[u, 0]) or np.isnan(coords[v, 0]):
                raise ValueError(f"road edge {u}-{v} references a node missing from road_nodes.csv")
            weight = math.hypot(coords[u, 0] - coords[v, 0], coords[u, 1] - coords[v, 1])
            rows += [u, v]
            cols += [v, u]
            data += [weight, weight]
    return csr_matrix((data, (rows, cols)), shape=(node_count, node_count))


def load_store_to_skeleton() -> dict[int, int]:
    mapping: dict[int, int] = {}
    with (DATA_DIR / "store_to_node.csv").open(newline="") as handle:
        for record in csv.DictReader(handle):
            mapping[int(record["store_id"])] = int(record["skeleton_node_id"])
    return mapping


def load_store_positions() -> dict[int, tuple[int, int]]:
    positions: dict[int, tuple[int, int]] = {}
    with (DATA_DIR / "instance.csv").open(newline="") as handle:
        for record in csv.DictReader(handle):
            positions[int(record["id"])] = (int(float(record["row_px"])), int(float(record["col_px"])))
    return positions


def expand_legs(graph: csr_matrix, mapping: dict[int, int], legs: list[tuple[int, int]]) -> dict[tuple[int, int], list[int]]:
    """Shortest-path node chain for every (from_store, to_store) pair: one Dijkstra per source store."""
    needed: dict[int, list[tuple[int, int]]] = {}
    for store_from, store_to in legs:
        needed.setdefault(store_from, []).append((store_from, store_to))

    paths: dict[tuple[int, int], list[int]] = {}
    for store_from, pairs in needed.items():
        source = mapping[store_from]
        _, predecessors = dijkstra(graph, directed=False, indices=source, return_predecessors=True)
        for pair_from, pair_to in pairs:
            target = mapping[pair_to]
            if predecessors[target] < 0:
                paths[(pair_from, pair_to)] = []          # unreachable in the skeleton
                continue
            chain = [target]
            node = predecessors[target]
            while node >= 0 and node != source:
                chain.append(node)
                node = predecessors[node]
            chain.append(source)
            chain.reverse()
            paths[(pair_from, pair_to)] = chain
    return paths


def _font(size: int) -> ImageFont.ImageFont:
    for candidate in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
    ):
        if Path(candidate).is_file():
            try:
                return ImageFont.truetype(candidate, size)
            except OSError:
                continue
    return ImageFont.load_default()


def plot_routes(
    run: RunResult,
    *,
    per_trip: bool = False,
    crop_radius: int | None = None,
    show_store_numbers: bool = True,
    study_area: bool = False,
) -> list[Path]:
    """Render the full route overlay and optionally one figure per trip; returns the written paths."""
    coords = load_nodes()
    graph = load_road_graph(coords)
    mapping = load_store_to_skeleton()
    positions = load_store_positions()

    base = Image.open(map_image_path()).convert("RGB")
    if base.size != (MAP_WIDTH, MAP_HEIGHT):
        raise ValueError(f"map image is {base.size}, expected {(MAP_WIDTH, MAP_HEIGHT)}")

    legs: list[tuple[int, int]] = []
    for route in run.routes:
        chain = [0] + route.store_ids + [0]
        legs += list(zip(chain, chain[1:]))
    paths = expand_legs(graph, mapping, legs)
    box = study_area_box(base) if study_area else None

    written = [_draw(run, base, coords, positions, paths, None, crop_radius, show_store_numbers, crop_box=box)]
    if per_trip:
        for index, route in enumerate(run.routes):
            written.append(
                _draw(run, base, coords, positions, paths, {index}, crop_radius, show_store_numbers,
                      suffix=f"_trip{route.route_id}", crop_box=box)
            )
    return written


def _image_xy(row_col) -> tuple[int, int]:
    """Turn a contract coordinate (row_px, col_px) into an ImageDraw point (x, y).

    Every table in data/ is (row, col) because the legacy coordinates came from MATLAB matrix indices,
    while PIL draws in (x, y) = (column, row). Mixing them up mirrors the picture about its diagonal,
    which is exactly what happened once to the route polylines - see tests/test_map_alignment.py.
    """
    return int(row_col[1]), int(row_col[0])


def study_area_box(base: Image.Image, margin: int = 12) -> tuple[int, int, int, int]:
    """Bounding box (left, upper, right, lower) of the mapped study region in the map image.

    The archived work cropped its figures to the mapped area instead of the whole satellite tile, so this
    follows the same convention for presentation figures. The region is found as the largest closed mass
    of bright street-map pixels plus the yellow ring roads, which is what separates it from the grey
    unmapped surroundings.
    """
    pixels = np.asarray(base.convert("RGB")).astype(np.int16)
    bright = np.all(pixels > 200, axis=2)
    yellow = (pixels[..., 0] > 200) & (pixels[..., 1] > 170) & (pixels[..., 2] < 160)
    closed = ndimage.binary_fill_holes(
        ndimage.binary_closing(bright | yellow, structure=np.ones((9, 9)), iterations=3))
    labels, count = ndimage.label(closed)
    if count == 0:
        raise ValueError("no mapped study region found in the map image")
    sizes = ndimage.sum(closed, labels, range(1, count + 1))
    component = int(np.argmax(sizes)) + 1
    rows, cols = np.nonzero(labels == component)
    if len(rows) < 1_000_000:
        raise ValueError(f"mapped study region looks too small ({len(rows)} px)")
    return (max(0, int(cols.min()) - margin), max(0, int(rows.min()) - margin),
            min(base.width - 1, int(cols.max()) + margin), min(base.height - 1, int(rows.max()) + margin))


def _draw_legend(draw: ImageDraw.ImageDraw, run: RunResult, selected: list[int], *, scale: float = 1.0,
                 height: int = MAP_HEIGHT) -> None:
    """Colour key in the lower-left corner, the way the term-project slides labelled each truck.

    Pixels are the authoritative cost unit, so the legend shows pixels first and the calibrated km next to
    it (PX_PER_KM is a presentation conversion only). `scale` shrinks the key for cropped figures.
    """
    font = _font(max(11, int(round(18 * scale))))
    rows = [
        f"truck {run.routes[i].route_id}: {run.routes[i].stores} stops, {run.routes[i].truck_demand:.0f} units, "
        f"{run.routes[i].tour_distance_px:,.0f} px = {run.routes[i].tour_distance_km:.2f} km"
        for i in selected
    ]
    rows.append(f"total {run.total_px:,.0f} px = {run.total_km:.2f} km   seed {run.seed}")

    pad, line_height, swatch = int(14 * scale), int(30 * scale), int(34 * scale)
    box_width = int(640 * scale)
    key_height = pad * 2 + line_height * len(rows)
    x0, y0 = 28, height - key_height - 28
    draw.rectangle((x0, y0, x0 + box_width, y0 + key_height), fill=(255, 255, 255, 215),
                   outline=(0, 0, 0, 255), width=3)
    for offset, (text, index) in enumerate(zip(rows, selected + [None])):
        y = y0 + pad + offset * line_height
        if index is not None:
            color = TRIP_COLORS[run.routes[index].route_id % len(TRIP_COLORS)]
            draw.line((x0 + pad, y + line_height // 2, x0 + pad + swatch, y + line_height // 2),
                      fill=color + (255,), width=max(4, int(8 * scale)))
        draw.text((x0 + pad + swatch + 14, y + 2), text, fill=(10, 10, 10, 255), font=font)


def _draw(
    run: RunResult,
    base: Image.Image,
    coords: np.ndarray,
    positions: dict[int, tuple[int, int]],
    paths: dict[tuple[int, int], list[int]],
    route_indices: set[int] | None,
    crop_radius: int | None,
    show_store_numbers: bool,
    suffix: str = "",
    crop_box: tuple[int, int, int, int] | None = None,
) -> Path:
    overlay = Image.new("RGBA", base.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    selected = [index for index, route in enumerate(run.routes)
                if route_indices is None or index in route_indices]

    for index in selected:
        route = run.routes[index]
        color = TRIP_COLORS[route.route_id % len(TRIP_COLORS)]
        chain = [0] + route.store_ids + [0]
        for store_from, store_to in zip(chain, chain[1:]):
            points = [_image_xy(positions[store_from])]
            points += [_image_xy(coords[node]) for node in paths.get((store_from, store_to), [])]
            points.append(_image_xy(positions[store_to]))
            if len(points) >= 2:
                draw.line(points, fill=color + (215,), width=ROUTE_LINE_WIDTH, joint="curve")

    for index in selected:
        route = run.routes[index]
        color = TRIP_COLORS[route.route_id % len(TRIP_COLORS)]
        for store in route.store_ids:
            row, col = positions[store]
            draw.ellipse((col - 5, row - 5, col + 5, row + 5), fill=color + (255,), outline=(255, 255, 255, 255), width=2)
            if show_store_numbers:
                draw.text((col + 7, row - 7), str(store), fill=(15, 15, 15, 255), font=_font(13))

    depot_row, depot_col = positions[0]
    draw.ellipse((depot_col - 10, depot_row - 10, depot_col + 10, depot_row + 10),
                 fill=(255, 215, 0, 255), outline=(0, 0, 0, 255), width=3)
    draw.text((depot_col + 12, depot_row - 14), "DEPOT", fill=(0, 0, 0, 255), font=_font(16))

    merged = Image.alpha_composite(base.convert("RGBA"), overlay)
    if crop_box:
        merged = merged.crop(crop_box)
    elif crop_radius:
        merged = merged.crop((
            max(0, depot_col - crop_radius),
            max(0, depot_row - crop_radius),
            min(base.width, depot_col + crop_radius),
            min(base.height, depot_row + crop_radius),
        ))

    if route_indices is None:
        # After the crop, so a cropped figure keeps its complete colour key instead of losing the bottom
        # rows of the key that were placed relative to the uncropped map height.
        _draw_legend(ImageDraw.Draw(merged), run, selected,
                     scale=min(1.0, merged.width / 2200.0), height=merged.height)

    figure_dir = run.figure_dir()
    figure_dir.mkdir(parents=True, exist_ok=True)
    name = f"routes_crop{suffix}" if crop_radius else (f"routes_study{suffix}" if crop_box else f"routes{suffix}")
    path = figure_dir / f"{name}.png"
    merged.convert("RGB").save(path)
    return path
