"""vrptools: conversion, validation and golden-value tools for the VRP port (no optimisation logic)."""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from .checksums import verify, write_checksums
from .benchmarks import export_benchmarks
from .convert import convert
from .freeze import freeze
from .paths import DATA_DIR, REFERENCE_DIR, REPO_ROOT, RESULTS_DIR
from .benchmarks import BENCHMARK_DIR
from .rebuild import rebuild
from .validate import validate


def _analyse(directory) -> None:
    """Run the analysis chain on a freshly produced run directory."""
    from .compare import compare_run, render_compare
    from .mapplot import plot_routes
    from .plots import plot_all
    from .report import write_report
    from .results import load_run

    run = load_run(directory)
    print(render_compare(compare_run(run)))
    for path in plot_all(run) + plot_routes(run):
        print(f"figure: {path.relative_to(REPO_ROOT)}")
    print(f"report: {write_report(run).relative_to(REPO_ROOT)}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="vrptools", description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("convert", help="legacy .mat -> data/*.csv contracts")
    sub.add_parser("validate", help="schema and physical sanity checks")
    sub.add_parser("rebuild", help="rebuild distances from the road skeleton, compare to legacy (V1/V2)")
    sub.add_parser("freeze", help="write golden values and expected bands into reference/")
    sub.add_parser("benchmarks", help="export archived benchmark instances as plain-text contracts")
    checksums = sub.add_parser("checksums", help="write sha256 manifest for data/, reference/, legacy/")
    gate = sub.add_parser("gate-status", help="regenerate reference/gate-status.json from the stored artifacts")
    gate.add_argument("--no-write", action="store_true", help="print the table without touching reference/")

    calibrate = sub.add_parser("calibrate",
                               help="px/km calibration, the archived operating-time model, gate V7 band")
    calibrate.add_argument("--stores", type=int, default=188, help="store count used by the integer stop fit")
    calibrate.add_argument("--no-write", action="store_true", help="print the calibration without touching reference/")

    metrics = sub.add_parser("bench-metrics",
                             help="re-score benchmark sweeps on the CVRPLIB rounded EUC_2D metric")
    metrics.add_argument("sweeps", nargs="+", help="sweep directories, e.g. results/benchmark_pop40-A-n32-k5-sweep")
    metrics.add_argument("--write-reference", action="store_true",
                         help="also write reference/benchmark_metric.json (metric conventions and best-known costs)")

    export = sub.add_parser("export", help="GeoJSON / KML export of a solved run (pixel CRS until georeferenced)")
    export.add_argument("run", help="result bundle directory, e.g. results/reference-parity_full-20090614")
    export.add_argument("--format", choices=("geojson", "kml", "both"), default="geojson")
    export.add_argument("--out", default=None, help="output file (default: <run-dir>/<run>.<format>)")
    export.add_argument("--calibration", default=None,
                        help="georeferencing JSON with >=2 (row_px, col_px) -> (lon, lat) anchors")
    checksums.add_argument("--verify", action="store_true", help="verify an existing manifest")
    run = sub.add_parser("run", help="run vrp-cli in the cpp-dev container and store the artifacts")
    run.add_argument("--config", default="parity_code.json", help="configuration file name in cpp/config/")
    run.add_argument("--seed", type=int, default=20090614)
    run.add_argument("--instance", default=None, help="711 or a benchmark name (overrides the config)")
    run.add_argument("--generations", type=int, default=None, help="override every stage budget (diagnostics)")
    run.add_argument("--backend", default=None, choices=["sequential", "tbb"])
    run.add_argument("--threads", type=int, default=None)
    run.add_argument("--name", default=None, help="run directory name under results/")
    run.add_argument("--no-build", action="store_true", help="skip the cmake build step")
    run.add_argument("--no-analysis", action="store_true", help="skip compare/plot/map/report for the run")

    sweep = sub.add_parser("sweep", help="run one configuration over a seed range (gate V6 input)")
    sweep.add_argument("--config", default="smoke.json")
    sweep.add_argument("--seeds", type=int, default=10, help="number of seeds starting at --seed")
    sweep.add_argument("--seed", type=int, default=1)
    sweep.add_argument("--instance", default=None)
    sweep.add_argument("--generations", type=int, default=None)
    sweep.add_argument("--backend", default=None, choices=["sequential", "tbb"])
    sweep.add_argument("--threads", type=int, default=None)
    sweep.add_argument("--parallel-seeds", type=int, default=1,
                      help="solve this many seeds concurrently with vrp-cli sweep (needs a oneTBB build)")

    bench = sub.add_parser("parallel-bench", help="gate V8: determinism and speed-up across backends and thread budgets")
    bench.add_argument("--config", default="parity_code.json")
    bench.add_argument("--instance", default=None)
    bench.add_argument("--seed", type=int, default=20090614)
    bench.add_argument("--threads", default="1,2,4,8,16", help="comma separated thread budgets")
    bench.add_argument("--label", default=None, help="name for the result bundles")

    seedbench = sub.add_parser("seed-bench",
                               help="gate V8: determinism and speed-up of concurrent independent seeds")
    seedbench.add_argument("--config", default="benchmark.json")
    seedbench.add_argument("--instance", default=None)
    seedbench.add_argument("--seed", type=int, default=20090614)
    seedbench.add_argument("--seeds", type=int, default=8, help="how many seeds the sweep solves")
    seedbench.add_argument("--workers", default="1,2,4,8,16", help="comma separated seed worker counts")
    seedbench.add_argument("--label", default=None, help="name for the result bundles")

    for name, help_text in (
        ("compare", "compare a run with the published legacy results (V5/V7)"),
        ("plot", "convergence and per-trip charts for a run"),
        ("map", "route overlay on the legacy map for a run"),
        ("report", "Markdown summary of a run"),
    ):
        tool = sub.add_parser(name, help=help_text)
        tool.add_argument("run", help="run directory name under results/, or a path to one")
        if name == "map":
            tool.add_argument("--per-trip", action="store_true", help="also write one figure per trip")
            tool.add_argument("--crop", type=int, default=None, help="crop to this many pixels around the depot")
            tool.add_argument("--study-area", action="store_true",
                              help="crop to the bright study region of the map instead of the whole tile")
            tool.add_argument("--no-numbers", action="store_true", help="skip store numbers")

    args = parser.parse_args(argv)

    if args.cmd == "convert":
        meta = convert()
        print(f"converted: {meta['node_count']} nodes, {meta['skeleton_node_count']} skeleton nodes, "
              f"{meta['road_edge_count']} road edges -> {DATA_DIR}")
    elif args.cmd == "validate":
        report = validate()
        print(f"validate: {'OK' if report['ok'] else 'FAILED'} ({len(report['checks'])} checks)")
        for err in report["errors"]:
            print("  error:", err)
        if not report["ok"]:
            return 1
    elif args.cmd == "rebuild":
        report = rebuild()
        v1, v2 = report["v1_single_source_tree"], report["v2_pairwise_matrix"]
        print(f"V1 tree: max diff {v1['max_abs_diff_px']:.6f} px, predecessors {v1['predecessor_agreement']:.4f}, "
              f"unreachable {v1['unreachable_python']} (legacy {v1['unreachable_legacy']})")
        print(f"V2 matrix: max diff {v2['max_abs_diff_px']:.3f} px, share within 1 px {v2['share_within_1_px']:.4f}, "
              f"min/mean/max {v2['rebuilt_min_px']:.0f}/{v2['rebuilt_mean_px']:.0f}/{v2['rebuilt_max_px']:.0f} px")
        print(f"rebuild: {'OK' if report['ok'] else 'FAILED'} -> {REFERENCE_DIR / 'rebuild_report.json'}")
        if not report["ok"]:
            return 1
    elif args.cmd == "freeze":
        stats = freeze()
        print(f"frozen: {stats}")
    elif args.cmd == "benchmarks":
        records = export_benchmarks()
        for record in records:
            print(f"  {record['name']:<10} nodes={record['nodes']:<4} capacity={record['capacity']:<4} "
                  f"optimal={record['optimal_cost_from_archive']}")
        print(f"exported {len(records)} benchmark instances -> {BENCHMARK_DIR}")
    elif args.cmd == "checksums":
        target = REFERENCE_DIR / "checksums.txt"
        if args.verify:
            bad = verify(target)
            print(f"checksums verify: {'OK' if not bad else 'FAILED'}")
            for item in bad:
                print("  ", item)
            return 1 if bad else 0
        out = write_checksums()
        print(f"wrote {out.relative_to(REPO_ROOT)}")
    elif args.cmd == "bench-metrics":
        from .benchmetrics import render_scores, score_sweep, write_metric_reference

        rows = []
        for sweep in args.sweeps:
            candidate = Path(sweep)
            if not candidate.exists() and candidate.parts and candidate.parts[0] == "results":
                candidate = candidate.relative_to("results")
            directory = candidate if candidate.exists() else RESULTS_DIR / candidate
            try:
                rows.append(score_sweep(directory))
            except (FileNotFoundError, RuntimeError) as error:
                print(f"  skipped {sweep}: {error}")
        if rows:
            print(render_scores(rows))
        if args.write_reference:
            print(f"metric reference -> {write_metric_reference().relative_to(REPO_ROOT)}")
    elif args.cmd == "export":
        from .geoexport import load_geo_calibration, write_export

        calibration = load_geo_calibration(Path(args.calibration) if args.calibration else None)
        formats = ("geojson", "kml") if args.format == "both" else (args.format,)
        for fmt in formats:
            out = write_export((Path(args.run) if Path(args.run).is_absolute() else RESULTS_DIR / args.run),
                               fmt=fmt, out=Path(args.out) if args.out else None,
                               calibration_path=Path(args.calibration) if args.calibration else None)
            print(f"{fmt} ({'WGS84' if calibration['calibrated'] else 'map pixels'}) -> {out}")
        if not calibration["calibrated"]:
            print(f"  note: {calibration['reason']}")
    elif args.cmd == "calibrate":
        from .calibrate import calibrate as run_calibration
        from .calibrate import render_calibration, write_calibration

        summary = run_calibration(total_stores=args.stores)
        if not args.no_write:
            path = write_calibration()
            print(f"calibration -> {path.relative_to(REPO_ROOT)}")
        print(render_calibration(summary))
    elif args.cmd == "gate-status":
        from .gatestatus import build_gate_status, render_gate_status, write_gate_status

        status = build_gate_status()
        if not args.no_write:
            path = write_gate_status()
            print(f"gate status -> {path.relative_to(REPO_ROOT)}")
        print(render_gate_status(status))
    elif args.cmd == "run":
        from .runner import run_once
        directory = run_once(
            config=args.config, seed=args.seed, instance=args.instance, generations=args.generations,
            backend=args.backend, threads=args.threads, out_name=args.name, build=not args.no_build,
        )
        print(f"run written to {directory.relative_to(REPO_ROOT)}")
        if not args.no_analysis:
            _analyse(directory)
    elif args.cmd == "sweep":
        from .runner import sweep as run_sweep
        summary = run_sweep(
            config=args.config, seeds=list(range(args.seed, args.seed + args.seeds)), instance=args.instance,
            generations=args.generations, backend=args.backend, threads=args.threads,
            parallel_seeds=args.parallel_seeds,
        )
        stats = summary["statistics"]
        print(f"sweep {summary['config']} on {summary['instance']} over {stats['count']} seeds -> "
              f"{(RESULTS_DIR / summary['summary_dir']).relative_to(REPO_ROOT)}")
        print(f"  total px  min {stats['total_px_min']:.0f}  median {stats['total_px_median']:.0f}  "
              f"max {stats['total_px_max']:.0f}  stdev {stats['total_px_stdev']:.1f}")
        print(f"  trips     min {stats['trips_min']}  mode {stats['trips_mode']}  max {stats['trips_max']}")
    elif args.cmd == "parallel-bench":
        from .parallelbench import render_bench, run_bench

        summary = run_bench(
            config=args.config, instance=args.instance, seed=args.seed,
            threads=tuple(int(value) for value in args.threads.split(",") if value),
            label=args.label,
        )
        print(render_bench(summary))
    elif args.cmd == "seed-bench":
        from .parallelbench import render_seed_bench, seed_bench, write_summary

        summary = seed_bench(
            config=args.config, instance=args.instance, seed=args.seed, seeds=args.seeds,
            workers=tuple(int(value) for value in args.workers.split(",") if value),
            label=args.label,
        )
        print(render_seed_bench(summary))
        print(f"summary -> {write_summary(summary['label'], summary)}")
    elif args.cmd == "compare":
        from pathlib import Path as _Path

        from .compare import compare_run, compare_sweep, render_compare, render_sweep
        from .results import find_run

        candidate = RESULTS_DIR / args.run
        if not (candidate / "summary.json").is_file() and not (candidate / "run.json").is_file():
            candidate = _Path(args.run)
        if (candidate / "summary.json").is_file():
            print(render_sweep(compare_sweep(candidate)))
        else:
            print(render_compare(compare_run(find_run(args.run))))
    elif args.cmd == "plot":
        from .plots import plot_all
        from .results import find_run
        for path in plot_all(find_run(args.run)):
            print(f"figure: {path.relative_to(REPO_ROOT)}")
    elif args.cmd == "map":
        from .mapplot import plot_routes
        from .results import find_run
        for path in plot_routes(find_run(args.run), per_trip=args.per_trip, crop_radius=args.crop,
                                show_store_numbers=not args.no_numbers, study_area=args.study_area):
            print(f"figure: {path.relative_to(REPO_ROOT)}")
    elif args.cmd == "report":
        from .report import write_report
        from .results import find_run
        path = write_report(find_run(args.run))
        print(f"report: {path.relative_to(REPO_ROOT)}")
    elif args.cmd == "all":
        convert()
        print("converted")
        export_benchmarks()
        print("benchmarks exported")
        validate()
        rebuild()
        freeze()
        out = write_checksums()
        print(f"done; checksums -> {out.relative_to(REPO_ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
