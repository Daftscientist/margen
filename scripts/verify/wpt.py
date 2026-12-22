#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Run the curated web-platform-tests subset against the integrated engine and compare it with the baseline.

The subset (tests/wpt/README.md) has twelve areas (the last holds the pages run under Bun) and three parts:

  - the reference tests of the areas' directories, which need no JavaScript and run as written through margen_reftest
    (scripts/run-reftests.py);
  - testharness.js tests whose data can be read without running them (scripts/verify/wpt_cases.py): margen_wpt
    performs each case with the engine's DOM and CSSOM;
  - every other testharness.js page of the in-scope directories, run as written under Bun with Margen's own window and
    document through the C interface of libmargen (scripts/verify/wpt-bun/). This part needs Bun and libmargen.so
    (MARGEN_LIBRARY); --bun chooses whether it runs.

Writes to --out:
  results.tsv    id <TAB> area <TAB> status (PASS FAIL ERROR CRASH TIMEOUT), sorted by id
  details.tsv    id <TAB> status <TAB> detail, for every case that did not pass
  areas.json     per area and overall: passed, total, of the tests this run made (read by scripts/verify/wpt-readme.py)
  compare.txt    the comparison with tests/wpt/baseline.tsv
Exit status 1 when a case the baseline lists as PASS does not pass, or a baseline case is missing from the run.

Usage: scripts/verify/wpt.py --out DIR [--workers N] [--update-baseline] [--bun auto|require|off|only]
                             [--traces DIR] [--pages FILE | --shard I/N]       (BUILD_DIR selects the build tree)

--bun auto (the default) runs the Bun part when `bun` is on PATH and MARGEN_LIBRARY names libmargen.so. When it cannot
run, the run says so and compares the other two parts only; results.tsv then has the Bun part's tests with their status
in the baseline, for the README's metrics, and the job that has Bun checks them (scripts/verify/wpt-bun/margen-wpt-bun).
`require` fails at once without them, `off` runs the other two parts only and leaves the Bun part's tests out of the
comparison, and `only` runs the Bun part alone (the other two need the integrated engine's build). --traces writes each
Bun page's trace of calls into the C interface, for the binding replayers. --pages runs the listed Bun pages only (with
--bun only). --shard I/N (with --bun only) runs the I-th of N equal parts of the Bun pages, to spread them over machines:
each part is compared with the baseline's rows of its own pages, and scripts/verify/wpt-bun/combine.py puts the parts
together and checks that none is missing.
With --bun only, --update-baseline changes only the Bun part's rows, and adds new rows; no other row changes.
"""
import argparse
import collections
import json
import os
import select
import shutil
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import wpt_cases  # noqa: E402

BUN_AREA = "Script tests run under Bun"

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
    (BUN_AREA, []),
]


def _bun_runner():
    sys.path.insert(0, os.path.join(HERE, "wpt-bun"))
    import run as bun_run  # noqa: E402  (scripts/verify/wpt-bun/run.py)
    return bun_run


def _scope():
    import importlib.util
    spec = importlib.util.spec_from_file_location("wpt_scope", os.path.join(HERE, "wpt-scope.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def pages_read_without_bun(wpt):
    """The test files the literal reader enrolls (wpt_cases.py), which the Bun part leaves to it."""
    cases, _ = wpt_cases.all_cases(wpt)
    scope = _scope()
    return {scope.test_file_of(c["id"]) for c in cases}


def bun_pages(wpt):
    """The pages the Bun part runs (scripts/verify/wpt-bun/run.py, select_pages)."""
    return _bun_runner().select_pages(wpt, pages_read_without_bun(wpt))


def bun_available():
    library = os.environ.get("MARGEN_LIBRARY")
    bun = shutil.which("bun") or (os.path.expanduser("~/.bun/bin/bun") if os.path.exists(os.path.expanduser("~/.bun/bin/bun")) else None)
    return bool(library and os.path.exists(library) and bun), library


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
    env = dict(os.environ, GSETTINGS_BACKEND="memory", LC_ALL="C.UTF-8")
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


def merge_baseline(results, keep):
    """Writes the baseline with this run's rows for the tests `keep(test)` says this run owns, every other row as it was."""
    merged = {t: ("", s) for t, s in read_baseline().items() if not keep(t)}
    merged.update({t: v for t, v in results.items() if keep(t)})
    write_baseline(merged)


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
    ap.add_argument("--bun", choices=("auto", "require", "off", "only"), default="auto",
                    help="whether the testharness.js pages run under Bun (see above)")
    ap.add_argument("--traces", help="with the Bun part: write each page's trace of C calls into this directory")
    ap.add_argument("--pages", help="with --bun only: run these Bun pages (one per line) instead of all of them")
    ap.add_argument("--shard", help="with --bun only: I/N, run the I-th of N parts of the Bun pages")
    args = ap.parse_args()
    if (args.pages or args.shard) and args.bun != "only":
        ap.error("--pages and --shard need --bun only")
    if args.pages and args.shard:
        ap.error("--pages and --shard exclude each other")
    shard = _bun_runner().parse_shard(args.shard) if args.shard else None
    os.makedirs(args.out, exist_ok=True)
    start = time.time()

    results = {}  # id -> (area, status)
    details = {}
    skipped = 0
    if args.bun != "only":
        cases, skipped = wpt_cases.all_cases(WPT)
        print("cases read from testharness tests: %d (%d helper calls with non-literal arguments left out)" % (len(cases), skipped), flush=True)
        case_results = run_cases(cases, args.workers, args.out)
        refs = reftests()
        print("reftests in the subset: %d" % len(refs), flush=True)
        ref_results = run_reftests(refs, args.workers, args.out)
        for case in cases:
            status, detail = case_results.get(case["id"], ("MISSING", ""))
            results[case["id"]] = (case["area"], status)
            if status != "PASS":
                details[case["id"]] = (status, detail)
        for test, area in refs.items():
            results[test] = (area, ref_results.get(test, "MISSING"))

    # The Bun part. Its tests are those whose file is one of its pages.
    selected = bun_pages(WPT)
    pages = selected
    if args.pages:
        with open(args.pages) as f:
            pages = [line.strip() for line in f if line.strip() and not line.startswith("#")]
    if shard:
        pages = _bun_runner().shard_of(selected, *shard)
        with open(os.path.join(args.out, "bun-shard.json"), "w") as f:
            json.dump({"shard": shard[0], "of": shard[1], "pages": len(pages), "selected": len(selected)}, f)
    bun_files = set(selected) | set(pages)
    scope = _scope()
    is_bun_test = lambda test: scope.test_file_of(test) in bun_files  # noqa: E731
    available, library = bun_available()
    bun_ran = False
    if args.bun in ("require", "only") and not available:
        print("the Bun part cannot run: it needs bun on PATH and MARGEN_LIBRARY naming libmargen.so (docs/TESTING.md)")
        return 1
    if args.bun != "off" and available:
        print("testharness.js pages under Bun: %d" % len(pages), flush=True)
        rows, page_results = _bun_runner().run_all(pages, library, WPT, args.out, args.traces, args.workers * 2)
        bun_ran = True
        for test, status in rows.items():
            results[test] = (BUN_AREA, status)
            if status != "PASS":
                details[test] = (status, "")
        with open(os.path.join(args.out, "bun-summary.txt")) as f:
            print(f.read(), end="", flush=True)
    # The enrolled Bun tests of a run without Bun. They go into results.tsv with their status in the baseline, so that the
    # README's metrics, which are made from it, cover every enrolled test; they count neither in this run's totals nor in
    # its comparison.
    carried = {}
    if args.bun == "auto" and not bun_ran:
        carried = {t: s for t, s in read_baseline().items() if is_bun_test(t)}
        print("the Bun part did not run (it needs bun on PATH and MARGEN_LIBRARY naming libmargen.so): its %d tests in the "
              "baseline are not checked by this run (scripts/verify/wpt-bun/margen-wpt-bun checks them); results.tsv has "
              "them with their status in the baseline" % len(carried), flush=True)

    written = dict({t: (BUN_AREA, s) for t, s in carried.items()}, **results)
    with open(os.path.join(args.out, "results.tsv"), "w", encoding="utf-8") as f:
        for test in sorted(written):
            f.write("%s\t%s\t%s\n" % (test, written[test][0], written[test][1]))
    with open(os.path.join(args.out, "details.tsv"), "w", encoding="utf-8") as f:
        for test in sorted(details):
            f.write("%s\t%s\t%s\n" % (test, details[test][0], details[test][1]))
    areas = collections.OrderedDict((area, {"passed": 0, "total": 0}) for area, _ in AREAS)
    for area, status in results.values():
        areas[area]["total"] += 1
        areas[area]["passed"] += status == "PASS"
    summary = {"areas": areas, "passed": sum(a["passed"] for a in areas.values()),
               "total": sum(a["total"] for a in areas.values()), "wpt_revision": open(os.path.join(ROOT, "tests", "reftests", "WPT_REV")).read().split()[-1],
               "left_out_not_literal": skipped, "in_results_from_baseline": len(carried)}
    with open(os.path.join(args.out, "areas.json"), "w") as f:
        json.dump(summary, f, indent=1)
    for area, counts in areas.items():
        print("  %-28s %6d / %-6d %5.1f%%" % (area, counts["passed"], counts["total"],
                                             100.0 * counts["passed"] / max(1, counts["total"])))

    baseline = read_baseline()
    if args.bun == "auto" and not bun_ran:
        baseline = {t: s for t, s in baseline.items() if t not in carried}
    elif args.bun == "off" or (args.bun == "only" and (args.pages or shard)):
        # Compare only what this run could have run.
        owned = (lambda t: not is_bun_test(t)) if args.bun == "off" else (lambda t: scope.test_file_of(t) in set(pages))
        baseline = {t: s for t, s in baseline.items() if owned(t)}
    elif args.bun == "only":
        baseline = {t: s for t, s in baseline.items() if is_bun_test(t)}
    lines, failed = compare(results, baseline)
    if carried:
        lines.insert(0, "NOT CHECKED: %d tests of the Bun part in the baseline (this run has no Bun)" % len(carried))
    if args.update_baseline:
        # Only a run without regressions may become the baseline: a regression is fixed, not accepted.
        if failed:
            lines.append("baseline NOT updated: this run has regressions")
        elif args.bun == "only":
            run_files = set(pages)
            merge_baseline(results, lambda t: scope.test_file_of(t) in run_files)
            lines.append("wrote %s (the Bun part's rows only)" % os.path.relpath(BASELINE, ROOT))
        elif args.bun == "off" or not bun_ran:
            merge_baseline(results, lambda t: not is_bun_test(t))
            lines.append("wrote %s (the Bun part's rows kept as they were)" % os.path.relpath(BASELINE, ROOT))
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
