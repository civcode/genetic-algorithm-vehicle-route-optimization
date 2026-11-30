"""GeoJSON / KML export tests.

The archive is uncalibrated, so the tests cover both halves: the honest pixel export, and a synthetic
georeferencing that must round-trip through the similarity transform.
"""
from __future__ import annotations

import json
import xml.etree.ElementTree as ET
from pathlib import Path

import pytest

from vrptools import geoexport
from vrptools.paths import MAP_HEIGHT, MAP_WIDTH, RESULTS_DIR

RUN = RESULTS_DIR / "reference-parity_full-20090614"

# A made-up but self-consistent world: 1 px = 0.0001 deg, image rows grow south.
LON0, LAT0, STEP = 121.50, 25.05, 0.0001


def ground_truth(row: float, col: float) -> tuple[float, float]:
    return LON0 + STEP * col, LAT0 - STEP * row


def synthetic_calibration(tmp_path: Path) -> Path:
    positions = geoexport.load_store_positions()
    anchors = []
    for store_id in (0, 60, 140):
        row, col = positions[store_id]
        lon, lat = ground_truth(row, col)
        anchors.append({"store_id": store_id, "row_px": row, "col_px": col, "lon": lon, "lat": lat})
    path = tmp_path / "geo_calibration.json"
    path.write_text(json.dumps({"schema_version": 1, "calibrated": True, "anchors": anchors}) + "\n")
    return path


def test_export_without_georeferencing_stays_in_map_pixels():
    calibration = geoexport.load_geo_calibration(Path("/definitely/not/here.json"))
    assert calibration["calibrated"] is False

    geojson = geoexport.to_geojson(RUN, calibration=calibration)
    assert geojson["crs"]["properties"]["name"].startswith("CRSF map pixels")
    assert geojson["metadata"]["calibrated"] is False
    assert geojson["metadata"]["skeleton_geometry"] is True

    points = [feature for feature in geojson["features"] if feature["geometry"]["type"] == "Point"]
    lines = [feature for feature in geojson["features"] if feature["geometry"]["type"] == "LineString"]
    assert len(lines) == 7
    assert len(points) >= 100
    for feature in points:
        x, y = feature["geometry"]["coordinates"]
        assert 0.0 <= x <= MAP_WIDTH
        assert 0.0 <= y <= MAP_HEIGHT

    kml = geoexport.to_kml(RUN, calibration=calibration)
    root = ET.fromstring(kml)
    assert root.tag.endswith("kml")
    assert root.find(".//{*}GroundOverlay") is None
    placemarks = root.findall(".//{*}Placemark")
    assert len(placemarks) == len(points) + len(lines)


def test_synthetic_georeferencing_round_trips(tmp_path):
    calibration = geoexport.load_geo_calibration(synthetic_calibration(tmp_path))
    assert calibration["calibrated"] is True
    assert calibration["transform"]["max_residual_m"] < 0.5

    geojson = geoexport.to_geojson(RUN, calibration=calibration)
    assert "84" in geojson["crs"]["properties"]["name"]

    depot = next(feature for feature in geojson["features"]
                 if feature["properties"].get("kind") == "depot")
    row, col = geoexport.load_store_positions()[0]
    expected_lon, expected_lat = ground_truth(row, col)
    assert depot["geometry"]["coordinates"][0] == pytest.approx(expected_lon, abs=1e-6)
    assert depot["geometry"]["coordinates"][1] == pytest.approx(expected_lat, abs=1e-6)

    corners = geoexport.image_corners(calibration["transform"])
    lons = [corner[0] for corner in corners]
    lats = [corner[1] for corner in corners]
    # The fitted metres-per-pixel must match the synthetic 0.0001 deg/px scale.
    assert abs(lons[1] - lons[0]) == pytest.approx(STEP * MAP_WIDTH, rel=1e-3)
    assert abs(lats[2] - lats[0]) == pytest.approx(STEP * MAP_HEIGHT, rel=1e-3)

    kml = geoexport.to_kml(RUN, calibration=calibration)
    root = ET.fromstring(kml)
    overlay = root.find(".//{*}GroundOverlay")
    assert overlay is not None
    box = overlay.find(".//{*}LatLonBox")
    assert float(box.find("{*}north").text) >= float(box.find("{*}south").text)


def test_trip_polylines_follow_the_skeleton_and_start_at_the_depot():
    solution = geoexport.load_solution(RUN)
    chains = geoexport.skeleton_polylines(solution["routes"])
    depot = geoexport.load_store_positions()[0]

    assert len(chains) == 7
    for chain in chains:
        assert len(chain) > 20                      # skeleton geometry, not seven straight lines
        assert chain[0] == (float(depot[0]), float(depot[1]))
        for row, col in chain:
            assert 0.0 <= col <= MAP_WIDTH
            assert 0.0 <= row <= MAP_HEIGHT


def test_export_files_are_written(tmp_path):
    geojson_path = geoexport.write_export(RUN, fmt="geojson", out=tmp_path / "run.geojson",
                                          calibration_path=Path("/definitely/not/here.json"))
    kml_path = geoexport.write_export(RUN, fmt="kml", out=tmp_path / "run.kml",
                                      calibration_path=Path("/definitely/not/here.json"))
    json.loads(geojson_path.read_text())
    ET.fromstring(kml_path.read_text())

    with pytest.raises(ValueError):
        geoexport.write_export(RUN, fmt="shp", out=tmp_path / "run.shp")
