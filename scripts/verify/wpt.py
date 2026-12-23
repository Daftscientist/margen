#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Run the curated web-platform-tests subset against the integrated engine and compare it with the baseline.

The subset (tests/wpt/README.md) has twelve areas. Three of its parts need no JavaScript and run as written: the
reference tests of the areas' directories, through margen_reftest (scripts/run-reftests.py). The rest are testharness.js
tests, which cannot run without a JavaScript engine; their data is read instead (scripts/verify/wpt_cases.py) and
margen_wpt performs each case with the engine's DOM and CSSOM.

Writes to --out:
  results.tsv    id <TAB> area <TAB> status (PASS FAIL ERROR CRASH TIMEOUT), sorted by id
  details.tsv    id <TAB> status <TAB> detail, for every case that did not pass
  areas.json     per area and overall: passed, total (read by scripts/verify/wpt-readme.py)
  compare.txt    the comparison with tests/wpt/baseline.tsv
Exit status 1 when a case the baseline lists as PASS does not pass, or a baseline case is missing from the run.

Usage: scripts/verify/wpt.py --out DIR [--workers N] [--update-baseline]   (BUILD_DIR selects the build tree)
"""
import argparse
import collections
import json
import os
import select
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import wpt_cases  # noqa: E402
sys.path.insert(0, os.path.join(ROOT, "tests", "fonts"))
import runner_fonts  # noqa: E402

WPT = os.path.join(ROOT, "third_party", "wpt")
BUILD_DIR = os.path.join(ROOT, os.environ.get("BUILD_DIR") or os.path.join("build", "htmlcss"))
BASELINE = os.path.join(ROOT, "tests", "wpt", "baseline.tsv")
CASE_TIMEOUT = 60.0

# The areas, in the README's order, and the reference-test directories each one includes.
AREAS = [
    ("HTML parsing", []),
    ("DOM", []),
    ("CSSOM", ["css/cssom/"]),
    ("Selectors", ["css/selectors/"]),
    ("Cascade and computed style", ["css/css-cascade/", "css/css-variables/"]),
    ("Conditional rules and media queries", ["css/css-conditional/", "css/mediaqueries/"]),
    ("Block and inline layout", ["css/CSS2/%s/" % d for d in (
        "normal-flow", "linebox", "floats", "floats-clear", "margin-padding-clear", "visudet", "visuren", "box-display",
        "text")]),
    (wpt_cases.ANIMATIONS_AREA, ["css/css-animations/", "css/css-transitions/", "web-animations/"]),
    ("Generated content and the box tree", ["css/css-content/", "css/css-pseudo/", "css/css-lists/", "css/css-display/",
                                            "css/CSS2/generate/", "css/CSS2/lists/"]),
    ("Flex, grid, tables, columns and positioning", ["css/css-flexbox/", "css/css-grid/", "css/css-tables/",
                                                     "css/css-multicol/", "css/css-position/"]),
    ("Painting and effects", ["css/css-backgrounds/", "css/css-borders/", "css/css-color/", "css/css-images/",
                              "css/css-transforms/", "css/compositing/", "css/css-masking/"]),
    (wpt_cases.SVG_AREA, ["svg/"]),
]


def reftests():
    """{test path: area} for the selected reftests (scripts/reftest-manifest.py's selection) in the areas' directories."""
    manifest = os.path.join(ROOT, "build", "reftests", "manifest.jsonl")
    generator = os.path.join(ROOT, "scripts", "reftest-manifest.py")
    # The manifest lists what is checked out, so it is as old as the scripts that choose the directories at the latest.
    inputs = [generator, os.path.join(ROOT, "scripts", "fetch-wpt.sh"), os.path.join(HERE, "fetch-suites.sh")]
    if not os.path.exists(manifest) or os.path.getmtime(manifest) < max(os.path.getmtime(p) for p in inputs):
        subprocess.run([sys.executable, "-I", generator], check=True, cwd=ROOT, stdout=subprocess.DEVNULL)
    with open(os.path.join(ROOT, "build", "reftests", "selected.txt")) as f:
        selected = [line.strip() for line in f if line.strip()]
    chosen = {}
    for path in selected:
        for area, prefixes in AREAS:
            if any(path.startswith(p) for p in prefixes):
                chosen[path] = area
    return chosen


def run_reftests(tests, workers, out):
    """Runs the reftests with scripts/run-reftests.py; returns {test: status}."""
    listing = os.path.join(out, "reftests.txt")
    with open(listing, "w") as f:
        f.write("".join(t + "\n" for t in sorted(tests)))
    env = dict(os.environ, BUILD_DIR=BUILD_DIR)
    with open(os.path.join(out, "reftests.log"), "w") as log:
        subprocess.run([sys.executable, "-I", os.path.join(ROOT, "scripts", "run-reftests.py"), "--tier", "full",
                        "--tests", listing, "--workers", str(workers), "--name", "wpt-subset"],
                       cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    results = {}
    with open(os.path.join(ROOT, "build", "reftests", "runs", "full-wpt-subset", "results.tsv")) as f:
        for line in f:
            test, status = line.rstrip("\n").split("\t")
            results[test] = status
    return results


def run_case_chunk(cases, env, stderr_log):
    """Runs margen_wpt over cases, restarting it after a crash or hang; returns {id: (status, detail)}."""
    binary = os.path.join(BUILD_DIR, "bin", "margen_wpt")
    results, remaining = {}, list(cases)
    while remaining:
        proc = subprocess.Popen([binary, "--root", WPT], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                stderr=stderr_log, env=env)
        payload = "".join(json.dumps({k: v for k, v in c.items() if k != "area"}, ensure_ascii=False) + "\n"
                          for c in remaining).encode()

        def feed():
            try:
                proc.stdin.write(payload)
                proc.stdin.close()
            except (BrokenPipeError, OSError):
                pass
        threading.Thread(target=feed, daemon=True).start()
        done, buffer, timed_out, fd = 0, b"", False, proc.stdout.fileno()
        while True:
            ready, _, _ = select.select([fd], [], [], CASE_TIMEOUT)
            if not ready:
                timed_out = True
                proc.kill()
                break
            data = os.read(fd, 65536)
            if not data:
                break
            buffer += data
            while b"\n" in buffer:
                line, buffer = buffer.split(b"\n", 1)
                fields = line.decode("utf-8", errors="replace").split("\t", 2)
                if len(fields) >= 2 and done < len(remaining):
                    results[remaining[done]["id"]] = (fields[1], fields[2] if len(fields) > 2 else "")
                    done += 1
        proc.wait()
        if done >= len(remaining):
            break
        culprit = remaining[done]
        results[culprit["id"]] = ("TIMEOUT" if timed_out else "CRASH", "exit=%s" % proc.returncode)
        remaining = remaining[done + 1:]
    return results


def run_cases(cases, workers, out):
    """Runs every case; the cases of one test file stay in one process and in their order, as the tests run them."""
    groups = collections.OrderedDict()
    for case in cases:
        key = case.get("page") or case["id"].split(" | ", 1)[0]
        groups.setdefault(key, []).append(case)
    # Largest groups first, so the workers finish together.
    queue = sorted(groups.values(), key=len, reverse=True)
    # The bundled fonts, as for the reftests: a computed value may depend on the metrics of the default font.
    env = runner_fonts.environment(os.path.join(out, "fonts.conf"), os.path.join(out, "fc-cache"))
    results, lock = {}, threading.Lock()
    stderr_log = open(os.path.join(out, "margen_wpt-stderr.log"), "ab")

    def work():
        while True:
            with lock:
                if not queue:
                    return
                group = queue.pop(0)
            part = run_case_chunk(group, env, stderr_log)
            with lock:
                results.update(part)

    threads = [threading.Thread(target=work) for _ in range(workers)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    return results


def read_baseline():
    baseline = {}
    if os.path.exists(BASELINE):
        with open(BASELINE, encoding="utf-8") as f:
            for line in f:
                if line.startswith("#") or not line.strip():
                    continue
                test, status = line.rstrip("\n").rsplit("\t", 1)
                baseline[test] = status
    return baseline


def write_baseline(results):
    with open(BASELINE, "w", encoding="utf-8") as f:
        f.write("# The web-platform-tests subset's expected results: test <TAB> status, sorted (tests/wpt/README.md).\n"
                "# A test listed as PASS must keep passing. Regenerate with scripts/verify/wpt.py --update-baseline after\n"
                "# a run that only gained passes; never to accept a regression.\n")
        for test in sorted(results):
            f.write("%s\t%s\n" % (test, results[test][1]))


def compare(results, baseline):
    """Lines describing the differences from the baseline, and whether any of them is a regression."""
    regressions = sorted(t for t, s in baseline.items() if s == "PASS" and results.get(t, (None, "MISSING"))[1] != "PASS")
    missing = sorted(t for t in baseline if t not in results)
    gained = sorted(t for t, (_, s) in results.items() if s == "PASS" and baseline.get(t) != "PASS")
    new = sorted(t for t in results if t not in baseline)
    lines = ["baseline: %d tests, %d passing" % (len(baseline), sum(1 for s in baseline.values() if s == "PASS")),
             "regressions (listed as PASS, did not pass): %d" % len(regressions)]
    lines += ["  REGRESSION %s: %s" % (t, results.get(t, (None, "MISSING"))[1]) for t in regressions]
    lines.append("missing from this run: %d" % len(missing))
    lines += ["  MISSING %s" % t for t in missing[:200]]
    lines.append("new passes (not PASS in the baseline): %d" % len(gained))
    lines += ["  GAINED %s" % t for t in gained[:200]]
    lines.append("tests not in the baseline: %d" % len(new))
    return lines, bool(regressions or missing)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True)
    ap.add_argument("--workers", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    ap.add_argument("--update-baseline", action="store_true", help="write tests/wpt/baseline.tsv from this run")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    start = time.time()

    cases, skipped = wpt_cases.all_cases(WPT)
    print("cases read from testharness tests: %d (%d helper calls with non-literal arguments left out)" % (len(cases), skipped), flush=True)
    case_results = run_cases(cases, args.workers, args.out)
    refs = reftests()
    print("reftests in the subset: %d" % len(refs), flush=True)
    ref_results = run_reftests(refs, args.workers, args.out)

    results = {}  # id -> (area, status)
    details = {}
    for case in cases:
        status, detail = case_results.get(case["id"], ("MISSING", ""))
        results[case["id"]] = (case["area"], status)
        if status != "PASS":
            details[case["id"]] = (status, detail)
    for test, area in refs.items():
        results[test] = (area, ref_results.get(test, "MISSING"))

    with open(os.path.join(args.out, "results.tsv"), "w", encoding="utf-8") as f:
        for test in sorted(results):
            f.write("%s\t%s\t%s\n" % (test, results[test][0], results[test][1]))
    with open(os.path.join(args.out, "details.tsv"), "w", encoding="utf-8") as f:
        for test in sorted(details):
            f.write("%s\t%s\t%s\n" % (test, details[test][0], details[test][1]))
    areas = collections.OrderedDict((area, {"passed": 0, "total": 0}) for area, _ in AREAS)
    for area, status in results.values():
        areas[area]["total"] += 1
        areas[area]["passed"] += status == "PASS"
    summary = {"areas": areas, "passed": sum(a["passed"] for a in areas.values()),
               "total": sum(a["total"] for a in areas.values()), "wpt_revision": open(os.path.join(ROOT, "tests", "reftests", "WPT_REV")).read().split()[-1],
               "left_out_not_literal": skipped}
    with open(os.path.join(args.out, "areas.json"), "w") as f:
        json.dump(summary, f, indent=1)
    for area, counts in areas.items():
        print("  %-28s %6d / %-6d %5.1f%%" % (area, counts["passed"], counts["total"],
                                             100.0 * counts["passed"] / max(1, counts["total"])))

    lines, failed = compare(results, read_baseline())
    if args.update_baseline:
        # Only a run without regressions may become the baseline: a regression is fixed, not accepted.
        if failed:
            lines.append("baseline NOT updated: this run has regressions")
        else:
            write_baseline(results)
            lines.append("wrote %s" % os.path.relpath(BASELINE, ROOT))
    with open(os.path.join(args.out, "compare.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines[:60]))
    print("wpt subset: %d of %d passed (%.1f%%) in %.0f s; %s" % (
        summary["passed"], summary["total"], 100.0 * summary["passed"] / max(1, summary["total"]), time.time() - start,
        "REGRESSED against tests/wpt/baseline.tsv" if failed else "no regression against tests/wpt/baseline.tsv"))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
