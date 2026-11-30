"""Read the artifacts written by `vrp-cli` (run.json, solution.json, solution.csv).

One run is one directory under results/, so a seed sweep is a list of directories and every figure or
report is written next to the run it describes.
"""
from __future__ import annotations

import csv
import json
from dataclasses import dataclass, field
from pathlib import Path
from typing import Iterator

from .paths import PX_PER_KM, RESULTS_DIR


def px_to_km(px: float) -> float:
    """Cost conversion for presentation only; pixels stay the authoritative unit."""
    return px / PX_PER_KM


@dataclass
class StageReport:
    name: str
    population_size: int
    generations: int
    evaluations: int
    wall_ms: float
    best_px: float
    init_mode: str
    two_opt: bool
    history: list[dict] = field(default_factory=list)

    @property
    def history_generations(self) -> list[int]:
        return [int(record["generation"]) for record in self.history]

    @property
    def history_best_px(self) -> list[float]:
        return [float(record["best_px"]) for record in self.history]

    @property
    def history_mean_px(self) -> list[float]:
        return [float(record["mean_px"]) for record in self.history]

    @property
    def history_worst_px(self) -> list[float]:
        return [float(record["worst_px"]) for record in self.history]


@dataclass
class Route:
    route_id: int
    store_ids: list[int]
    stores: int
    truck_demand: float
    tour_distance_px: float
    operating_time_h: float
    legs: list[dict] = field(default_factory=list)

    @property
    def tour_distance_km(self) -> float:
        return px_to_km(self.tour_distance_px)


@dataclass
class RunResult:
    """A single pipeline run and everything the toolchain needs to validate and plot it."""

    directory: Path
    run: dict
    solution: dict
    stages: list[StageReport]
    routes: list[Route]

    @property
    def name(self) -> str:
        return self.directory.name

    @property
    def instance(self) -> str:
        return str(self.run.get("instance", {}).get("name", ""))

    @property
    def seed(self) -> int:
        return int(self.run.get("runtime", {}).get("seed", 0))

    @property
    def config_name(self) -> str:
        return str(self.run.get("provenance", {}).get("config", ""))

    @property
    def backend(self) -> str:
        return str(self.run.get("runtime", {}).get("backend", ""))

    @property
    def tsp_px(self) -> float:
        return float(self.run["results"]["tsp_px"])

    @property
    def total_px(self) -> float:
        return float(self.run["results"]["total_px"])

    @property
    def total_km(self) -> float:
        return px_to_km(self.total_px)

    @property
    def trips(self) -> int:
        return int(self.run["results"]["trips"])

    @property
    def trip_lengths_px(self) -> list[float]:
        return [float(value) for value in self.run["results"]["trip_lengths_px"]]

    @property
    def trip_lengths_km(self) -> list[float]:
        return [px_to_km(value) for value in self.trip_lengths_px]

    @property
    def evaluations(self) -> int:
        return int(self.run["runtime"].get("evaluations", 0))

    @property
    def wall_ms(self) -> float:
        return float(self.run["runtime"].get("wall_ms", 0.0))

    @property
    def limit_violations(self) -> list[str]:
        return [str(item) for item in self.run["results"].get("limit_violations", [])]

    @property
    def stage(self) -> StageReport:
        """Convenience accessor for the VRP stage, which carries the gate-relevant history."""
        for stage in self.stages:
            if stage.name == "vrp":
                return stage
        return self.stages[0]

    def figure_dir(self) -> Path:
        return self.directory / "figures"

    def csv_rows(self) -> list[dict]:
        path = self.directory / "solution.csv"
        if not path.is_file():
            return []
        with path.open(newline="") as handle:
            return list(csv.DictReader(handle))


def load_run(directory: Path) -> RunResult:
    directory = Path(directory)
    run_path = directory / "run.json"
    solution_path = directory / "solution.json"
    if not run_path.is_file():
        raise FileNotFoundError(f"no run.json in {directory}")
    run = json.loads(run_path.read_text())
    solution = json.loads(solution_path.read_text()) if solution_path.is_file() else {}

    stages = [
        StageReport(
            name=str(stage["name"]),
            population_size=int(stage["population_size"]),
            generations=int(stage["generations"]),
            evaluations=int(stage["evaluations"]),
            wall_ms=float(stage["wall_ms"]),
            best_px=float(stage["best_px"]),
            init_mode=str(stage.get("init_mode", "")),
            two_opt=bool(stage.get("two_opt", False)),
            history=list(stage.get("history", [])),
        )
        for stage in run.get("stages", [])
    ]
    routes = [
        Route(
            route_id=int(route["route_id"]),
            store_ids=[int(node) for node in route.get("store_ids", [])],
            stores=int(route.get("stores", 0)),
            truck_demand=float(route.get("truck_demand", 0.0)),
            tour_distance_px=float(route.get("tour_distance_px", 0.0)),
            operating_time_h=float(route.get("operating_time_h", 0.0)),
            legs=list(route.get("legs", [])),
        )
        for route in solution.get("routes", [])
    ]
    return RunResult(directory=directory, run=run, solution=solution, stages=stages, routes=routes)


def iter_runs(results_dir: Path = RESULTS_DIR) -> Iterator[RunResult]:
    """Yield every run directory that contains a run.json, sorted by name."""
    if not results_dir.is_dir():
        return
    for candidate in sorted(results_dir.iterdir()):
        if candidate.is_dir() and (candidate / "run.json").is_file():
            yield load_run(candidate)


def find_run(name_or_path: str, results_dir: Path = RESULTS_DIR) -> RunResult:
    """Accept either a directory path or the directory name inside results/."""
    direct = Path(name_or_path)
    if (direct / "run.json").is_file():
        return load_run(direct)
    candidate = results_dir / name_or_path
    if (candidate / "run.json").is_file():
        return load_run(candidate)
    raise FileNotFoundError(
        f"no run directory with a run.json for {name_or_path!r}; run `vrptools run` first"
    )
