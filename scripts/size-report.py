#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Measure release products on Depot and compare their byte counts. See docs/SIZE.md."""
import argparse
import graphlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUDGET = ROOT / "scripts/size-budget.tsv"
ENGINE = "margen_render"


def packages():
    """Order workspace packages after their libraries to make build times easier to read."""
    metadata = subprocess.check_output(
        ["cargo", "metadata", "--locked", "--no-deps", "--format-version", "1"], cwd=ROOT
    )
    members = json.loads(metadata)["packages"]
    names = {package["name"] for package in members}
    graph = graphlib.TopologicalSorter()
    for package in sorted(members, key=lambda p: p["name"]):
        # Test-only packages use the engine exclusively through dev-dependencies.
        # Other dev-dependencies can form cycles (paintlist and textshape).
        test_only = package["name"] in {"engine-tests", "leaf-compare"}
        deps = sorted(d["name"] for d in package["dependencies"]
                      if d.get("path") and d["name"] in names and (test_only or d["kind"] != "dev"))
        graph.add(package["name"], *deps)
    return list(graph.static_order())


# margen-build exports only /out. Add a measurement step after all of its
# builds and tests. The secret and compiler cache mounts end before this RUN.
MEASURE = r"""
RUN set -eu; cd target/release; \
    for c in $CRATES; do \
      if [ "$c" = html-to-png ]; then \
        strip -o /tmp/stripped "$c"; file=/tmp/stripped; \
      else \
        file="lib$(echo "$c" | tr - _).rlib"; \
      fi; \
      bytes=$(stat -c %s "$file"); printf '%s\t%s\n' "$c" "$bytes"; \
    done > /out/sizes.tsv; \
    rustc --version > /out/toolchain.txt; clang++-20 --version >> /out/toolchain.txt
"""


def measure_with_depot(args):
    """DEPOT_BIN hook for scripts/margen-build. Keep the original context allowlist."""
    recipe = Path(".depot/cargo.Dockerfile")
    index = args.index("-f") + 1
    if args[index] != str(recipe):
        raise ValueError("expected the margen-build Cargo recipe")
    before, marker, after = recipe.read_text().partition("\nFROM scratch\n")
    if not marker:
        raise ValueError("cannot find the Cargo export stage")
    with tempfile.TemporaryDirectory(dir=".margen-build") as directory:
        measured = Path(directory) / recipe.name
        measured.write_text(before + MEASURE + marker + after)
        shutil.copyfile(str(recipe) + ".dockerignore", str(measured) + ".dockerignore")
        args[index] = str(measured)
        return subprocess.call(["depot", *args])


def byte_counts(lines, expected, source):
    """Match by name and require exactly one nonempty product per expected row."""
    counts = {}
    for number, line in enumerate(lines, 1):
        if line.startswith("#"):
            continue
        match = re.fullmatch(r"([\w-]+)\t([1-9][0-9]*)", line)
        if not match:
            raise ValueError(f"{source} line {number}: expected name, tab, positive byte count")
        name, size = match.groups()
        if name in counts:
            raise ValueError(f"{source} line {number}: duplicate {name}")
        counts[name] = int(size)
    require_names(counts, expected, source)
    return counts


def require_names(rows, expected, source):
    missing = set(expected) - rows.keys()
    extra = rows.keys() - set(expected)
    if missing or extra:
        raise ValueError(f"{source}: missing {sorted(missing)}, unexpected {sorted(extra)}")


def crate_times(lines, expected):
    seconds = {}
    for line in lines:
        match = re.fullmatch(r"([\w-]+) build=OK (\d+)s test=OK \d+s tests_passed=\d+", line)
        if not match or match[1] in seconds:
            raise ValueError(f"failed, malformed or repeated result: {line}")
        seconds[match[1]] = int(match[2])
    require_names(seconds, expected, "results.txt")
    return seconds


def engine_time(summary):
    # margen-engine records the exec status separately from its own exit code.
    match = re.search(r"^build: OK, \d+ steps \((\d+) s\)", summary, re.MULTILINE)
    if not match or "exec: exit 0" not in summary.splitlines():
        raise ValueError("missing successful engine build or measurement in summary.txt")
    return int(match[1])


def report(sizes, seconds, limits):
    print("| Product | Bytes | Limit | Bytes left | Build (s) | Result |")
    print("|---|---:|---:|---:|---:|---|")
    failed = False
    for name, size in sizes.items():
        remaining = limits[name] - size
        result = "OVER" if remaining < 0 else "OK"
        failed |= remaining < 0
        print(f"| {name} | {size:,} | {limits[name]:,} | {remaining:,} | {seconds[name]} | {result} |")
    if failed:
        print(f"Size budget exceeded. See docs/SIZE.md before changing {BUDGET.name}.", file=sys.stderr)
    return int(failed)


def measure_icu(profile, output_dir):
    """Measure a standalone ICU 74 data package, leaving system libraries untouched."""
    libdir = subprocess.check_output(["pkg-config", "--variable=libdir", "icu-uc"], text=True).strip()
    library = Path(libdir) / "libicudata.so.74"
    with tempfile.TemporaryDirectory(dir=ROOT) as directory:
        data = Path(directory) / "icudt74l.dat"
        subprocess.run(["objcopy", "-O", "binary", "--only-section=.rodata", library, data], check=True)

        def inventory():
            return set(subprocess.check_output(["icupkg", "-l", data], text=True).splitlines())

        items = inventory()
        if profile == "trimmed":
            # Keep all locales, break dictionaries, collation, converters and
            # date/number resources. icupkg checks the remaining dependencies.
            groups = ("lang/", "region/", "unit/", "rbnf/", "translit/")
            unused = {item for item in items if item.startswith(groups)
                      or item.endswith(".spp") or item == "confusables.cfu"}
            remove = Path(directory) / "remove.txt"
            remove.write_text("\n".join(sorted(unused)) + "\n")
            subprocess.run(["icupkg", "-r", remove, data], check=True)
            if not unused or inventory() != items - unused:
                raise ValueError("unexpected trimmed ICU contents")
            items -= unused
        if not {"uts46.nrm", "brkitr/word.brk", "brkitr/line.brk", "coll/ucadata.icu",
                "cnvalias.icu", "root.res"} <= items:
            raise ValueError("ICU package lacks required text or locale data")
        print(f"ICU 74 {profile}: {len(items)} items, {data.stat().st_size:,} bytes")
        if output_dir:
            output_dir.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(data, output_dir / data.name)


def selftest():
    from contextlib import redirect_stderr, redirect_stdout
    from io import StringIO
    from unittest import TestCase

    check = TestCase()
    sizes = byte_counts(["x\t10"], ["x"], "fixture")
    times = crate_times(["x build=OK 0s test=OK 1s tests_passed=2"], ["x"])
    with redirect_stdout(StringIO()), redirect_stderr(StringIO()):
        check.assertEqual(report(sizes, times, {"x": 10}), 0)
        check.assertEqual(report(sizes, times, {"x": 9}), 1)
    summary = "build: OK, 2 steps (12 s); ccache: hits\n"
    check.assertEqual(engine_time(summary + "exec: exit 0"), 12)
    check.assertRaises(ValueError, engine_time, summary + "exec: exit 1")
    check.assertRaises(ValueError, engine_time, "exec: exit 0")
    check.assertRaises(ValueError, crate_times, ["x build=OK 0s test=FAIL 1s tests_passed=2"], ["x"])
    check.assertRaises(ValueError, crate_times, [], ["x"])
    for rows in ([], ["x\t0"], ["x 1"], ["x\t1", "x\t2"], ["x\t1", "y\t1"]):
        check.assertRaises(ValueError, byte_counts, rows, ["x"], "fixture")
    print("Size report self-tests passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--packages", action="store_true", help="print the margen-build package list")
    action.add_argument("--check-crates", type=Path, metavar="DIR", help="check margen-build results")
    action.add_argument("--check-engine", type=Path, metavar="DIR", help="check margen-engine results")
    action.add_argument("--icu", choices=["trimmed", "full"], help="measure ICU 74 data on Ubuntu 24.04")
    action.add_argument("--selftest", action="store_true", help="test the checks and validate budget coverage")
    parser.add_argument("--budget", type=Path, default=BUDGET)
    parser.add_argument("--output-dir", type=Path, help="keep the measured --icu package here")
    args = parser.parse_args()
    if args.output_dir and not args.icu:
        parser.error("--output-dir requires --icu")
    if args.icu:
        return measure_icu(args.icu, args.output_dir)

    names = packages()
    if args.packages:
        print(*names)
        return
    limits = byte_counts(args.budget.read_text().splitlines(), names + [ENGINE], args.budget)
    if args.selftest:
        return selftest()
    if args.check_crates:
        directory = args.check_crates
        sizes = byte_counts((directory / "sizes.tsv").read_text().splitlines(), names, "sizes.tsv")
        times = crate_times((directory / "results.txt").read_text().splitlines(), names)
    else:
        directory = args.check_engine
        sizes = byte_counts((directory / "exec.log").read_text().splitlines(), [ENGINE], "exec.log")
        times = {ENGINE: engine_time((directory / "summary.txt").read_text())}
    return report(sizes, times, limits)


if __name__ == "__main__":
    try:
        if sys.argv[1:2] == ["build"]:
            sys.exit(measure_with_depot(sys.argv[1:]))
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"size-report: {error}")
