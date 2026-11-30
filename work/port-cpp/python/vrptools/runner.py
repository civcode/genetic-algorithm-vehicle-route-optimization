"""Drive `vrp-cli` inside the cpp-dev container and collect run directories (T6.1).

The container mounts work/port-cpp at /work, so a run written to /work/results/<name> lands in
work/port-cpp/results/<name> on the host and is immediately usable by compare/plot/map/report.
"""
from __future__ import annotations

import json
import statistics
import subprocess
from pathlib import Path

from .paths import PROJECT_ROOT, RESULTS_DIR

DOCKER_SCRIPT = PROJECT_ROOT / "scripts" / "docker.sh"
CLI_BUILD_DIR = "/work/build-ci"
CLI_TBB_BUILD_DIR = "/work/build-tbb"


def _command(config: str, seed: int, out_name: str, *, instance: str | None,
             generations: int | None, backend: str | None, threads: int | None,
             build: bool) -> str:
    # The oneTBB variant gets its own build tree and its own configure flag, so a determinism matrix does
    # not keep reconfiguring the sequential build back and forth.
    build_dir = CLI_TBB_BUILD_DIR if backend == "tbb" else CLI_BUILD_DIR
    parts = [f"cd /work/cpp &&"]
    if build:
        parts.append(
            f"cmake -B {build_dir} -S /work/cpp -G Ninja -DCMAKE_BUILD_TYPE=Release "
            f"-DVRP_ENABLE_TBB={'ON' if backend == 'tbb' else 'OFF'} >/dev/null && "
            f"cmake --build {build_dir} >/dev/null &&"
        )
    parts.append(f"{build_dir}/app/vrp-cli run --config config/{config}")
    parts.append(f"--seed {seed} --out /work/results/{out_name}")
    if instance:
        parts.append(f"--instance {instance}")
    if generations is not None:
        parts.append(f"--generations {generations}")
    if backend:
        parts.append(f"--backend {backend}")
    if threads:
        parts.append(f"--threads {threads}")
    return " ".join(parts)


def _sweep_command(config: str, seeds: list[int], *, instance: str | None, generations: int | None,
                   parallel_seeds: int, threads: int | None, build: bool,
                   out_dir: str = "/work/results") -> str:
    """One container, one build, N seeds: the C++ sweep command runs the seeds concurrently."""
    parts = ["cd /work/cpp &&"]
    if build:
        parts.append(
            f"cmake -B {CLI_TBB_BUILD_DIR} -S /work/cpp -G Ninja -DCMAKE_BUILD_TYPE=Release "
            f"-DVRP_ENABLE_TBB=ON >/dev/null && cmake --build {CLI_TBB_BUILD_DIR} >/dev/null &&"
        )
    parts.append(f"{CLI_TBB_BUILD_DIR}/app/vrp-cli sweep --config config/{config}")
    parts.append(f"--seed {seeds[0]} --seeds {len(seeds)} --parallel-seeds {parallel_seeds}")
    parts.append(f"--threads {threads or parallel_seeds} --out {out_dir}")
    if instance:
        parts.append(f"--instance {instance}")
    if generations is not None:
        parts.append(f"--generations {generations}")
    return " ".join(parts)


def _docker(*args: str, timeout: int) -> subprocess.CompletedProcess:
    if not DOCKER_SCRIPT.is_file():
        raise FileNotFoundError(f"{DOCKER_SCRIPT} is missing")
    return subprocess.run([str(DOCKER_SCRIPT), *args], capture_output=True, text=True, timeout=timeout)


def run_once(
    *,
    config: str,
    seed: int,
    instance: str | None = None,
    generations: int | None = None,
    backend: str | None = None,
    threads: int | None = None,
    out_name: str | None = None,
    build: bool = True,
    timeout: int = 3600,
) -> Path:
    stem = config.rsplit(".", 1)[0]
    # The instance belongs in the directory name: a sweep over several instances of the same
    # configuration must not overwrite its own runs.
    name = out_name or (f"{stem}-{instance}-{seed}" if instance else f"{stem}-{seed}")
    process = _docker(
        "run", "--rm", "cpp-dev", "bash", "-o", "pipefail", "-c",
        _command(config, seed, name, instance=instance, generations=generations,
                 backend=backend, threads=threads, build=build),
        timeout=timeout,
    )
    directory = RESULTS_DIR / name
    if not (directory / "run.json").is_file():
        raise RuntimeError(
            f"vrp-cli produced no run.json in {directory}\n"
            f"stdout:\n{process.stdout[-2000:]}\nstderr:\n{process.stderr[-2000:]}"
        )
    return directory


def summarise(records: list[dict]) -> dict:
    """Distribution statistics over a seed sweep: the input to gate V6."""
    if not records:
        raise ValueError("no runs to summarise")
    totals = [float(record["total_px"]) for record in records]
    trips = [int(record["trips"]) for record in records]
    return {
        "count": len(totals),
        "total_px_min": min(totals),
        "total_px_max": max(totals),
        "total_px_mean": statistics.fmean(totals),
        "total_px_median": statistics.median(totals),
        "total_px_stdev": statistics.pstdev(totals) if len(totals) > 1 else 0.0,
        "trips_min": min(trips),
        "trips_max": max(trips),
        "trips_mode": statistics.mode(trips),
        "evaluations_total": sum(int(record["evaluations"]) for record in records),
        "wall_ms_total": sum(float(record["wall_ms"]) for record in records),
        "runs_with_limit_violations": sum(1 for record in records if record.get("limit_violations")),
    }


def sweep(
    *,
    config: str,
    seeds: list[int],
    instance: str | None = None,
    generations: int | None = None,
    backend: str | None = None,
    threads: int | None = None,
    build_first: bool = True,
    timeout: int = 3600,
    parallel_seeds: int | None = None,
) -> dict:
    """Run the same configuration over a seed list and write a statistics summary (gate V6 input).

    With parallel_seeds > 1 the seeds are solved concurrently inside one container by `vrp-cli sweep`.
    Seeds share no state, so this changes wall-clock only: each per-seed bundle is identical to the same
    seed run on its own (covered by the C++ [sweep] tests).
    """
    from .results import load_run

    stem = config.rsplit(".", 1)[0]
    label = instance or "711"
    workers = int(parallel_seeds or 0)
    runs: list[Path] = []

    if workers > 1:
        if not seeds:
            raise ValueError("no seeds to sweep")
        process = _docker(
            "run", "--rm", "cpp-dev", "bash", "-o", "pipefail", "-c",
            _sweep_command(config, seeds, instance=instance, generations=generations,
                           parallel_seeds=workers, threads=threads, build=build_first),
            timeout=timeout,
        )
        runs = [RESULTS_DIR / f"{stem}-{label}-{seed}" for seed in seeds]
        missing = [str(directory) for directory in runs if not (directory / "run.json").is_file()]
        if missing:
            raise RuntimeError(
                "vrp-cli sweep produced no run.json for: " + ", ".join(missing) + "\n"
                f"stdout:\n{process.stdout[-2000:]}\nstderr:\n{process.stderr[-2000:]}"
            )
    else:
        for index, seed in enumerate(seeds):
            directory = run_once(
                config=config, seed=seed, instance=instance, generations=generations, backend=backend,
                threads=threads, build=build_first and index == 0, timeout=timeout,
            )
            runs.append(directory)

    records = []
    for directory in runs:
        run = load_run(directory)
        records.append({
            "run": run.name,
            "seed": run.seed,
            "instance": run.instance,
            "tsp_px": run.tsp_px,
            "total_px": run.total_px,
            "trips": run.trips,
            "trip_lengths_px": run.trip_lengths_px,
            "evaluations": run.evaluations,
            "wall_ms": run.wall_ms,
            "limit_violations": run.limit_violations,
        })

    summary_dir = RESULTS_DIR / f"{stem}-{label}-sweep"
    summary = {
        "schema_version": 1,
        "config": config,
        "config_stem": stem,
        "instance": label,
        "seeds": seeds,
        "runs": records,
        "statistics": summarise(records),
        "summary_dir": summary_dir.name,
        "run_directories": [run.name for run in runs],
        "parallel_seeds": workers,
    }
    summary_dir.mkdir(parents=True, exist_ok=True)
    (summary_dir / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    return summary
