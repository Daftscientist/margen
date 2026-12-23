#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Run the curated web-platform-tests subset against the integrated engine and compare it with the baseline.

The subset (tests/wpt/README.md) has two halves, each with its own result and its own expected results.

The engine tests, in AREAS, need no JavaScript engine and run on the integrated engine (tests/wpt/baseline.tsv):
  - the reference tests of the areas' directories, as written, through margen_reftest (scripts/run-reftests.py);
  - testharness.js tests whose data can be read without running them (scripts/verify/wpt_cases.py): margen_wpt
    performs each case with the engine's DOM and CSSOM.
The script tests are every other testharness.js page of the in-scope directories, run as written under Bun with Margen's
own window and document through the C interface of libmargen (scripts/verify/wpt-bun/; tests/wpt/script/, whose compact form
scripts/verify/wpt_script_baseline.py describes). They need Bun and libmargen.so (MARGEN_LIBRARY).

Writes to --out:
  results.tsv    engine tests: id <TAB> area <TAB> status (PASS FAIL ERROR CRASH TIMEOUT), sorted by id
  details.tsv    engine tests: id <TAB> status <TAB> detail, for every case that did not pass
  areas.json     engine tests: per area and overall: passed, total (read by scripts/verify/wpt-readme.py)
  bun-*          script tests (scripts/verify/wpt-bun/run.py)
  compare.txt    the comparison with the expected results
Exit status 1 when a case listed as passing does not pass, or a listed case or page is missing from the run.

Usage: scripts/verify/wpt.py --out DIR [--workers N] [--update-baseline] [--bun auto|require|off|only]
                             [--traces DIR] [--pages FILE | --shard I/N]       (BUILD_DIR selects the build tree)

--bun auto (the default) runs the script tests too when `bun` is on PATH and MARGEN_LIBRARY names libmargen.so, and says so
when it cannot (scripts/verify/wpt-bun/margen-wpt-bun runs them on its own). `require` fails at once without them, `off`
leaves them out, and `only` runs them alone (the engine tests need the integrated engine's build). --traces writes each
page's trace of calls into the C interface, for the binding replayers. --pages runs the listed pages only (with --bun
only). --shard I/N (with --bun only) runs the I-th of N equal parts of the pages, to spread them over machines: each part is
compared with the expected results of its own pages, and scripts/verify/wpt-bun/combine.py puts the parts together, checks
that none is missing and compares the whole.
--update-baseline writes the expected results of the half that ran, or with --pages of those pages, if nothing got worse.
A page that is no longer a script test (it was removed, or the engine tests read it now) is taken out of tests/wpt/script/
with wpt_script_baseline.py --take.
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
import wpt_script_baseline  # noqa: E402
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


def update_script_baseline(results, pages, causes=None):
    """Writes tests/wpt/script/ with this run's results for `pages`, every other page as it was; causes, when the run had
    every page, go beside it."""
    expected = {page: p for page, p in wpt_script_baseline.read().items() if page not in pages}
    expected.update(wpt_script_baseline.from_results(results))
    wpt_script_baseline.write(expected, wpt_script_baseline.scope_directory_of())
    if causes is not None:
        wpt_script_baseline.write_causes(causes)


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
    ap.add_argument("--update-baseline", action="store_true", help="write the expected results from this run")
    ap.add_argument("--bun", choices=("auto", "require", "off", "only"), default="auto",
                    help="whether the script tests run (see above)")
    ap.add_argument("--traces", help="with the script tests: write each page's trace of C calls into this directory")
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

    lines, failed, said = [], False, []
    if args.bun != "only":
        engine_lines, engine_failed, summary = run_engine_tests(args)
        lines += ["engine tests, against tests/wpt/baseline.tsv"] + engine_lines
        failed = engine_failed
        said.append("engine tests: %d of %d passed (%.1f%%)" % (
            summary["passed"], summary["total"], 100.0 * summary["passed"] / max(1, summary["total"])))
    available, library = bun_available()
    if args.bun in ("require", "only") and not available:
        print("the script tests cannot run: they need bun on PATH and MARGEN_LIBRARY naming libmargen.so (docs/TESTING.md)")
        return 1
    if args.bun != "off" and available:
        script_lines, script_failed, (passed, total) = run_script_tests(args, library, shard)
        lines += ["script tests, against tests/wpt/script/"] + script_lines
        failed = failed or script_failed
        said.append("script tests: %d of %d passed (%.1f%%)" % (passed, total, 100.0 * passed / max(1, total)))
    else:
        lines.append("script tests: not run and NOT CHECKED (they need bun on PATH and MARGEN_LIBRARY naming libmargen.so; "
                     "scripts/verify/wpt-bun/margen-wpt-bun runs them)")
    with open(os.path.join(args.out, "compare.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines[:60]))
    print("wpt subset: %s in %.0f s; %s" % ("; ".join(said), time.time() - start,
          "REGRESSED against the expected results" if failed else "no regression against the expected results"))
    return 1 if failed else 0


def run_engine_tests(args):
    """Runs the engine tests; returns (the lines of the comparison, whether it is worse, areas.json's content)."""
    results = {}  # id -> (area, status)
    details = {}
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
        if not failed:
            write_baseline(results)
        lines.append("baseline NOT updated: this run has regressions" if failed else "wrote %s" % os.path.relpath(BASELINE, ROOT))
    return lines, failed, summary


def run_script_tests(args, library, shard):
    """Runs the script tests; returns (the lines of the comparison, whether it is worse, (passed, total))."""
    runner = _bun_runner()
    selected = bun_pages(WPT)
    pages = selected
    if args.pages:
        with open(args.pages) as f:
            pages = [line.strip() for line in f if line.strip() and not line.startswith("#")]
    if shard:
        pages = runner.shard_of(selected, *shard)
        with open(os.path.join(args.out, "bun-shard.json"), "w") as f:
            json.dump({"shard": shard[0], "of": shard[1], "pages": len(pages), "selected": len(selected)}, f)
    print("script tests: %d pages" % len(pages), flush=True)
    results, page_results = runner.run_all(pages, library, WPT, args.out, args.traces, args.workers * 2)
    with open(os.path.join(args.out, "bun-summary.txt")) as f:
        print(f.read(), end="", flush=True)
    expected = wpt_script_baseline.read()
    if args.pages or shard:
        # Only what this run could have run. A run of every page is compared with every listed page, so one that is no longer
        # selected is missed.
        expected = {page: p for page, p in expected.items() if page in set(pages)}
    lines, failed = wpt_script_baseline.compare(results, expected)
    if args.update_baseline:
        if not failed:
            update_script_baseline(results, set(pages), None if args.pages or shard else runner.count_causes(page_results))
        lines.append("expected results NOT updated: this run has regressions" if failed else
                     "wrote %s" % os.path.relpath(wpt_script_baseline.DIRECTORY, ROOT))
    return lines, failed, (sum(s == "PASS" for s in results.values()), len(results))


if __name__ == "__main__":
    sys.exit(main())
