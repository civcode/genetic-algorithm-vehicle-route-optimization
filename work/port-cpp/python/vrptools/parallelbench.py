"""Gate V8 evidence: is the oneTBB backend bit-identical to the sequential one, and how fast is it?

The C++ side is already deterministic by construction (every RNG draw is keyed by seed, stage, generation
and individual or pair index, and the population update order stays sequential), but a construction argument
is not a measurement. `vrptools parallel-bench` runs the same configuration and seed once per backend and
thread budget, then compares costs, trip counts, per-trip lengths and evaluation counts exactly.

Bundles land in results/parallel-<label>-<backend><threads>/ and the summary in
results/parallel-<label>-bench.json, which is what vrptools gate-status reads for gate V8.
"""

from __future__ import annotations

import json
from pathlib import Path

from .paths import RESULTS_DIR
from .results import RunResult, load_run
from .runner import run_once

#: The thread ladder of the V8 determinism matrix.
DEFAULT_THREADS = (1, 2, 4, 8, 16)


def _record(directory: Path) -> dict:
    run: RunResult = load_run(directory)
    runtime = run.run.get("runtime", {})
    return {
        "bundle": directory.name,
        "backend": runtime.get("backend"),
        "threads": runtime.get("threads_observed"),
        "threads_requested": runtime.get("threads_requested"),
        "wall_ms": run.wall_ms,
        "evaluations": runtime.get("evaluations"),
        "tsp_px": run.tsp_px,
        "total_px": run.total_px,
        "trips": len(run.routes),
        "trip_px": [round(route.tour_distance_px, 6) for route in run.routes],
    }


def _signature(record: dict) -> tuple:
    """Everything a run must agree on for the parallel backend to be a faithful replacement."""
    return (record["tsp_px"], record["total_px"], record["trips"], tuple(record["trip_px"]), record["evaluations"])


def run_bench(
    *,
    config: str,
    instance: str | None = None,
    seed: int,
    threads: tuple[int, ...] = DEFAULT_THREADS,
    label: str | None = None,
) -> dict:
    label = label or f"{config.rsplit('.', 1)[0]}-{instance or '711'}-{seed}"

    reference = run_once(config=config, seed=seed, instance=instance, backend="sequential",
                         out_name=f"parallel-{label}-sequential")
    records = [_record(reference)]
    for count in threads:
        # The container is rebuilt once; the rest of the matrix reuses that build.
        directory = run_once(config=config, seed=seed, instance=instance, backend="tbb", threads=count,
                             out_name=f"parallel-{label}-tbb{count}", build=(count == threads[0]))
        records.append(_record(directory))

    baseline = records[0]["wall_ms"]
    for record in records[1:]:
        record["speedup_vs_sequential"] = round(baseline / record["wall_ms"], 3) if record["wall_ms"] else None

    signature = _signature(records[0])
    disagreements = [
        {"bundle": record["bundle"], "expected": signature, "got": _signature(record)}
        for record in records[1:]
        if _signature(record) != signature
    ]
    best = max((record for record in records[1:] if record["speedup_vs_sequential"]),
               key=lambda record: record["speedup_vs_sequential"], default=None)

    summary = {
        "schema_version": 1,
        "label": label,
        "config": config,
        "instance": instance or "711",
        "seed": seed,
        "runs": records,
        "deterministic": not disagreements,
        "disagreements": disagreements,
        "best_speedup": best["speedup_vs_sequential"] if best else None,
        "best_speedup_threads": best["threads"] if best else None,
    }
    write_summary(label, summary)
    return summary


def write_summary(label: str, summary: dict) -> Path:
    path = RESULTS_DIR / f"parallel-{label}-bench.json"
    path.write_text(json.dumps(summary, indent=2) + "\n")
    return path


def summarize_existing(label: str) -> dict:
    """Rebuild a bench summary from bundles that already exist, without running the solver again."""
    directories = sorted(d for d in RESULTS_DIR.glob(f"parallel-{label}-*") if d.is_dir())
    records = [_record(directory) for directory in directories]
    if not records:
        raise FileNotFoundError(f"no parallel-{label}-* bundles under {RESULTS_DIR}")
    records.sort(key=lambda record: (record["backend"] != "sequential", record["threads"] or 0))
    baseline = records[0]["wall_ms"]
    for record in records[1:]:
        record["speedup_vs_sequential"] = round(baseline / record["wall_ms"], 3) if record["wall_ms"] else None
    signature = _signature(records[0])
    disagreements = [
        {"bundle": record["bundle"], "expected": signature, "got": _signature(record)}
        for record in records[1:]
        if _signature(record) != signature
    ]
    best = max((record for record in records[1:] if record.get("speedup_vs_sequential")),
               key=lambda record: record["speedup_vs_sequential"], default=None)
    summary = {
        "schema_version": 1,
        "label": label,
        "config": records[0]["bundle"].split("-")[-1],
        "instance": "711" if "711" in label else label.split("-")[0],
        "seed": 20090614,
        "runs": records,
        "deterministic": not disagreements,
        "disagreements": disagreements,
        "best_speedup": best["speedup_vs_sequential"] if best else None,
        "best_speedup_threads": best["threads"] if best else None,
    }
    write_summary(label, summary)
    return summary


def render_bench(summary: dict) -> str:
    lines = [
        f"parallel bench {summary['label']} (config {summary['config']}, instance {summary['instance']}, "
        f"seed {summary['seed']})"
    ]
    for record in summary["runs"]:
        speed = f"{record['speedup_vs_sequential']:>6.2f}x" if record.get("speedup_vs_sequential") else "   -   "
        lines.append(
            f"  {record['backend']:<11} threads {str(record['threads']):>4}  wall {record['wall_ms']:>11.1f} ms  "
            f"{speed}  total {record['total_px']:>10.1f} px  trips {record['trips']}  "
            f"evals {record['evaluations']}"
        )
    lines.append(f"  determinism: {'identical across all runs' if summary['deterministic'] else 'MISMATCH'}")
    for gap in summary["disagreements"][:4]:
        lines.append(f"    {gap['bundle']}: {gap['got']} != {gap['expected']}")
    return "\n".join(lines)
