#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""WebKit's render tree dump tests: lay a page out in the whole engine, print its render tree, compare the text.

A page of LayoutTests whose expected result (foo-expected.txt) is a render tree dump is tested by its tree: every
renderer with its node, position and size, and every run of text. margen_treedump prints the dump with WebKit's own code;
this module chooses the tests, picks the expected file, compares and reports. scripts/verify/layouttests.py runs it
after the pixel reference tests. tests/layouttests/dumps/README.md explains the rules.

Results, per test:
  PASS        the dump equals the expected file, character for character
  SAME-TREE   the renderers and their nesting are the expected ones; positions, sizes or text differ. Not a pass
  FAIL        the renderers differ
  ERROR, CRASH, TIMEOUT, MISSING   there is no dump to compare

Baselines: tests/layouttests/dumps/pass.txt (tests that PASS) and same-tree.txt (tests that are SAME-TREE). A run fails
when a test of the first does not PASS, when a test of the second is neither SAME-TREE nor PASS, and when any test at all
has no dump.

Written to the output directory: summary.txt (the numbers, and the tests that do not pass grouped by cause), results.tsv
(test, status, what WebKitGTK expects, first difference), differences.diff (expected against actual), actual.tsv.

Usage, by itself: scripts/verify/layouttest_dumps.py --accept DIR
    adds the results of a run (DIR, for example build/.margen-engine/result/layouttests/dumps) to the baselines
"""
import argparse
import collections
import difflib
import importlib.util
import os
import re
import select
import shutil
import subprocess
import sys
import threading
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
CHECKOUT = os.path.join(ROOT, "third_party", "webkit-layouttests")
LAYOUT_TESTS = os.path.join(CHECKOUT, "LayoutTests")
DATA = os.path.join(ROOT, "tests", "layouttests", "dumps")
EXTENSIONS = (".html", ".htm", ".xhtml", ".xht", ".xml", ".svg")

# Where WebKitGTK's test runner looks for an expected result, in this order (Tools/Scripts/webkitpy/port/gtk.py,
# _search_paths, for a GTK 4 build on X11), before the file next to the test. Margen's code is WebKitGTK's.
PLATFORMS = ["platform/gtk", "platform/glib", "platform/wk2"]
# The fonts and the font configuration of WebKitGTK's test runner, with which those results were made.
WEBKIT_FONTS = "Tools/WebKitTestRunner/glib/fonts"
WEBKIT_WEIGHT_FONTS = "Tools/WebKitTestRunner/fonts"

# Files that selected pages use from directories that are not checked out otherwise.
RESOURCES = ["LayoutTests/fast/media/resources/apple_logo_half_size.png", "LayoutTests/svg/custom/resources/SVGFreeSans.svg"]

CHUNK = 25
PAGE_TIMEOUT = 40.0

_spec = importlib.util.spec_from_file_location("reftest_manifest", os.path.join(ROOT, "scripts", "reftest-manifest.py"))
_reftest_manifest = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_reftest_manifest)
# Why a page cannot be judged by an engine without scripts, frames, plugins or a network. The first rule that matches is the
# reason in excluded.tsv. They look only at the page's text, never at its result.
RULES = _reftest_manifest.RULES + [
    ("frame", re.compile(r"<(?:\w+:)?(?:frameset|frame)\b", re.I)),
    ("applet", re.compile(r"<(?:\w+:)?applet\b", re.I)),
    # A handler that runs by itself, without a user: the page's expected state is the one after it.
    ("load-handler", re.compile(r"<[^>]*\son(?:load|error|focus|scroll|resize|animation\w+|transition\w+)\s*=", re.I)),
    ("runner-options", re.compile(r"webkit-test-runner\s*\[", re.I)),
]


# --- The checkout -----------------------------------------------------------------------------------------------------

def add_to_checkout(paths):
    """Check out more paths of the pinned revision (fetch-suites.sh takes the test directories only)."""
    # Not every platform has every directory, so a path that stays missing is no error here.
    missing = [p for p in paths if not os.path.exists(os.path.join(CHECKOUT, p))]
    if missing:
        subprocess.run(["git", "-C", CHECKOUT, "sparse-checkout", "add"] + ["/" + p for p in missing], check=True,
                       stdout=subprocess.DEVNULL)


def fetch_expected_results(directories):
    """The expected results of the platforms, and the pages' resources."""
    add_to_checkout(RESOURCES + ["LayoutTests/%s/%s" % (p, d) for p in PLATFORMS for d in directories])


# --- Choosing the tests -----------------------------------------------------------------------------------------------

def read(path):
    with open(path, "rb") as f:
        return f.read().decode("utf-8", errors="replace")


def expected_file(test):
    """The expected result WebKitGTK compares with, as a path below LayoutTests, or None."""
    name = os.path.splitext(test)[0] + "-expected.txt"
    for place in PLATFORMS + [""]:
        candidate = os.path.join(place, name)
        if os.path.exists(os.path.join(LAYOUT_TESTS, candidate)):
            return candidate
    return None


def exclusion(test, expected, names, gtk):
    """Why the dump test is left out, or None. names: the files next to the test; gtk: what WebKitGTK expects of it."""
    base = os.path.splitext(os.path.basename(test))[0]
    if any(base + suffix + e in names for suffix in ("-expected", "-expected-mismatch") for e in EXTENSIONS):
        return "reftest"  # WebKit compares such a page with its reference, and so does the pixel suite.
    text = read(os.path.join(LAYOUT_TESTS, test))
    for name, pattern in RULES:
        if pattern.search(text):
            return name
    if gtk == "Skip":
        return "webkitgtk-skips"  # WebKitGTK does not run it, so nobody keeps its expected result right.
    if not expected.startswith("layer at ("):
        return "other-output"  # The dump follows output of something else, such as a console message.
    return None


class GtkExpectations:
    """What WebKitGTK's TestExpectations files say of a test: the outcomes it expects other than a pass."""
    LINE = re.compile(r"^(?:(?:\S+/\S+/?\d*|Bug\([^)]*\))\s+)*?(?:\[[^\]]*\]\s+)?(?P<path>[\w./+-]+)"
                      r"(?:\s+\[(?P<outcomes>[^\]]*)\])?$")

    def __init__(self):
        # Later files override earlier ones, and in a file a longer path overrides a shorter one.
        self.files = []
        for place in [""] + PLATFORMS[::-1]:
            entries = {}
            path = os.path.join(LAYOUT_TESTS, place, "TestExpectations")
            for line in read(path).splitlines() if os.path.exists(path) else []:
                line = line.split("#")[0].strip()
                match = self.LINE.match(line)
                if match:
                    # A test named without an outcome is not run, as one marked Skip or WontFix (webkitpy's parser).
                    outcomes = (match["outcomes"] or "Skip").replace("WontFix", "Skip").split()
                    entries[match["path"].rstrip("/")] = outcomes
            self.files.append(entries)

    def of(self, test):
        for entries in reversed(self.files):
            path = test
            while path:
                if path in entries:
                    outcomes = [o for o in entries[path] if o != "Pass"]
                    return " ".join(outcomes) if outcomes and "Pass" not in entries[path] else "-"
                path = os.path.dirname(path)
        return "-"


def select_tests(directories):
    fetch_expected_results(directories)
    add_to_checkout(["LayoutTests/TestExpectations"] + ["LayoutTests/%s/TestExpectations" % p for p in PLATFORMS])
    gtk = GtkExpectations()
    chosen, excluded = [], []
    for directory in directories:
        for dirpath, dirnames, filenames in os.walk(os.path.join(LAYOUT_TESTS, directory)):
            dirnames[:] = sorted(d for d in dirnames if d not in ("resources", "script-tests"))
            names = set(filenames)
            for name in sorted(filenames):
                base, ext = os.path.splitext(name)
                if ext not in EXTENSIONS or "-expected" in base:
                    continue
                test = os.path.relpath(os.path.join(dirpath, name), LAYOUT_TESTS)
                expected = expected_file(test)
                text = read(os.path.join(LAYOUT_TESTS, expected)) if expected else ""
                if not re.search(r"^layer at \(", text, re.M):
                    continue  # Not a render tree dump test.
                outcome = gtk.of(test)
                reason = exclusion(test, text, names, outcome)
                if reason:
                    excluded.append((test, reason))
                else:
                    chosen.append((test, expected, outcome))
    if not chosen:
        sys.exit("dumps: no render tree dump test found in %s" % LAYOUT_TESTS)
    with open(os.path.join(DATA, "tests.tsv"), "w") as f:
        f.write("# WebKit's render tree dump tests run through the integrated engine (tests/layouttests/dumps/README.md).\n"
                "# test <TAB> expected result <TAB> what WebKitGTK's TestExpectations expect of it instead of a pass, or -\n"
                "# Generated by scripts/verify/layouttests.py --select; paths below LayoutTests/.\n")
        f.writelines("\t".join(row) + "\n" for row in chosen)
    with open(os.path.join(DATA, "excluded.tsv"), "w") as f:
        f.write("# Render tree dump tests of the scanned directories that are left out, and the rule that excluded them.\n")
        f.writelines("%s\t%s\n" % row for row in excluded)
    places = collections.Counter(next((p for p in PLATFORMS if e.startswith(p + "/")), "next to the test") for _, e, _ in chosen)
    print("dumps: selected %d tests (expected results: %s); excluded %d: %s" % (
        len(chosen), dict(places), len(excluded), dict(collections.Counter(r for _, r in excluded))))


def load_tests():
    rows = []
    with open(os.path.join(DATA, "tests.tsv")) as f:
        for line in f:
            if line.strip() and not line.startswith("#"):
                test, expected, gtk = line.rstrip("\n").split("\t")
                rows.append({"test": test, "expected": expected, "gtk": gtk})
    return rows


# --- Running ----------------------------------------------------------------------------------------------------------

def run_batch(rows, command, env, stderr_log, timeout):
    """One process of the program over rows, restarted after a crash or a hang; {index: (status, detail)}.

    rows are dicts with "index" and "input", the line the program reads for the row. The program answers each line, in
    order, with index <TAB> status <TAB> detail. The first row without an answer when it dies is the one that killed it."""
    results, remaining = {}, list(rows)
    while remaining:
        proc = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=stderr_log, env=env)
        payload = "".join("%d\t%s\n" % (r["index"], r["input"]) for r in remaining).encode()

        def feed(stream=proc.stdin, data=payload):
            try:
                stream.write(data)
                stream.close()
            except OSError:
                pass  # The program died; the missing answers say so.
        threading.Thread(target=feed, daemon=True).start()
        done, buffer, timed_out, fd = 0, b"", False, proc.stdout.fileno()
        while True:
            ready, _, _ = select.select([fd], [], [], timeout)
            if not ready:
                timed_out = True
                proc.kill()
                break
            data = os.read(fd, 1 << 20)
            if not data:
                break
            *lines, buffer = (buffer + data).split(b"\n")
            for line in lines:
                fields = line.decode(errors="replace").split("\t", 2)
                if len(fields) >= 2 and fields[0].isdigit():
                    results[int(fields[0])] = (fields[1], fields[2] if len(fields) > 2 else "")
                    done += 1
        proc.wait()
        proc.stdout.close()
        if done >= len(remaining):
            break
        results[remaining[done]["index"]] = ("TIMEOUT" if timed_out else "CRASH", "exit=%s" % proc.returncode)
        remaining = remaining[done + 1:]
    return results


def run_parallel(rows, command, env, stderr_log, workers, chunk, timeout):
    """run_batch over chunks of rows, several processes at a time."""
    chunks = [rows[i:i + chunk] for i in range(0, len(rows), chunk)]
    results, lock = {}, threading.Lock()

    def work():
        while True:
            with lock:
                if not chunks:
                    return
                mine = chunks.pop(0)
            part = run_batch(mine, command, env, stderr_log, timeout)
            with lock:
                results.update(part)

    threads = [threading.Thread(target=work) for _ in range(min(workers, len(chunks)))]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()
    return results


def webkit_font_env(out):
    """The fonts of WebKitGTK's test runner and nothing else (ActivateFontsGlib.cpp): its files and its aliases."""
    add_to_checkout([WEBKIT_FONTS, WEBKIT_WEIGHT_FONTS])
    fonts = os.path.join(out, "fonts")
    shutil.rmtree(fonts, ignore_errors=True)
    os.makedirs(fonts)
    for directory, wanted in ((WEBKIT_FONTS, re.compile(r"\.(ttf|otf|fon)$", re.I)),
                              (WEBKIT_WEIGHT_FONTS, re.compile(r"^WebKitWeightWatcher\d+\.ttf$"))):
        for name in sorted(os.listdir(os.path.join(CHECKOUT, directory))):
            if wanted.search(name):
                os.symlink(os.path.join(CHECKOUT, directory, name), os.path.join(fonts, name))
    conf = os.path.join(out, "fonts.conf")
    with open(conf, "w") as f:
        f.write('<?xml version="1.0"?>\n<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">\n<fontconfig>\n'
                '  <include>%s</include>\n  <dir>%s</dir>\n  <cachedir>%s</cachedir>\n</fontconfig>\n' % (
                    os.path.join(CHECKOUT, WEBKIT_FONTS, "fonts.conf"), fonts, os.path.join(out, "fc-cache")))
    return dict(os.environ, FONTCONFIG_FILE=conf, GSETTINGS_BACKEND="memory", LC_ALL="C.UTF-8")


# --- Comparing --------------------------------------------------------------------------------------------------------

def unescape(text):
    return re.sub(r"\\(.)", lambda m: "\n" if m[1] == "n" else m[1], text)


def escape(text):
    return text.replace("\\", "\\\\").replace("\n", "\\n")


def normalized(dump):
    """WebKit's runner compares the text with \\r\\n read as \\n; the newline at the end of the file is not compared."""
    return dump.replace("\r\r\n", "\n").replace("\r\n", "\n").rstrip("\n")


def renderer_tree(dump):
    """The renderers of a dump, one line each, without geometry: indentation, name and flags, node; and each layer.

    The positions, the sizes and what follows them (colours, borders, the text of a run) are left out."""
    lines = []
    for line in normalized(dump).split("\n"):
        text = line.lstrip(" ")
        if not text or text.startswith("text run at "):
            continue
        indent = line[:len(line) - len(text)]
        if text.startswith("layer at "):
            text = "layer"
        elif text.startswith("Render"):
            text = text.split(" at (")[0].rstrip()
        lines.append(indent + text)
    return lines


def judge(expected, actual):
    """PASS, SAME-TREE or FAIL (see the top of this file)."""
    if normalized(expected) == normalized(actual):
        return "PASS"
    return "SAME-TREE" if renderer_tree(expected) == renderer_tree(actual) else "FAIL"


def first_difference(expected, actual):
    a, b = normalized(expected).split("\n"), normalized(actual).split("\n")
    for number, (want, got) in enumerate(zip(a + ["(end)"], b + ["(end)"]), 1):
        if want != got:
            return "line %d: expected %s; got %s" % (number, want.strip(), got.strip())
    return ""


def evaluate(rows, answers):
    """Adds "status", "detail", "want" and "got" to each row from the program's answers {index: (status, detail)}."""
    for row in rows:
        status, detail = answers.get(row["index"], ("MISSING", ""))
        row["want"] = read(os.path.join(LAYOUT_TESTS, row["expected"]))
        row["got"] = None
        if status == "DUMP":
            row["got"] = unescape(detail)
            status = judge(row["want"], row["got"])
            detail = "" if status == "PASS" else first_difference(row["want"], row["got"])
        row["status"], row["detail"] = status, detail


# --- Baselines --------------------------------------------------------------------------------------------------------

BASELINES = [
    ("pass.txt", ("PASS",), "# Render tree dump tests whose dump equals WebKit's, character for character (README.md). Sorted.\n"),
    ("same-tree.txt", ("SAME-TREE", "PASS"),
     "# Render tree dump tests that do not pass but have WebKit's renderers and nesting (README.md). Sorted.\n"),
]


def load_baseline(name):
    path = os.path.join(DATA, name)
    if not os.path.exists(path):
        return []
    with open(path) as f:
        return [line.strip() for line in f if line.strip() and not line.startswith("#")]


def accept(statuses):
    """Adds the new results to the baselines: pass.txt only grows; same-tree.txt loses only the tests that now pass."""
    passing = set(load_baseline("pass.txt")) | {t for t, s in statuses.items() if s == "PASS"}
    same = (set(load_baseline("same-tree.txt")) | {t for t, s in statuses.items() if s == "SAME-TREE"}) - passing
    for (name, _, header), tests in zip(BASELINES, (passing, same)):
        with open(os.path.join(DATA, name), "w") as f:
            f.write(header + "".join(t + "\n" for t in sorted(tests)))
        print("dumps: wrote %d tests to tests/layouttests/dumps/%s" % (len(tests), name))
    solved = sorted(t for t in load_causes() if statuses.get(t) == "PASS")
    if solved:
        print("dumps: these pass now; remove them from tests/layouttests/dumps/causes.tsv: %s" % ", ".join(solved))


def regressions(statuses):
    """The baseline tests that no longer have their result, as (baseline file, test, status)."""
    return [(name, test, statuses.get(test, "MISSING")) for name, allowed, _ in BASELINES
            for test in load_baseline(name) if statuses.get(test, "MISSING") not in allowed]


# --- The report -------------------------------------------------------------------------------------------------------

def load_causes():
    """causes.tsv: why a test does not pass, as read from its difference by a person: {test: cause}."""
    path = os.path.join(DATA, "causes.tsv")
    if not os.path.exists(path):
        return {}
    with open(path) as f:
        return dict(line.rstrip("\n").split("\t") for line in f if line.strip() and not line.startswith("#"))


def cause_of(row, causes):
    if row["status"] not in ("SAME-TREE", "FAIL"):
        return "no dump: %s" % row["status"]
    if row["test"] in causes:
        return causes[row["test"]]
    # ImageOnlyFailure and Slow say nothing about the text of the dump.
    if {"Failure", "Crash", "Timeout"} & set(re.findall(r"\w+", row["gtk"])):
        return "WebKitGTK does not pass it either (its TestExpectations: %s)" % row["gtk"]
    return "not looked at yet"


def group_by_cause(rows):
    """The tests that do not pass, as [(cause, [row])], the largest group first."""
    causes, groups = load_causes(), collections.defaultdict(list)
    for row in rows:
        if row["status"] != "PASS":
            groups[cause_of(row, causes)].append(row)
    return sorted(groups.items(), key=lambda item: (-len(item[1]), item[0]))


def write_report(rows, out):
    with open(os.path.join(out, "results.tsv"), "w") as f:
        f.writelines("%s\t%s\t%s\t%s\n" % (r["test"], r["status"], r["gtk"], r["detail"]) for r in rows)
    with open(os.path.join(out, "actual.tsv"), "w") as f:
        f.writelines("%s\t%s\n" % (r["test"], escape(r["got"])) for r in rows if r["got"] is not None)
    with open(os.path.join(out, "differences.diff"), "w") as f:
        for row in rows:
            if row["got"] is not None and row["status"] != "PASS":
                f.writelines(line + "\n" for line in difflib.unified_diff(
                    normalized(row["want"]).split("\n"), normalized(row["got"]).split("\n"),
                    row["expected"], row["test"] + " (Margen)", lineterm="", n=2))
    counts = collections.Counter(r["status"] for r in rows)
    with open(os.path.join(out, "summary.txt"), "w") as f:
        f.write("tests %d\nexact %d\nsame_tree %d\nfailed %d\n" % (
            len(rows), counts["PASS"], counts["SAME-TREE"], len(rows) - counts["PASS"] - counts["SAME-TREE"]))
        for cause, members in group_by_cause(rows):
            f.write("\n%d  %s\n" % (len(members), cause))
            f.writelines("    %-9s %s\n" % (r["status"], r["test"]) for r in members)
    return counts


# --- The suite --------------------------------------------------------------------------------------------------------

def run(program, directories, out, workers, update):
    """Runs the suite and writes out/; returns (exit status, one-line result)."""
    start = time.time()
    rows = load_tests()
    if not rows:
        return 1, "render tree dumps: ERROR, tests/layouttests/dumps/tests.tsv lists no test"
    if not os.access(program, os.X_OK):
        return 1, "render tree dumps: ERROR, there is no program %s" % program
    os.makedirs(out, exist_ok=True)
    fetch_expected_results(directories)
    for i, row in enumerate(rows):
        row["index"], row["input"] = i, row["test"]
    with open(os.path.join(out, "worker-stderr.log"), "wb") as stderr_log:
        answers = run_parallel(rows, [program, "--root", LAYOUT_TESTS], webkit_font_env(out), stderr_log, workers, CHUNK,
                               PAGE_TIMEOUT)
    evaluate(rows, answers)
    counts = write_report(rows, out)
    statuses = {row["test"]: row["status"] for row in rows}
    lost = regressions(statuses)
    no_dump = [r for r in rows if r["status"] not in ("PASS", "SAME-TREE", "FAIL")]
    for name, test, status in lost:
        print("REGRESSION %s: %s (listed in tests/layouttests/dumps/%s)" % (test, status, name))
    for row in no_dump:
        print("NO DUMP %s: %s %s" % (row["test"], row["status"], row["detail"]))
    for cause, members in group_by_cause(rows):
        print("dumps: %3d  %s" % (len(members), cause))
    new = len({t for t, s in statuses.items() if s == "PASS"} - set(load_baseline("pass.txt")))
    print("dumps: %d tests in %.1f s; %d new exact passes" % (len(rows), time.time() - start, new))
    if update:
        accept(statuses)
    verdict = "REGRESSED against tests/layouttests/dumps" if lost else "PAGES WITHOUT A DUMP" if no_dump else "no regression"
    return (1 if lost or no_dump else 0), "render tree dumps: %d of %d exact, %d with the same tree only, %d failed; %s" % (
        counts["PASS"], len(rows), counts["SAME-TREE"], len(rows) - counts["PASS"] - counts["SAME-TREE"], verdict)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--accept", metavar="DIR", required=True, help="a run's dumps directory, with results.tsv")
    args = ap.parse_args()
    with open(os.path.join(args.accept, "results.tsv")) as f:
        statuses = dict(line.split("\t")[:2] for line in f)
    if not statuses:
        sys.exit("no result in %s" % args.accept)
    accept(statuses)
    return 0


if __name__ == "__main__":
    sys.exit(main())
