#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Count the web-platform-tests that apply to Margen, for the coverage metric.

Coverage is the share of the applicable tests that the WPT subset has enrolled (docs/TESTING.md). Which directories of
web-platform-tests are applicable is decided in tests/wpt/scope.tsv: one line per directory, with a status (in, later,
out), the README row it is counted under, and the reason. This script counts the tests in the "in" directories of the
pinned checkout and keeps the counts in that file, so the README's table can be made, and checked, without the checkout.

What counts as one test. The count follows what WPT's own manifest calls a test, one per file:
  * a reference test: an .html, .htm, .xhtml, .xht or .svg file with a <link rel=match> or <link rel=mismatch>;
  * a testharness.js test: such a file that loads testharness.js, and a .any.js or .window.js file;
  * a crash test: a file in a crashtests directory, or named *-crash.*.
A file counts once. WPT's manifest also makes one test of each variant (<meta name=variant>) and of each global a .any.js
file runs in (window, dedicated worker, ...); here those are not multiplied, because the subset enrolls a file and not its
variants. A .any.js file counts as its window variant, since Margen has no workers, and a file that names only other globals
(// META: global=worker) is not counted. Not counted: manual tests (*-manual.*), tests with no automatic result (visual
tests), reference files, and everything in a support directory (resources, support, reference, references, tools).

Usage (all but --fetch and --write need only the files named):
  scripts/verify/wpt-scope.py --lint                     check the format of tests/wpt/scope.tsv and what the baseline names
  scripts/verify/wpt-scope.py --selftest                 check the counting rule on a small made-up tree
  scripts/verify/wpt-scope.py --fetch [--wpt DIR]        fetch the "in" directories into the checkout (sparse; some GB)
  scripts/verify/wpt-scope.py --check [--wpt DIR]        recount the checkout; exit 1 if scope.tsv differs
  scripts/verify/wpt-scope.py --write [--wpt DIR]        recount the checkout and update the counts in scope.tsv
  scripts/verify/wpt-scope.py --summary                  print the applicable tests per README row
The checkout is third_party/wpt (scripts/fetch-wpt.sh, scripts/verify/fetch-suites.sh) unless --wpt names another.
"""
import argparse
import collections
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SCOPE = os.path.join(ROOT, "tests", "wpt", "scope.tsv")
BASELINE = os.path.join(ROOT, "tests", "wpt", "baseline.tsv")
LEFT_OUT = os.path.join(ROOT, "tests", "wpt", "left-out.tsv")
WPT_REV = os.path.join(ROOT, "tests", "reftests", "WPT_REV")
DEFAULT_WPT = os.path.join(ROOT, "third_party", "wpt")

STATUSES = ("in", "later", "out")
# Directories whose files support the tests and are no tests themselves.
SUPPORT_DIRS = {"resources", "support", "reference", "references", "tools"}
MARKUP = (".html", ".htm", ".xhtml", ".xht", ".svg")
# An SVG or XHTML file may write the element with a namespace prefix: <h:link rel="match">.
REFTEST = re.compile(r"<(?:[\w-]+:)?link\b[^>]*\brel\s*=\s*[\"']?(?:match|mismatch)\b", re.I)
TESTHARNESS = re.compile(r"testharness\.js", re.I)
GLOBAL_META = re.compile(r"^//\s*META:\s*global\s*=\s*(\S+)", re.M)
CRASH_NAME = re.compile(r"-crash\.[^/]*$")

# The html5lib tests of the subset are read from .dat data files, which the one page html5lib_url.html runs.
DAT_TEST_PAGE = "html/syntax/parsing/html5lib_url.html"


def read_scope(path=SCOPE):
    """The lines of scope.tsv as dicts (path, status, area, tests, reason), in file order."""
    entries = []
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line or line.startswith("#") or line.startswith("path\t"):
                continue
            fields = line.split("\t")
            if len(fields) != 5:
                sys.exit("%s:%d: expected 5 tab-separated columns, found %d" % (path, number, len(fields)))
            entries.append({"path": fields[0], "status": fields[1], "area": fields[2], "tests": fields[3],
                            "reason": fields[4], "line": number})
    return entries


def entry_for(entries_by_path, test_path):
    """The scope line with the longest path that is test_path's directory or one above it, or None."""
    parts = test_path.split("/")[:-1]
    while parts:
        entry = entries_by_path.get("/".join(parts))
        if entry:
            return entry
        parts.pop()
    return None


def test_file_of(case_id):
    """The WPT test file a result of the subset belongs to: the id up to " | ", with the .dat data files of the
    html5lib tests mapped to the page that runs them."""
    path = case_id.split(" | ", 1)[0]
    if path.endswith(".dat"):
        return DAT_TEST_PAGE
    return path


def is_test(relpath, text):
    """Whether the file at relpath (relative to the WPT root), with the given text, is a test by the rule above."""
    parts = relpath.split("/")
    name = parts[-1]
    if any(p in SUPPORT_DIRS for p in parts[:-1]) or "-manual." in name:
        return False
    if name.endswith((".any.js", ".window.js")):
        match = GLOBAL_META.search(text)
        if name.endswith(".any.js") and match and "window" not in match.group(1).split(","):
            return False
        return True
    if not name.endswith(MARKUP):
        return False
    return bool(REFTEST.search(text) or TESTHARNESS.search(text) or "crashtests" in parts[:-1] or CRASH_NAME.search(name))


def count_tests(wpt, entries):
    """{scope path: number of tests} for the "in" lines, counted in the checkout at wpt."""
    by_path = {e["path"]: e for e in entries}
    counts = collections.OrderedDict((e["path"], 0) for e in entries if e["status"] == "in")
    for entry in entries:
        if entry["status"] != "in":
            continue
        top = os.path.join(wpt, entry["path"])
        if not os.path.isdir(top):
            sys.exit("%s is not in the checkout %s (run scripts/verify/wpt-scope.py --fetch)" % (entry["path"], wpt))
        for directory, subdirs, files in os.walk(top):
            rel_dir = os.path.relpath(directory, wpt).replace(os.sep, "/")
            # A subdirectory with a line of its own is counted under that line.
            subdirs[:] = sorted(d for d in subdirs if d != ".git" and "%s/%s" % (rel_dir, d) not in by_path)
            for name in sorted(files):
                if not name.endswith(MARKUP + (".js",)):
                    continue
                relpath = "%s/%s" % (rel_dir, name)
                with open(os.path.join(directory, name), encoding="utf-8", errors="replace") as f:
                    text = f.read()
                if is_test(relpath, text):
                    counts[entry["path"]] += 1
    return counts


def write_counts(entries, counts, path=SCOPE):
    """Rewrites the tests column of scope.tsv, keeping every other line as it is."""
    by_line = {e["line"]: e for e in entries}
    with open(path, encoding="utf-8") as f:
        lines = f.read().split("\n")
    for number, line in enumerate(lines, 1):
        entry = by_line.get(number)
        if entry and entry["status"] == "in":
            fields = line.split("\t")
            fields[3] = str(counts[entry["path"]])
            lines[number - 1] = "\t".join(fields)
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))


def areas_in_order(entries):
    """The README's rows: the areas of the "in" lines, in the order they first appear in AREA_ORDER, then any other."""
    seen = []
    for entry in entries:
        if entry["status"] == "in" and entry["area"] not in seen:
            seen.append(entry["area"])
    ordered = [a for a in AREA_ORDER if a in seen]
    return ordered + [a for a in seen if a not in ordered]


# The order of the README's table.
AREA_ORDER = [
    "HTML parsing and serialization", "DOM", "HTML elements and rendering", "CSS selectors",
    "CSS cascade, values and syntax", "CSS block and inline layout", "CSS flexbox, grid, tables and columns",
    "CSS text and fonts", "CSS painting and effects", "Animations and transitions", "CSSOM and CSSOM View", "SVG",
    "Events, selection and observers", "Images",
    "Loading of style sheets, fonts and images",
]


def applicable_per_area(entries):
    """{area: applicable tests}, from the counts in scope.tsv, in the README's order."""
    totals = collections.OrderedDict((a, 0) for a in areas_in_order(entries))
    for entry in entries:
        if entry["status"] == "in":
            totals[entry["area"]] += int(entry["tests"])
    return totals


def baseline_ids(path=BASELINE):
    """The test ids and statuses of tests/wpt/baseline.tsv."""
    ids = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            test, status = line.rstrip("\n").rsplit("\t", 1)
            ids[test] = status
    return ids


def script_pages():
    """{page: (cases passing, cases)} of the script tests, from tests/wpt/script/ (scripts/verify/wpt_script_baseline.py)."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import wpt_script_baseline
    return {page: (p.passed, p.total) for page, p in wpt_script_baseline.read().items()}


def lint(entries):
    """Problems with the format of scope.tsv, and with the directories the baseline's tests are in."""
    problems = []
    paths = [e["path"] for e in entries]
    if paths != sorted(paths):
        problems.append("scope.tsv is not sorted by path")
    for path in sorted({p for p in paths if paths.count(p) > 1}):
        problems.append("%s is listed twice" % path)
    by_path = {e["path"]: e for e in entries}
    for e in entries:
        where = "scope.tsv:%d (%s)" % (e["line"], e["path"])
        if e["status"] not in STATUSES:
            problems.append("%s: status %r is not one of %s" % (where, e["status"], ", ".join(STATUSES)))
        if not e["reason"].strip():
            problems.append("%s: no reason" % where)
        if e["status"] == "in":
            if e["area"] not in AREA_ORDER:
                problems.append("%s: area %r is not one of the README's rows" % (where, e["area"]))
            if not e["tests"].isdigit():
                problems.append("%s: tests %r is not a count (run --write)" % (where, e["tests"]))
        elif e["area"] != "-" or e["tests"] != "-":
            problems.append("%s: area and tests are '-' for a directory that is not in scope" % where)
        if e["path"].startswith("/") or e["path"].endswith("/") or "\\" in e["path"]:
            problems.append("%s: write the path relative to the WPT root, without a trailing slash" % where)
    for area in AREA_ORDER:
        if not any(e["status"] == "in" and e["area"] == area for e in entries):
            problems.append("no directory is counted under the area %r" % area)
    # Every test the subset enrolls must lie in an "in" directory, or its coverage would count it nowhere.
    outside = collections.Counter()
    for test in list(baseline_ids()) + list(script_pages()):
        entry = entry_for(by_path, test_file_of(test))
        if entry is None or entry["status"] != "in":
            outside[os.path.dirname(test_file_of(test)) + " (%s)" % (entry["status"] if entry else "not listed")] += 1
    for directory, number in sorted(outside.items()):
        problems.append("the expected results have %d tests or pages in %s, which is not in scope" % (number, directory))
    return problems + lint_left_out(entries, by_path)


def lint_left_out(entries, by_path):
    """The directories where the enrolled files and the counts of left-out.tsv do not add up to the applicable files."""
    enrolled = collections.Counter()
    for file in {test_file_of(test) for test in list(baseline_ids()) + list(script_pages())}:
        entry = entry_for(by_path, file)
        if entry:
            enrolled[entry["path"]] += 1
    left_out = collections.Counter()
    with open(LEFT_OUT, encoding="utf-8") as f:
        for line in f:
            if not line.startswith("#") and line.strip() and not line.startswith("path\t"):
                path, _, number = line.rstrip("\n").split("\t")
                left_out[path] += int(number)
    problems = ["left-out.tsv names %s, which is not in scope" % path for path in sorted(left_out)
                if path not in by_path or by_path[path]["status"] != "in"]
    for e in entries:
        if e["status"] == "in" and e["tests"].isdigit() and enrolled[e["path"]] + left_out[e["path"]] != int(e["tests"]):
            problems.append("%s: %d files enrolled and %d left out, but %s applicable (run wpt.py --write-left-out)"
                            % (e["path"], enrolled[e["path"]], left_out[e["path"]], e["tests"]))
    return problems


def top_level_directories(wpt):
    """The top-level directories of the pinned revision, from the git tree (the checkout is sparse)."""
    out = subprocess.run(["git", "-C", wpt, "ls-tree", "--name-only", "-d", "HEAD"], check=True, capture_output=True,
                         text=True).stdout
    return sorted(out.split())


def check_complete(entries, wpt):
    """Problems: a top-level directory of the checkout with no line, or a line for a directory that does not exist."""
    problems = []
    listed = {e["path"].split("/")[0] for e in entries}
    tops = top_level_directories(wpt)
    for name in tops:
        if name not in listed and not name.startswith("."):
            problems.append("the top-level directory %s has no line in scope.tsv" % name)
    for name in sorted(listed - set(tops)):
        problems.append("scope.tsv names %s, which is not a top-level directory of the checkout" % name)
    revision = subprocess.run(["git", "-C", wpt, "rev-parse", "HEAD"], check=True, capture_output=True, text=True).stdout.strip()
    pinned = [l.strip() for l in open(WPT_REV) if l.strip() and not l.startswith("#")][0]
    if revision != pinned:
        problems.append("the checkout is at %s, not at the pinned %s" % (revision[:12], pinned[:12]))
    return problems


def directories_to_fetch(entries, subdirectories):
    """The directories to add to a (cone mode) sparse checkout so that every "in" line is complete.

    A directory with a "later" or "out" line below it is not added whole: its other subdirectories are added instead, so
    that html/ does not bring all of html/browsers and html/webappapis. subdirectories(path) lists the names of the
    subdirectories of a directory of the pinned tree."""
    not_in = {e["path"] for e in entries if e["status"] != "in"}

    def expand(path):
        if path in not_in:
            return []
        if any(other.startswith(path + "/") for other in not_in):
            below = [d for name in subdirectories(path) for d in expand("%s/%s" % (path, name))]
            # A sparse checkout has the files of a directory only if it has a subdirectory or is itself added; when every
            # subdirectory is left out, the whole directory is added, left-out subdirectories included.
            return below or [path]
        return [path]

    wanted = []
    for entry in entries:
        if entry["status"] == "in":
            wanted += [d for d in expand(entry["path"]) if d not in wanted]
    return wanted


def fetch(entries, wpt):
    """Adds the "in" directories to the checkout's sparse list. The checkout is the one scripts/fetch-wpt.sh makes."""
    def subdirectories(path):
        out = subprocess.run(["git", "-C", wpt, "ls-tree", "-d", "--name-only", "HEAD:" + path], check=True,
                             capture_output=True, text=True).stdout
        return out.split()

    subprocess.run(["git", "-C", wpt, "sparse-checkout", "init", "--cone"], check=True)
    subprocess.run(["git", "-C", wpt, "sparse-checkout", "add"] + directories_to_fetch(entries, subdirectories), check=True)


def selftest():
    """Builds a small tree and checks the counting rule and the scope lookup."""
    files = {
        "a/ref.html": "<link rel=match href=ref-ref.html>",              # reftest
        "a/mis.html": "<link rel='mismatch' href=x.html>",                # reftest
        "a/prefix.svg": '<svg xmlns:h="http://www.w3.org/1999/xhtml"><h:link rel="match" href="x.svg"/></svg>',   # reftest
        "a/th.html": '<script src="/resources/testharness.js"></script>',  # testharness
        "a/th.any.js": "test(() => {});",                                 # window variant
        "a/worker.any.js": "// META: global=worker\n",                    # no window variant
        "a/win.window.js": "test(() => {});",
        "a/crashtests/c.html": "<p>",                                     # crash test
        "a/x-crash.html": "<p>",
        "a/plain.html": "<p>reference file</p>",                          # not a test
        "a/m-manual.html": '<link rel=match href=x>',                     # manual
        "a/support/s.html": '<link rel=match href=x>',                    # support directory
        "a/b/th.html": "testharness.js",                                  # counted under a/b
        "a/out/th.html": "testharness.js",                                # counted nowhere
        "a/image.png": "x",
    }
    with tempfile.TemporaryDirectory() as tmp:
        for rel, text in files.items():
            os.makedirs(os.path.dirname(os.path.join(tmp, rel)), exist_ok=True)
            with open(os.path.join(tmp, rel), "w") as f:
                f.write(text)
        entries = [
            {"path": "a", "status": "in", "area": "SVG", "tests": "-", "reason": "x", "line": 1},
            {"path": "a/b", "status": "in", "area": "DOM", "tests": "-", "reason": "x", "line": 2},
            {"path": "a/out", "status": "out", "area": "-", "tests": "-", "reason": "x", "line": 3},
        ]
        counts = count_tests(tmp, entries)
        expected = {"a": 8, "a/b": 1}
        if dict(counts) != expected:
            sys.exit("selftest: counted %s, expected %s" % (dict(counts), expected))
    by_path = {e["path"]: e for e in entries}
    for path, want in [("a/th.html", "a"), ("a/b/c/th.html", "a/b"), ("a/out/x.html", "a/out"), ("z/th.html", None)]:
        found = entry_for(by_path, path)
        if (found["path"] if found else None) != want:
            sys.exit("selftest: %s is under %s, expected %s" % (path, found and found["path"], want))
    tree = {"a": ["b", "out", "c"], "a/b": []}
    fetched = directories_to_fetch(entries, lambda path: tree[path])
    if fetched != ["a/b", "a/c"]:
        sys.exit("selftest: would fetch %s, expected a/b and a/c" % fetched)
    only_out = [{"path": "x", "status": "in"}, {"path": "x/y", "status": "out"}]
    if directories_to_fetch(only_out, lambda path: ["y"]) != ["x"]:
        sys.exit("selftest: a directory whose subdirectories are all left out is fetched whole")
    if test_file_of("html/syntax/parsing/resources/x.dat | t") != DAT_TEST_PAGE or test_file_of("a/b.html | s") != "a/b.html":
        sys.exit("selftest: test_file_of")
    print("wpt-scope selftest: ok")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--wpt", default=DEFAULT_WPT)
    mode = ap.add_mutually_exclusive_group(required=True)
    for flag in ("lint", "selftest", "fetch", "check", "write", "summary"):
        mode.add_argument("--" + flag, action="store_true")
    args = ap.parse_args()
    if args.selftest:
        selftest()
        return 0
    entries = read_scope()
    if args.summary:
        for area, total in applicable_per_area(entries).items():
            print("%-40s %7d" % (area, total))
        print("%-40s %7d" % ("All", sum(applicable_per_area(entries).values())))
        return 0
    if args.lint:
        problems = lint(entries)
        print("\n".join(problems) or "scope.tsv: %d directories, %d in scope, no problems" % (
            len(entries), sum(e["status"] == "in" for e in entries)))
        return 1 if problems else 0
    if not os.path.isdir(os.path.join(args.wpt, ".git")):
        sys.exit("%s is not a web-platform-tests checkout (scripts/fetch-wpt.sh creates one)" % args.wpt)
    if args.fetch:
        fetch(entries, args.wpt)
        return 0
    problems = check_complete(entries, args.wpt)
    if problems:
        print("\n".join(problems))
        return 1
    counts = count_tests(args.wpt, entries)
    if args.write:
        write_counts(entries, counts)
        print("scope.tsv: counts written, %d applicable tests in %d directories" % (sum(counts.values()), len(counts)))
        return 0
    stale = ["%s: scope.tsv says %s, the checkout has %d" % (e["path"], e["tests"], counts[e["path"]])
             for e in entries if e["status"] == "in" and str(counts[e["path"]]) != e["tests"]]
    print("\n".join(stale) or "scope.tsv: the counts match the checkout")
    return 1 if stale else 0


if __name__ == "__main__":
    sys.exit(main())
