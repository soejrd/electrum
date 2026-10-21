#!/usr/bin/env python3
"""Audit include dependencies of the reference drum-voice sources.

Answers three questions from the real tree, without guessing:

1. Which quoted #include directives resolve to no file anywhere?
2. Which voice translation units depend (directly or transitively) on headers
   under the untracked reference/out directory?
3. Which voices still compile when reference/out is physically removed?

The third check runs a real compiler over a copy of the tree with
reference/out deleted, so "blocked" means the toolchain actually refused,
not that a grep found a string.

Usage (from the repository root):
    python3 firmware/tools/md_dependency_audit.py [--json out.json]
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"')

# Mirrors firmware/CMakeLists.txt; reference/out is deliberately last so the
# audit can show what the tree looks like with and without it.
SEARCH_DIRS = [
    "reference/machines/common",
    "reference/machines/efm",
    "reference/machines/efm/bd",
    "reference/machines/pi",
    "reference/machines/pi/rc",
    "reference/machines/pi/bd",
    "reference/machines/trx",
    "reference/machines/trx/b2",
    "reference/machines/trx/ch",
    "reference/machines/trx/cp",
    "reference/machines/trx/oh",
    "reference/machines/trx/sd",
]


def iter_files(root: Path):
    for base in ("reference/machines", "reference/out"):
        for p in sorted((root / base).rglob("*")):
            if p.suffix in (".c", ".h"):
                yield p


def resolve(inc: str, origin: Path, extra: list[Path]) -> Path | None:
    # normpath so "../../../out/x.h" collapses to a real reference/out path;
    # is_relative_to() is purely lexical and would otherwise never match.
    for c in [origin.parent / inc, *(d / inc for d in extra)]:
        c = Path(os.path.normpath(c))
        if c.is_file():
            return c
    return None


def build_graph(root: Path, extra: list[Path]):
    """Map every file to the local files it includes, plus unresolved names."""
    graph: dict[Path, list[Path]] = {}
    unresolved: dict[str, list[str]] = {}
    for f in iter_files(root):
        deps: list[Path] = []
        for line in f.read_text(errors="ignore").splitlines():
            m = INCLUDE_RE.match(line)
            if not m:
                continue
            hit = resolve(m.group(1), f, extra)
            if hit is None:
                unresolved.setdefault(m.group(1), []).append(
                    f.relative_to(root).as_posix())
            else:
                deps.append(hit)
        graph[f] = deps
    return graph, unresolved


def closure(graph: dict[Path, list[Path]], start: Path) -> set[Path]:
    seen: set[Path] = set()
    stack = [start]
    while stack:
        node = stack.pop()
        for dep in graph.get(node, ()):
            if dep not in seen:
                seen.add(dep)
                stack.append(dep)
    return seen


def compile_probe(root: Path, cc: str, with_out: bool) -> dict[str, dict]:
    """Compile every md_*.c with reference/out present or removed."""
    include_flags: list[str] = []
    dirs = list(SEARCH_DIRS) + (["reference/out"] if with_out else [])
    src_root = root
    tmp: str | None = None
    if not with_out:
        tmp = tempfile.mkdtemp(prefix="md-audit-")
        dst = Path(tmp) / "reference"
        shutil.copytree(root / "reference", dst,
                        ignore=shutil.ignore_patterns("out"))
        src_root = Path(tmp)
    else:
        dst = root / "reference"

    for d in dirs:
        cand = src_root / d
        if cand.is_dir():
            include_flags += ["-I", str(cand)]
    # The relative ../../../out form must also resolve during the "with_out"
    # probe, which it does because we compile the real tree.

    results: dict[str, dict] = {}
    for f in sorted((dst / "machines").rglob("md_*.c")):
        obj = (Path(tmp) if tmp else root / "firmware" / "build") / (f.stem + ".o")
        obj.parent.mkdir(parents=True, exist_ok=True)
        proc = subprocess.run(
            [cc, "-c", "-std=c99", "-w", *include_flags, "-o", str(obj), str(f)],
            capture_output=True, text=True)
        key = f.relative_to(dst).as_posix()
        diag = ""
        if proc.returncode != 0:
            text = (proc.stderr or "").strip()
            diag = text.splitlines()[0][:240] if text else "compile failed"
        results[key] = {"ok": proc.returncode == 0, "diagnostic": diag}
    if tmp:
        shutil.rmtree(tmp, ignore_errors=True)
    return results


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".")
    ap.add_argument("--json", metavar="PATH")
    args = ap.parse_args()
    root = Path(args.root).resolve()
    cc = os.environ.get("CC", "cc")
    extra = [root / d for d in SEARCH_DIRS if (root / d).is_dir()]

    graph, unresolved = build_graph(root, extra)
    out_dir = root / "reference" / "out"

    direct: dict[str, list[str]] = {}
    transitively: dict[str, list[str]] = {}
    for f in sorted((root / "reference/machines").rglob("md_*.c")):
        rel = f.relative_to(root).as_posix()
        own = [d.name for d in graph.get(f, ()) if d.is_relative_to(out_dir)]
        if own:
            direct[rel] = sorted(own)
        deps = {d.name for d in closure(graph, f) if d.is_relative_to(out_dir)}
        if deps:
            transitively[rel] = sorted(deps)

    results = compile_probe(root, cc, with_out=True)
    blocked = compile_probe(root, cc, with_out=False)

    print("=" * 78)
    print("MD voice dependency audit")
    print("=" * 78)
    print(f"scanned {len(graph)} source/header files under reference/")
    print()
    print(f"INCLUDE DIRECTORIES ON THE RUNTIME SEARCH PATH ({len(extra)})")
    for d in extra:
        print(f"  {d.relative_to(root)}")
    print()
    print("MISSING INCLUDES (resolved to no file anywhere)")
    if unresolved:
        for inc, users in sorted(unresolved.items()):
            print(f"  {inc}  needed by {', '.join(sorted(users))}")
    else:
        print("  none")
    print()
    print("VOICES DEPENDING ON reference/out TABLES")
    print(f"  directly:      {len(direct)}")
    for v in sorted(direct):
        print(f"    {v} -> {', '.join(direct[v])}")
    print(f"  transitively:  {len(transitively)}")
    for v in sorted(transitively):
        if v not in direct:
            print(f"    {v} -> {', '.join(transitively[v])}")
    print()
    with_ok = sum(1 for r in results.values() if r["ok"])
    without_ok = sum(1 for r in blocked.values() if r["ok"])
    print(f"COMPILE PROBE  with reference/out   : {with_ok}/{len(results)} voices ok")
    print(f"COMPILE PROBE  without reference/out: {without_ok}/{len(blocked)} voices ok")
    for v, r in sorted(blocked.items()):
        if not r["ok"]:
            print(f"  BLOCKED  {v}")
            print(f"           {r['diagnostic']}")
    failing = [v for v, r in sorted(results.items()) if not r["ok"]]
    for v in failing:
        print(f"  FAIL(with out) {v}: {results[v]['diagnostic']}")

    if args.json:
        Path(args.json).write_text(json.dumps({
            "search_path": [d.relative_to(root).as_posix() for d in extra],
            "missing_includes": unresolved,
            "out_table_direct": direct,
            "out_table_transitive": transitively,
            "compile_with_out": results,
            "compile_without_out": blocked,
        }, indent=2, sort_keys=True) + "\n")
        print(f"\nwrote {args.json}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
