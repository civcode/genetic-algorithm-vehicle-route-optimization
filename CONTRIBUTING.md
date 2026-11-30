# Contributing

Rules summarized from §17 of `work/port-to-cpp-concept.md`.

## Branch model

| Branch | Role |
|---|---|
| `main` | always releasable; the code state behind every published number. Protected: PR-only, no force-push. |
| `feat/<scope>-<name>` | one feature or plan phase, e.g. `feat/vrp-splitter-dp`, `feat/reference-pack` |
| `fix/<name>` | defect fixes and gate regressions; must include the test that previously failed |
| `perf/<name>` | parallelization work (oneTBB phase); must carry before/after timings |
| `parity/<name>` | golden-value regeneration; changes land in `reference/` with updated `checksums.txt` |
| `chore/`, `docs/` | tooling, configuration, documentation |

Branches are short-lived (days), branched from `main` and rebased onto it before merge.
Milestone tags: `v0.0-concept`, `v0.1-frozen-data`, `v0.2-graph-exact`, `v0.3-splitter-parity`,
`v0.4-sequential-core`, `v0.5-toolchain-visuals`, `v0.6-benchmarks-statistics`, `v0.7-parallel-tbb`.

## Commit messages

Conventional Commits, imperative mood, with the affected gate or concept section in the body:

```
feat(vrp): capacity-constrained splitting DP with predecessor table (V4)
test(graph): reproduce legacy optPathData distances from the edge list (V1)
perf(trips): parallel per-route optimisation via task arena (V8)
```

## Pull requests

1. State which validation gates (V0–V8) the PR satisfies; CI runs them in the `cpp-ci` container.
2. Required checks: build, C++ unit tests (CTest/Catch2), pytest suites, gates V0–V4.
   Gates V5–V7 run nightly.
3. **Parity-sensitive** changes — splitting DP, GA operators, RNG keying, distance rounding — must
   attach the parity evidence described in §15.2 of the concept document before merge.
4. Changes to `data/` or `reference/` update `checksums.txt` (and `docker/deps-manifest.json` if a
   dependency pin moves) in the same commit.
5. Measurement artifacts (`results/run.json` with container image digest, oneTBB version, thread
   counts) are committed together with the commit that produced them.

## Environment

* C++ is built and run only inside Docker containers (`work/port-cpp/docker/`); nothing is installed
  system-wide. Dependencies are pinned via CMake `FetchContent`.
* Python tooling runs in a project venv with a pinned `requirements.txt`.
* Never commit: `data/`, `exports/`, `build-*/`, `.venv/`, `.env`, dependency tarballs.

## What is allowed to change

The C++ core is sequential-first: any change must keep the `ExecutionPolicy` seam intact and must not
introduce shared mutable state in the fitness path (no global RNG chain, double-buffered generations,
deterministic reductions). See §5 of the concept document.
