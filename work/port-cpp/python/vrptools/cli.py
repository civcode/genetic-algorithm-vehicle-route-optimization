"""vrptools: conversion, validation and golden-value tools for the VRP port (no optimisation logic)."""
from __future__ import annotations

import argparse
import json
import sys

from .checksums import verify, write_checksums
from .benchmarks import export_benchmarks
from .convert import convert
from .freeze import freeze
from .paths import DATA_DIR, REFERENCE_DIR, REPO_ROOT
from .benchmarks import BENCHMARK_DIR
from .rebuild import rebuild
from .validate import validate


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="vrptools", description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("convert", help="legacy .mat -> data/*.csv contracts")
    sub.add_parser("validate", help="schema and physical sanity checks")
    sub.add_parser("rebuild", help="rebuild distances from the road skeleton, compare to legacy (V1/V2)")
    sub.add_parser("freeze", help="write golden values and expected bands into reference/")
    sub.add_parser("benchmarks", help="export archived benchmark instances as plain-text contracts")
    checksums = sub.add_parser("checksums", help="write sha256 manifest for data/, reference/, legacy/")
    checksums.add_argument("--verify", action="store_true", help="verify an existing manifest")
    sub.add_parser("all", help="convert + validate + rebuild + freeze + checksums")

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
