"""Figures for a run: convergence curves and per-trip distance/load charts."""
from __future__ import annotations

from pathlib import Path

import matplotlib

matplotlib.use("Agg")           # headless container use
import matplotlib.pyplot as plt

from .results import RunResult


def plot_convergence(run: RunResult) -> Path:
    """Best/mean/worst cost per generation for every stage, one row of subplots per stage."""
    ga_stages = [stage for stage in run.stages if stage.generations > 0 and stage.history]
    figure, axes = plt.subplots(len(ga_stages), 1, figsize=(9, 3.2 * max(1, len(ga_stages))), squeeze=False)
    for axis, stage in zip(axes[:, 0], ga_stages):
        generations = stage.history_generations
        axis.plot(generations, stage.history_best_px, label="best", linewidth=1.4)
        axis.plot(generations, stage.history_mean_px, label="mean", linewidth=1.0, alpha=0.8)
        axis.plot(generations, stage.history_worst_px, label="worst", linewidth=1.0, alpha=0.6)
        axis.set_yscale("log")
        axis.set_title(f"stage {stage.name}: {stage.generations} generations x {stage.population_size}")
        axis.set_xlabel("generation")
        axis.set_ylabel("tour cost (px, log scale)")
        axis.grid(True, alpha=0.3)
        axis.legend()
    figure.suptitle(f"convergence, {run.instance}, seed {run.seed}")
    figure.tight_layout()
    path = run.figure_dir() / "convergence.png"
    path.parent.mkdir(parents=True, exist_ok=True)
    figure.savefig(path, dpi=110)
    plt.close(figure)
    return path


def plot_trips(run: RunResult) -> Path:
    """Trip length and trip load, the two quantities the 2009 deck reported per truck."""
    trips = [route.route_id for route in run.routes]
    lengths = [route.tour_distance_px for route in run.routes]
    loads = [route.truck_demand for route in run.routes]
    hours = [route.operating_time_h for route in run.routes]

    figure, axes = plt.subplots(1, 3, figsize=(12, 3.8), squeeze=False)
    axes[0][0].bar(trips, lengths, color="#3b6ea5")
    axes[0][0].set_title("trip length")
    axes[0][0].set_xlabel("trip")
    axes[0][0].set_ylabel("px")

    capacity = float(run.run["instance"]["capacity"])
    axes[0][1].bar(trips, loads, color="#c0504d")
    axes[0][1].axhline(capacity, linestyle="--", color="black", linewidth=1.0, label=f"capacity {capacity:.0f}")
    axes[0][1].set_title("trip load vs capacity")
    axes[0][1].set_xlabel("trip")
    axes[0][1].set_ylabel("demand units")
    axes[0][1].legend()

    axes[0][2].bar(trips, hours, color="#4f8a4f")
    axes[0][2].set_title("operating time (legacy k1 model)")
    axes[0][2].set_xlabel("trip")
    axes[0][2].set_ylabel("hours")

    figure.suptitle(f"{len(run.routes)} trips, total {run.total_px:.0f} px, seed {run.seed}")
    figure.tight_layout()
    path = run.figure_dir() / "trips.png"
    path.parent.mkdir(parents=True, exist_ok=True)
    figure.savefig(path, dpi=110)
    plt.close(figure)
    return path


def plot_all(run: RunResult) -> list[Path]:
    return [plot_convergence(run), plot_trips(run)]
