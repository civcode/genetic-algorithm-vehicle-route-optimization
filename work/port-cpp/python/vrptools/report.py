"""Markdown summary of a run: configuration, provenance, stages, trips and gate comparison."""
from __future__ import annotations

from .compare import compare_run, render_compare
from .paths import PX_PER_KM
from .results import RunResult, px_to_km


def render_report(run: RunResult) -> str:
    comparison = compare_run(run)
    lines = [
        f"# Run report: {run.name}",
        "",
        f"- instance: `{run.instance}` ({run.run['instance']['stores']} stores + depot)",
        f"- config: `{run.config_name}`",
        f"- seed: `{run.seed}`, backend: `{run.backend}`",
        f"- tool: `{run.run['tool']['name']} {run.run['tool']['version']}` ({run.run['tool']['toolchain']})",
        f"- evaluations: {run.evaluations}, wall time: {run.wall_ms / 1000.0:.1f} s",
        f"- cost unit: map pixel; presentation conversion {PX_PER_KM:.1f} px/km",
        f"- data digest: `{run.run['provenance']['data_digest']}`",
        f"- config digest: `{run.run['provenance']['config_sha256']}`",
        "",
        "## Stages",
        "",
        "| stage | population | generations | evaluations | wall (s) | best (px) | init | 2-opt |",
        "|---|---|---|---|---|---|---|---|",
    ]
    for stage in run.stages:
        lines.append(
            f"| {stage.name} | {stage.population_size} | {stage.generations} | {stage.evaluations} | "
            f"{stage.wall_ms / 1000.0:.2f} | {stage.best_px:.0f} | {stage.init_mode} | "
            f"{'on' if stage.two_opt else 'off'} |"
        )

    lines += [
        "",
        "## Result",
        "",
        f"- TSP tour: {run.tsp_px:.0f} px ({px_to_km(run.tsp_px):.2f} km)",
        f"- VRP total: {run.total_px:.0f} px ({run.total_km:.2f} km) over {run.trips} trips",
        f"- capacity: {run.run['instance']['capacity']:.0f}, total demand: "
        f"{run.run['instance']['total_demand']:.0f}",
        "",
        "| trip | stores | demand | length px | length km | operating time h |",
        "|---|---|---|---|---|---|",
    ]
    for route in run.routes:
        lines.append(
            f"| {route.route_id} | {route.stores} | {route.truck_demand:.0f} | "
            f"{route.tour_distance_px:.0f} | {route.tour_distance_km:.2f} | {route.operating_time_h:.2f} |"
        )

    if run.limit_violations:
        lines += ["", "## Limit violations", ""] + [f"- {item}" for item in run.limit_violations]

    lines += ["", "## Comparison with the published legacy results", "", "```", render_compare(comparison), "```", ""]

    figures = sorted(path.name for path in run.figure_dir().glob("*.png")) if run.figure_dir().is_dir() else []
    if figures:
        lines += ["## Figures", ""] + [f"![{name}]({'figures/' + name})" for name in figures]
    return "\n".join(lines) + "\n"


def write_report(run: RunResult) -> "Path":
    from pathlib import Path

    text = render_report(run)
    path: Path = run.directory / "report.md"
    path.write_text(text)
    return path
