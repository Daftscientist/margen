#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Run the curated web-platform-tests subset against the integrated engine and compare it with the baseline.

The subset (tests/wpt/README.md) has two halves, each with its own result and its own expected results.

The engine tests need no JavaScript engine and run on the integrated engine (tests/wpt/baseline.tsv). They are chosen from
the directories that tests/wpt/scope.tsv marks "in", by rules that read the test files and never the results:
  - every reference test without a script or another thing the engine job cannot run (RULES in scripts/reftest-manifest.py),
    as written, through margen_reftest (scripts/run-reftests.py);
  - every crash test without a script, by the same rules: the page is loaded, laid out and painted by margen_reftest;
  - testharness.js tests whose data can be read without running them (scripts/verify/wpt_cases.py): margen_wpt
    performs each case with the engine's DOM and CSSOM.
The script tests are every other testharness.js page of the in-scope directories, run as written under Bun with Margen's
own window and document through the C interface of libmargen (scripts/verify/wpt-bun/; tests/wpt/script/, whose compact form
scripts/verify/wpt_script_baseline.py describes). They need Bun and libmargen.so (MARGEN_LIBRARY).

Writes to --out:
  results.tsv    engine tests: id <TAB> area <TAB> status (PASS FAIL ERROR CRASH TIMEOUT), sorted by id
  details.tsv    engine tests: id <TAB> status <TAB> detail, for every test that did not pass
  reftests/      engine tests: scripts/run-reftests.py's files (edges.tsv has every comparison); reftests.log beside it
  areas.json     engine tests: per area and overall: passed, total (read by scripts/verify/wpt-readme.py)
  bun-*          script tests (scripts/verify/wpt-bun/run.py)
  compare.txt    the comparison with the expected results
Exit status 1 when a case listed as passing does not pass, or a listed case or page is missing from the run.

Usage: scripts/verify/wpt.py --out DIR [--workers N] [--update-baseline] [--bun auto|require|off|only]
                             [--traces DIR] [--pages FILE | --shard I/N]       (BUILD_DIR selects the build tree)
       scripts/verify/wpt.py --write-left-out    rewrite tests/wpt/left-out.tsv: per directory in scope, the applicable
                             tests that are not enrolled, counted by reason (needs the checkout, and no engine)

--bun auto (the default) runs the script tests too when `bun` is on PATH and MARGEN_LIBRARY names libmargen.so, and says so
when it cannot (on GitHub the engine workflow runs them, scripts/verify/wpt-bun/ci.sh). `require` fails at once without
them, `off` leaves them out, and `only` runs them alone (the engine tests need the integrated engine's build). --traces writes each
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
import concurrent.futures
import contextlib
import importlib.util
import json
import os
import re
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

LEFT_OUT = os.path.join(ROOT, "tests", "wpt", "left-out.tsv")
NEEDS_SCRIPT = os.path.join(ROOT, "tests", "wpt", "needs-script.tsv")


def _load_script(name, *path):
    """Loads a script whose file name has a dash in it."""
    spec = importlib.util.spec_from_file_location(name, os.path.join(ROOT, "scripts", *path))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


scope = _load_script("wpt_scope", "verify", "wpt-scope.py")
reftest_manifest = _load_script("reftest_manifest", "reftest-manifest.py")
reftest_runner = _load_script("run_reftests", "run-reftests.py")

# Why an applicable test is not enrolled, by the name of the rule (RULES in scripts/reftest-manifest.py, and those below).
LEFT_OUT_REASONS = {
    "script": "a page to draw that needs its script: the engine draws but runs no script, and Bun runs scripts but draws nothing",
    "print": "a test of printed pages, which are not in scope yet",
    "frame": "shows another document or a plugin (iframe, object, embed), which a program with a browser layer loads",
    "media": "shows video or audio, which Margen does not play",
    "canvas": "shows a canvas element, which Margen does not have yet",
    "remote": "loads something from another host, or compares with a page there",
    "missing": "its reference is not in the fetched checkout",
    "reference": "named as the reference of another test, and web-platform-tests does not run it by itself",
    "server": "a page that web-platform-tests' own server has to fill in ({{host}} and the like)",
    "no-result": "a script test that comes to no result in Margen's window under Bun, or tests what Bun supplies",
}
# The names of RULES that share a reason.
RULE_REASONS = {"reftest-wait": "script", "testharness": "script", "needs-script": "script", "iframe": "frame", "object": "frame",
                "embed": "frame", "video": "media", "audio": "media", "remote-url": "remote"}
# Its address is only filled in by the server, but the test says that the address must not be loaded, which holds either way.
SERVER_FILLED_ENROLLED = {"svg/embedded/image-embedding-nested-http-url.sub.html"}
EVENT_HANDLER = re.compile(r"<[^>]*\son[a-z]+\s*=", re.I)
CRASH_TEST_GROUP = 20


def _bun_runner():
    sys.path.insert(0, os.path.join(HERE, "wpt-bun"))
    import run as bun_run  # noqa: E402  (scripts/verify/wpt-bun/run.py)
    return bun_run


def pages_read_without_bun(wpt):
    """The test files the literal reader enrolls (wpt_cases.py), which the Bun part leaves to it."""
    cases, _ = wpt_cases.all_cases(wpt)
    return {scope.test_file_of(c["id"]) for c in cases}


def bun_pages(wpt):
    """The pages the Bun part runs (scripts/verify/wpt-bun/run.py, select_pages)."""
    return _bun_runner().select_pages(wpt, pages_read_without_bun(wpt))


def bun_available():
    library = os.environ.get("MARGEN_LIBRARY")
    bun = shutil.which("bun") or (os.path.expanduser("~/.bun/bin/bun") if os.path.exists(os.path.expanduser("~/.bun/bin/bun")) else None)
    return bool(library and os.path.exists(library) and bun), library


class Selection:
    """The applicable tests of a checkout that need no script to run, and the reason why each other one is left out.

    reftests    the reference tests to run, sorted
    nodes       {path: the file and its references}, for the reftests and every reference they lead to
    crash_tests the crash tests to run, sorted
    left_out    {path: a key of LEFT_OUT_REASONS} for the other reference and crash tests
    script      the testharness.js tests, which the literal reader (wpt_cases.py) or the Bun part may enroll"""

    def __init__(self, wpt):
        self.wpt = wpt
        self.reftests, self.crash_tests, self.script, self.left_out, self.nodes = [], [], [], {}, {}
        self._texts = {}
        needs_script = dict(reftest_manifest.load_needs_script(), **read_needs_script())
        for path in applicable_tests(wpt):
            text = self._text(path)
            refs = path.endswith(scope.MARKUP) and self._node(path)["refs"]
            if not refs and (path.endswith(".js") or scope.TESTHARNESS.search(text)):
                self.script.append(path)
                continue
            reason = "script" if path in needs_script else self._exclusion(path)
            if not refs and not reason and EVENT_HANDLER.search(text):
                # A reference test with a handler is judged by reading it (needs-script.tsv); a crash test needs whatever it has.
                reason = "script"
            if reason:
                self.left_out[path] = reason
            else:
                (self.reftests if refs else self.crash_tests).append(path)
        unknown = sorted(set(read_needs_script()) - set(self.left_out))
        if unknown:
            sys.exit("tests/wpt/needs-script.tsv lists files that are not applicable reference tests: " + ", ".join(unknown))

    def _text(self, path):
        if path not in self._texts:
            self._texts[path] = reftest_manifest.read(os.path.join(self.wpt, path))
        return self._texts[path]

    def _node(self, path):
        if path not in self.nodes:
            self.nodes[path] = {"path": path, "refs": reftest_manifest.parse_node(path, self._text(path))}
        return self.nodes[path]

    def _exclusion(self, test):
        """The reason to leave a test out, found in the test or in a file of its chain of references, or None."""
        name = os.path.basename(test)
        if re.search(r"-print\.[a-z]+$", name):
            return "print"
        if reftest_manifest.SKIP_NAME.search(name):
            return "reference"
        chain, waiting = [], [test]
        while waiting:
            path = waiting.pop()
            if path in chain:
                continue
            if self._text(path) is None:
                return "missing"
            chain.append(path)
            for ref in self._node(path)["refs"]:
                if ref["ref"] is None:
                    return "remote"
                waiting.append(ref["ref"])
            if ".sub." in path and "{{" in self._text(path) and test not in SERVER_FILLED_ENROLLED:
                return "server"
        for path in chain:
            for rule, pattern in reftest_manifest.RULES:
                if pattern.search(self._text(path)):
                    return RULE_REASONS.get(rule, rule)
        return None


def read_needs_script():
    """{test: what its handler does}: tests/wpt/needs-script.tsv, which adds to the list of the full reftest tier."""
    with open(NEEDS_SCRIPT, encoding="utf-8") as f:
        return dict(line.rstrip("\n").split("\t", 1) for line in f if line.strip() and not line.startswith("#"))


def applicable_tests(wpt):
    """The test files in the "in" directories of scope.tsv, sorted: those that scripts/verify/wpt-scope.py counts."""
    by_path = {e["path"]: e for e in scope.read_scope()}
    tests = []
    for entry in by_path.values():
        if entry["status"] != "in":
            continue
        for directory, subdirs, files in os.walk(os.path.join(wpt, entry["path"])):
            rel_dir = os.path.relpath(directory, wpt).replace(os.sep, "/")
            subdirs[:] = [d for d in subdirs if "%s/%s" % (rel_dir, d) not in by_path]
            for name in files:
                if name.endswith(scope.MARKUP + (".js",)):
                    path = "%s/%s" % (rel_dir, name)
                    with open(os.path.join(directory, name), encoding="utf-8", errors="replace") as f:
                        if scope.is_test(path, f.read()):
                            tests.append(path)
    return sorted(tests)


def area_finder():
    """A function that gives a test id's area: the README row that scope.tsv counts the test's directory under."""
    by_path = {e["path"]: e for e in scope.read_scope()}
    return lambda test: scope.entry_for(by_path, scope.test_file_of(test))["area"]


def left_out_table(wpt, selection):
    """The text of tests/wpt/left-out.tsv: with what is enrolled, the rows of a directory add up to its applicable tests."""
    enrolled = {scope.test_file_of(test) for test in list(scope.baseline_ids()) + list(scope.script_pages())}
    reasons = {path: reason for path, reason in selection.left_out.items() if path not in enrolled}
    reasons.update((path, "server" if ".sub." in path else "no-result") for path in selection.script if path not in enrolled)
    by_path = {e["path"]: e for e in scope.read_scope()}
    counts = collections.Counter((scope.entry_for(by_path, path)["path"], reason) for path, reason in reasons.items())
    lines = ["# The applicable web-platform-tests that are not enrolled: how many in each directory of scope.tsv, and why.",
             "# The enrolled test files of a directory and the counts here add up to its applicable tests in scope.tsv.",
             "# Written by scripts/verify/wpt.py --write-left-out. The reasons:"]
    lines += ["#   %-10s %s" % item for item in LEFT_OUT_REASONS.items()]
    lines.append("path\treason\ttests")
    lines += ["%s\t%s\t%d" % (path, reason, n) for (path, reason), n in sorted(counts.items())]
    return "\n".join(lines) + "\n"


def write_left_out():
    text = left_out_table(WPT, Selection(WPT))
    with open(LEFT_OUT, "w", encoding="utf-8") as f:
        f.write(text)
    print("wrote %s" % os.path.relpath(LEFT_OUT, ROOT))


def run_reftests(selection, workers, out):
    """Runs the reference tests; returns ({test: status}, {test that did not pass: its comparisons})."""
    directory = os.path.join(out, "reftests")
    os.makedirs(directory, exist_ok=True)
    with open(os.path.join(out, "reftests.log"), "w") as log, contextlib.redirect_stdout(log):
        reftest_runner.check_canaries(reftest_runner.worker_env(directory))
        results, seconds = reftest_runner.run_once(selection.reftests, selection.nodes, workers, directory, "wpt-subset")
        reftest_runner.summarize(results, seconds, "wpt-subset")
    comparisons = collections.defaultdict(list)
    with open(os.path.join(directory, "edges.tsv")) as f:
        for line in f:
            _, relation, test, reference, status, detail = line.rstrip("\n").split("\t", 5)
            comparisons[test].append("%s %s: %s %s" % (relation, reference, status, detail))
    return results, {test: "; ".join(comparisons[test]) for test, status in results.items() if status != "PASS"}


def run_crash_tests(tests, workers, out):
    """Loads, lays out and paints each page; returns {test: (status, detail)}. A page passes when the program survives it.

    A page can also bring the program down when it is taken apart, after its result was printed. So a group of pages passes
    only when its process ends well; otherwise each page of the group is run again in a process of its own."""
    # The fonts of the reference tests, which the pages may name.
    env = reftest_runner.worker_env(os.path.join(out, "reftests"))
    command = [reftest_runner.BIN, "--root", WPT, "--size", "800x600"]
    groups = [tests[i:i + CRASH_TEST_GROUP] for i in range(0, len(tests), CRASH_TEST_GROUP)]
    results = {}

    def run(group):
        payload = "".join("probe\t%d\t%s\n" % (i, path) for i, path in enumerate(group)).encode()
        try:
            done = subprocess.run(command, input=payload, stdout=subprocess.PIPE, stderr=stderr_log, env=env, timeout=CASE_TIMEOUT)
        except subprocess.TimeoutExpired:
            return None, "TIMEOUT", "no end after %d s" % CASE_TIMEOUT
        answers = [line.split("\t", 2)[1:] for line in done.stdout.decode(errors="replace").splitlines()]
        return answers, "CRASH", "" if done.returncode == 0 and len(answers) == len(group) else "exit=%s" % done.returncode

    def run_group(group):
        answers, status, problem = run(group)
        if problem and len(group) > 1:
            for test in group:
                run_group([test])
        elif problem:
            results[group[0]] = (status, problem)
        else:
            for test, (answer, detail) in zip(group, answers):
                results[test] = ("PASS", "") if answer == "PROBE" else (answer, detail)

    with open(os.path.join(out, "crash-tests-stderr.log"), "ab") as stderr_log, \
            concurrent.futures.ThreadPoolExecutor(workers) as pool:
        list(pool.map(run_group, groups))
    return results


def run_case_chunk(cases, env, stderr_log):
    """Runs margen_wpt over cases, restarting it after a crash or hang; returns {id: (status, detail)}."""
    binary = os.path.join(BUILD_DIR, "bin", "margen_wpt")
    results, remaining = {}, list(cases)
    while remaining:
        proc = subprocess.Popen([binary, "--root", WPT], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                stderr=stderr_log, env=env)
        # The animation reader puts an "area" in its cases, which margen_wpt does not read.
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
    ap.add_argument("--out")
    ap.add_argument("--write-left-out", action="store_true", help="only rewrite tests/wpt/left-out.tsv (see above)")
    ap.add_argument("--workers", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    ap.add_argument("--update-baseline", action="store_true", help="write the expected results from this run")
    ap.add_argument("--bun", choices=("auto", "require", "off", "only"), default="auto",
                    help="whether the script tests run (see above)")
    ap.add_argument("--traces", help="with the script tests: write each page's trace of C calls into this directory")
    ap.add_argument("--pages", help="with --bun only: run these Bun pages (one per line) instead of all of them")
    ap.add_argument("--shard", help="with --bun only: I/N, run the I-th of N parts of the Bun pages")
    args = ap.parse_args()
    if args.write_left_out:
        write_left_out()
        return 0
    if not args.out:
        ap.error("--out is required")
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
                     "the script-tests jobs of the engine workflow run them)")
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
    selection = Selection(WPT)
    print("reference tests: %d; crash tests: %d" % (len(selection.reftests), len(selection.crash_tests)), flush=True)
    reftest_results, comparisons = run_reftests(selection, args.workers, args.out)
    outcomes = {case["id"]: case_results.get(case["id"], ("MISSING", "")) for case in cases}
    outcomes.update((test, (status, comparisons.get(test, ""))) for test, status in reftest_results.items())
    outcomes.update(run_crash_tests(selection.crash_tests, args.workers, args.out))
    area_of = area_finder()
    for test, (status, detail) in outcomes.items():
        results[test] = (area_of(test), status)
        if status != "PASS":
            details[test] = (status, detail)

    with open(os.path.join(args.out, "results.tsv"), "w", encoding="utf-8") as f:
        for test in sorted(results):
            f.write("%s\t%s\t%s\n" % (test, results[test][0], results[test][1]))
    with open(os.path.join(args.out, "details.tsv"), "w", encoding="utf-8") as f:
        for test in sorted(details):
            f.write("%s\t%s\t%s\n" % (test, details[test][0], details[test][1]))
    areas = collections.OrderedDict((area, {"passed": 0, "total": 0}) for area in scope.AREA_ORDER)
    for area, status in results.values():
        areas[area]["total"] += 1
        areas[area]["passed"] += status == "PASS"
    summary = {"areas": areas, "passed": sum(a["passed"] for a in areas.values()),
               "total": sum(a["total"] for a in areas.values()), "wpt_revision": open(os.path.join(ROOT, "tests", "reftests", "WPT_REV")).read().split()[-1],
               "left_out_not_literal": skipped}
    with open(os.path.join(args.out, "areas.json"), "w") as f:
        json.dump(summary, f, indent=1)
    for area, counts in areas.items():
        print("  %-40s %6d / %-6d %5.1f%%" % (area, counts["passed"], counts["total"],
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
