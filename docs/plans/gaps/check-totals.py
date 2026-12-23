#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Check that every failing test is in exactly one gap group.

Reads the group lists in docs/plans/gaps/tests/*.txt (one line per test: a kind,
a tab and the test id; kinds are wpt-case, wpt-reftest, which is a page of
web-platform-tests: a reference test or a crash test, and layouttest) and checks
that no test is in two groups and that every group has a brief next to it. When the
engine result of a run is there (build/.margen-engine/result/wpt/results.tsv and
layouttests/results.tsv), it also checks that the lists hold exactly the tests that
failed in that run, and prints the ones that are missing or no longer fail (a test
that is fixed, or one that is new).

Usage: check-totals.py [--result DIR]
Exit status: 0 when the lists are consistent (and match the result, if given), 1 otherwise.
"""
import argparse
import collections
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent.parent


def read_lists():
    seen = {}
    problems = []
    counts = collections.Counter()
    for f in sorted((HERE / "tests").glob("*.txt")):
        if not (HERE / (f.stem + ".md")).exists():
            problems.append(f"{f.name}: no brief {f.stem}.md")
        for line in f.read_text().splitlines():
            if not line:
                continue
            kind, _, tid = line.partition("\t")
            key = (kind, tid)
            if key in seen:
                problems.append(f"{tid}: in {seen[key]} and {f.stem}")
            seen[key] = f.stem
            counts[kind] += 1
    return seen, counts, problems


def failing(result):
    out = set()
    wpt = result / "wpt" / "results.tsv"
    if wpt.exists():
        for line in wpt.read_text().splitlines():
            cols = line.split("\t")
            if len(cols) >= 3 and cols[2] != "PASS":  # FAIL, ERROR, CRASH or TIMEOUT
                out.add(("wpt-case" if " | " in cols[0] else "wpt-reftest", cols[0]))
    lt = result / "layouttests" / "results.tsv"
    if lt.exists():
        for line in lt.read_text().splitlines():
            cols = line.split("\t")
            if len(cols) >= 2 and cols[1] == "FAIL":
                out.add(("layouttest", cols[0]))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--result", default=str(ROOT / "build" / ".margen-engine" / "result"))
    args = ap.parse_args()
    seen, counts, problems = read_lists()
    print("groups:", len(list((HERE / "tests").glob("*.txt"))), "tests:", sum(counts.values()), dict(counts))
    result = Path(args.result)
    if (result / "wpt" / "results.tsv").exists() or (result / "layouttests" / "results.tsv").exists():
        fails = failing(result)
        for key in sorted(fails - set(seen)):
            problems.append(f"{key[1]}: fails in the result but is in no group")
        for key in sorted(set(seen) - fails):
            problems.append(f"{key[1]}: in group {seen[key]} but does not fail in the result")
    else:
        print("no engine result at", result, "- only the lists were checked")
    for p in problems:
        print(p)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
