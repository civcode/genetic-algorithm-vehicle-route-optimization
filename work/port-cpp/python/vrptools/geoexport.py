"""GeoJSON and KML export of a solved 7-Eleven run.

The archive is not georeferenced. `storeCoord` and `nodeCoordList` are image pixels, and there is no world
file, no lat/lon field and no scale bar anywhere in it - checked across the .mat files, the MATLAB sources
and the exported data. So exports default to the honest thing: the map's own pixel coordinate system, marked
as such in the file.

`reference/geo_calibration.json` is the seam. Supply at least two (row_px, col_px) -> (lon, lat) anchors -
two is exactly determined for a similarity transform, more are fitted least-squares and the residual is
reported - and the same export becomes WGS84, with a KML GroundOverlay of the study map so it can be dropped
into Google Earth and checked visually. Until those anchors exist the export says `calibrated: false` rather
than inventing coordinates.

Geometry follows the road skeleton, exactly like the route figures: every leg is expanded into the shortest
path over `road_nodes.csv` / `road_edges.csv`.
"""
from __future__ import annotations

import json
import math
from pathlib import Path
from typing import Any

import numpy as np

from .legacy import map_image_path
from .mapplot import expand_legs, load_nodes, load_road_graph, load_store_to_skeleton, load_store_positions
from .paths import DATA_DIR, MAP_HEIGHT, MAP_WIDTH, REFERENCE_DIR, RESULTS_DIR

CALIBRATION_PATH = REFERENCE_DIR / "geo_calibration.json"
DEG_PER_METRE_APPROX = 1.0 / 111_320.0


# ---------------------------------------------------------------- georeferencing
def fit_similarity_transform(anchors: list[dict[str, float]]) -> dict[str, Any]:
    """Fit lon/lat = similarity(row, col) over image pixels.

    Image x = col_px, image y = -row_px (rows grow downwards). The model is a similarity transform -
    scale, rotation and translation - which is what a flat map image over this study area is:

        lon = p0 * x + p1 * y + p2
        lat = -p1 * x + p0 * y + p3
    """
    if len(anchors) < 2:
        raise ValueError("georeferencing needs at least two anchors, got " + str(len(anchors)))

    rows: list[list[float]] = []
    targets: list[float] = []
    for anchor in anchors:
        x = float(anchor["col_px"])
        y = -float(anchor["row_px"])
        rows.append([x, y, 1.0, 0.0])
        targets.append(float(anchor["lon"]))
        rows.append([y, -x, 0.0, 1.0])
        targets.append(float(anchor["lat"]))

    solution, *_ = np.linalg.lstsq(np.asarray(rows, dtype=np.float64), np.asarray(targets, dtype=np.float64),
                                   rcond=None)
    p0, p1, p2, p3 = (float(value) for value in solution)

    residuals_m = []
    for anchor in anchors:
        lon, lat = _apply(p0, p1, p2, p3, float(anchor["row_px"]), float(anchor["col_px"]))
        east = (lon - anchor["lon"]) / (DEG_PER_METRE_APPROX * math.cos(math.radians(anchor["lat"])))
        north = (lat - anchor["lat"]) / DEG_PER_METRE_APPROX
        residuals_m.append(math.hypot(east, north))

    scale_px_per_deg = 1.0 / math.hypot(p0, p1)
    return {
        "p0": p0, "p1": p1, "p2": p2, "p3": p3,
        "anchors": anchors,
        "residual_m": [round(value, 3) for value in residuals_m],
        "max_residual_m": round(max(residuals_m), 3),
        "metres_per_px": round(1.0 / scale_px_per_deg * math.cos(math.radians(anchors[0]["lat"]))
                               if math.hypot(p0, p1) else float("nan"), 4),
    }


def _apply(p0: float, p1: float, p2: float, p3: float, row: float, col: float) -> tuple[float, float]:
    x, y = col, -row
    return p0 * x + p1 * y + p2, -p1 * x + p0 * y + p3


def load_geo_calibration(path: Path | None = None) -> dict[str, Any]:
    """Read the georeferencing file, or report that the export stays in map pixels."""
    path = path or CALIBRATION_PATH
    if not path.is_file():
        return {"calibrated": False, "reason": f"{path.name} does not exist"}
    payload = json.loads(path.read_text())
    anchors = payload.get("anchors") or []
    if not payload.get("calibrated") or len(anchors) < 2:
        return {"calibrated": False,
                "reason": payload.get("note") or f"{path.name} carries no anchor pair to fit a transform"}
    try:
        transform = fit_similarity_transform(anchors)
    except np.linalg.LinAlgError as error:  # degenerate anchor set
        return {"calibrated": False, "reason": f"anchor fit failed: {error}"}
    return {"calibrated": True, "transform": transform}


def image_corners(transform: dict[str, Any]) -> list[tuple[float, float]]:
    """Map-image corner coordinates, for a KML GroundOverlay or a GeoJSON bbox."""
    corners = [(0.0, 0.0), (0.0, float(MAP_WIDTH)), (float(MAP_HEIGHT), 0.0), (float(MAP_HEIGHT), float(MAP_WIDTH))]
    return [_apply(transform["p0"], transform["p1"], transform["p2"], transform["p3"], row, col)
            for row, col in corners]


# ---------------------------------------------------------------- run geometry
def load_solution(run_directory: Path) -> dict[str, Any]:
    path = Path(run_directory) / "solution.json"
    if not path.is_file():
        raise FileNotFoundError(f"no solution.json in {run_directory}")
    return json.loads(path.read_text())


def px_per_km() -> float:
    path = REFERENCE_DIR / "calibration.json"
    if not path.is_file():
        return 470.12
    return float(json.loads(path.read_text())["px_per_km"]["adopted"])


def skeleton_polylines(routes: list[dict[str, Any]]) -> list[list[tuple[float, float]]]:
    """Per-trip coordinate chains along the road skeleton (map pixel units)."""
    coords = load_nodes()
    graph = load_road_graph(coords)
    mapping = load_store_to_skeleton()
    positions = load_store_positions()

    depot = positions.get(0)
    polylines: list[list[tuple[float, float]]] = []
    for route in routes:
        legs = [(int(leg["from_id"]), int(leg["to_id"])) for leg in route["legs"]]
        paths = expand_legs(graph, mapping, legs)

        chain: list[tuple[float, float]] = []
        if depot is not None:
            chain.append((float(depot[0]), float(depot[1])))
        for store_from, store_to in legs:
            points = [(float(coords[node][0]), float(coords[node][1]))
                      for node in paths.get((store_from, store_to), [])
                      if node < coords.shape[0] and np.isfinite(coords[node]).all()]
            # Successive legs share their junction store, so drop the duplicated point.
            if chain and points and points[0] == chain[-1]:
                points = points[1:]
            chain.extend(points)
        polylines.append(chain)
    return polylines


def _point_features(run_directory: Path, solution: dict[str, Any], transform: dict[str, Any] | None) -> list[dict[str, Any]]:
    positions = load_store_positions()
    depot = positions.get(0) or positions.get(-1)
    features: list[dict[str, Any]] = []

    def project(row: float, col: float) -> list[float]:
        if transform is None:
            return [col, row]
        lon, lat = _apply(transform["p0"], transform["p1"], transform["p2"], transform["p3"], row, col)
        return [lon, lat]

    if depot is not None:
        features.append({
            "type": "Feature",
            "geometry": {"type": "Point", "coordinates": project(float(depot[0]), float(depot[1]))},
            "properties": {"kind": "depot", "store_id": 0, "name": "depot"},
        })
    served = {int(store_id) for route in solution["routes"] for store_id in route["store_ids"]}
    for store_id in sorted(served):
        position = positions.get(store_id)
        if position is None:
            continue
        trip = next((int(route["route_id"]) for route in solution["routes"]
                     if store_id in [int(value) for value in route["store_ids"]]), None)
        features.append({
            "type": "Feature",
            "geometry": {"type": "Point", "coordinates": project(float(position[0]), float(position[1]))},
            "properties": {"kind": "store", "store_id": store_id, "trip": trip},
        })
    del run_directory
    return features


# ---------------------------------------------------------------- exports
def to_geojson(run_directory: Path, *, calibration: dict[str, Any]) -> dict[str, Any]:
    solution = load_solution(run_directory)
    transform = calibration["transform"] if calibration["calibrated"] else None
    scale = px_per_km()
    polylines = skeleton_polylines(solution["routes"])

    features: list[dict[str, Any]] = _point_features(run_directory, solution, transform)
    for route, chain in zip(solution["routes"], polylines):
        features.append({
            "type": "Feature",
            "geometry": {"type": "LineString", "coordinates": [
                [col, row] if transform is None else list(_apply(transform["p0"], transform["p1"],
                                                                 transform["p2"], transform["p3"], row, col))
                for row, col in chain
            ]},
            "properties": {
                "kind": "trip",
                "route_id": int(route["route_id"]),
                "stores": int(route["stores"]),
                "tour_distance_px": route["tour_distance_px"],
                "tour_distance_km": round(route["tour_distance_px"] / scale, 3),
                "truck_demand": route["truck_demand"],
                "operating_time_h": route["operating_time_h"],
            },
        })

    return {
        "type": "FeatureCollection",
        "crs": {
            "type": "name",
            "properties": {"name": "urn:ogc:def:crs:OGC:2:84" if transform else
                           f"CRSF map pixels ({MAP_WIDTH} x {MAP_HEIGHT} image, x=col, y=row)"},
        },
        "metadata": {
            "run": Path(run_directory).name,
            "calibrated": calibration["calibrated"],
            "note": "map pixels" if not calibration["calibrated"] else
                    f"similarity transform, max anchor residual {calibration['transform']['max_residual_m']} m",
            "px_per_km": scale,
            "total_px": solution["total_px"],
            "total_km": round(solution["total_px"] / scale, 3),
            "trips": solution["trips"],
            "skeleton_geometry": True,
        },
        "features": features,
    }


def to_kml(run_directory: Path, *, calibration: dict[str, Any]) -> str:
    geojson = to_geojson(run_directory, calibration=calibration)
    calibrated = calibration["calibrated"]
    transform = calibration["transform"] if calibrated else None
    scale = px_per_km()

    def coordinate(value: tuple[float, float] | list[float]) -> str:
        return f"{value[0]:.8f},{value[1]:.8f},0" if calibrated else f"{value[0]:.2f},{value[1]:.2f},0"

    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             '<kml xmlns="http://www.opengis.net/kml/2.2">',
             '  <Document>',
             f'    <name>{Path(run_directory).name}</name>',
             f'    <description>{"WGS84" if calibrated else "map pixel coordinates"}; '
             f'total {geojson["metadata"]["total_km"]:.2f} km over {geojson["metadata"]["trips"]} trips</description>']

    if calibrated:
        corners = image_corners(transform)
        lons = [corner[0] for corner in corners]
        lats = [corner[1] for corner in corners]
        lines += [
            '    <GroundOverlay>',
            '      <name>legacy study map</name>',
            f'      <href>{map_image_path().name}</href>',
            '      <LatLonBox>',
            f'        <north>{max(lats):.8f}</north><south>{min(lats):.8f}</south>',
            f'        <east>{max(lons):.8f}</east><west>{min(lons):.8f}</west>',
            '      </LatLonBox>',
            '    </GroundOverlay>',
        ]

    for feature in geojson["features"]:
        geometry = feature["geometry"]
        properties = feature["properties"]
        if geometry["type"] == "Point":
            lines += [
                '    <Placemark>',
                f'      <name>{properties["kind"]} {properties["store_id"]}</name>',
                '      <Point><coordinates>' + coordinate(geometry["coordinates"]) + '</coordinates></Point>',
                '    </Placemark>',
            ]
            continue
        name = f'trip {properties["route_id"]}'
        lines += [
            '    <Placemark>',
            f'      <name>{name}</name>',
            f'      <description>{properties["stores"]} stores, {properties["tour_distance_km"]:.2f} km, '
            f'{properties["operating_time_h"]:.2f} h, demand {properties["truck_demand"]}</description>',
            '      <LineString><tessellate>0</tessellate><coordinates>'
            + ' '.join(coordinate(point) for point in geometry["coordinates"])
            + '</coordinates></LineString>',
            '    </Placemark>',
        ]

    lines += ['  </Document>', '</kml>']
    return "\n".join(lines) + "\n"


def write_export(run_directory: Path, *, fmt: str = "geojson", out: Path | None = None,
                 calibration_path: Path | None = None) -> Path:
    calibration = load_geo_calibration(calibration_path)
    run_directory = Path(run_directory)
    out = out or (run_directory / f"{run_directory.name}.{fmt}")
    out.parent.mkdir(parents=True, exist_ok=True)
    if fmt == "geojson":
        out.write_text(json.dumps(to_geojson(run_directory, calibration=calibration), indent=2) + "\n")
    elif fmt == "kml":
        out.write_text(to_kml(run_directory, calibration=calibration))
    else:
        raise ValueError(f"unknown export format {fmt!r} (expected geojson or kml)")
    return out
