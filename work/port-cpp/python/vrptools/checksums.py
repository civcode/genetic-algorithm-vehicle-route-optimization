"""Write sha256 checksums for the frozen data, reference and legacy trees."""
from __future__ import annotations

from pathlib import Path

from .legacy import sha256
from .benchmarks import BENCHMARK_DIR
from .paths import DATA_DIR, REFERENCE_DIR, REPO_ROOT

TRACKED_DIRS = [DATA_DIR, REFERENCE_DIR, BENCHMARK_DIR, REPO_ROOT / "legacy" / "matlab"]


def write_checksums(extra: list[Path] | None = None) -> Path:
    """One manifest (reference/checksums.txt) covering data/, reference/ and legacy/matlab/."""
    lines: list[str] = []
    roots = list(TRACKED_DIRS) + list(extra or [])
    for root in roots:
        if not root.exists():
            continue
        for path in sorted(p for p in root.rglob("*") if p.is_file()):
            if path.name == "checksums.txt":
                continue
            rel = path.relative_to(REPO_ROOT)
            lines.append(f"{sha256(path)}  {rel}")
    out = REFERENCE_DIR / "checksums.txt"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(lines) + "\n")
    return out


def verify(checksum_file: Path) -> list[str]:
    bad: list[str] = []
    for line in checksum_file.read_text().splitlines():
        digest, _, rel = line.partition("  ")
        path = REPO_ROOT / rel
        if not path.is_file():
            bad.append(f"missing: {rel}")
        elif sha256(path) != digest:
            bad.append(f"changed: {rel}")
    return bad
