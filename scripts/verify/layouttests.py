#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""WebKit LayoutTests, run through the integrated engine: the reference tests here, the render tree dump tests after them.

WebKit's reftests pair a test page with a reference named after it: foo-expected.html (must render the same) or
foo-expected-mismatch.html (must render differently). The set used here (tests/layouttests/README.md) is chosen
mechanically from a few LayoutTests directories at the pinned revision, with the same exclusion rules as the WPT
reftests (scripts/reftest-manifest.py): no scripts (the engine has none), frames, plugins, media or canvas. It is listed in
tests/layouttests/tests.tsv with each comparison's fuzzy tolerance, so the set and its tolerances are reviewed like code.

Comparison: margen_reftest at 800x600, device pixel ratio 1. Exact RGBA unless the test or its reference declares
<meta name=fuzzy content="maxDifference=A-B; totalPixels=C-D">, as WebKit's own runner reads it.

The render tree dump tests of the same directories (scripts/verify/layouttest_dumps.py, tests/layouttests/dumps/) follow,
with their own lists, baselines and numbers. Before them runs the test of the runner itself
(tests/layouttests/dumps/test_runner.py): both suites use the same code to run pages and to see a crash or a hang.

Modes:
  --select            rescan the checkout and rewrite tests.tsv and excluded.tsv of both suites
  (default)           run both; write --out/results.tsv (test, status, detail), pass.txt and dumps/, and compare with the
                      baselines: exit 1 if a listed test no longer passes. The last line printed has both results
  --update-baseline   after the run, add the new non-blank passes to tests/layouttests/pass.txt (it only grows) and the new
                      dump results to tests/layouttests/dumps/pass.txt and same-tree.txt

Usage: scripts/verify/layouttests.py [--select] [--out DIR] [--workers N] [--update-baseline]   (BUILD_DIR: build tree)
"""
import argparse
import collections
import importlib.util
import os
import re
import subprocess
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
LAYOUT_TESTS = os.path.join(ROOT, "third_party", "webkit-layouttests", "LayoutTests")
BUILD_DIR = os.path.join(ROOT, os.environ.get("BUILD_DIR") or os.path.join("build", "htmlcss"))
LIST = os.path.join(ROOT, "tests", "layouttests", "tests.tsv")
EXCLUDED = os.path.join(ROOT, "tests", "layouttests", "excluded.tsv")
BASELINE = os.path.join(ROOT, "tests", "layouttests", "pass.txt")
DIRECTORIES = ["fast/block", "fast/inline", "fast/css", "fast/selectors", "fast/text", "fast/css-generated-content",
               "fast/lists", "fast/dynamic", "fast/flexbox", "fast/css-grid-layout", "fast/table", "fast/multicol",
               "fast/replaced",
               # Painting (crates/paintcompose).
               "fast/backgrounds", "fast/borders", "fast/box-decoration-break", "fast/box-shadow", "fast/clip",
               "fast/gradients", "fast/images", "fast/layers", "fast/masking", "fast/reflections", "fast/transforms",
               "css3/background", "css3/blending", "css3/color", "css3/filters", "css3/images", "css3/masking",
               "css3/text-decoration",
               # SVG (crates/svgdom and the SVG renderers and painters): the whole of WebKit's SVG tests.
               "svg"]
EXTENSIONS = (".html", ".htm", ".xhtml", ".xht", ".svg")
CHUNK = 200
EDGE_TIMEOUT = 40.0

# The WPT manifest's mechanical rules and fuzzy reader, so both suites exclude and compare the same way.
_spec = importlib.util.spec_from_file_location("reftest_manifest", os.path.join(ROOT, "scripts", "reftest-manifest.py"))
reftest_manifest = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(reftest_manifest)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import layouttest_dumps  # noqa: E402
sys.path.insert(0, os.path.join(ROOT, "tests", "fonts"))
import runner_fonts  # noqa: E402
# WebKit's test controller hooks (window.testRunner, window.internals) need scripts; listed so the reason is explicit.
EXTRA_RULES = [
    ("test-runner", re.compile(r"testRunner|internals\.", re.I)),
]


def read(path):
    with open(path, "rb") as f:
        return f.read().decode("utf-8", errors="replace")


def exclusion(texts):
    for name, pattern in reftest_manifest.RULES + EXTRA_RULES:
        if any(pattern.search(t) for t in texts):
            return name
    return None


def fuzzy_of(texts):
    """The tolerance declared by the test or its reference (the test's wins), as "maxMin,maxMax,pixMin,pixMax" or "-"."""
    for text in texts:
        m = reftest_manifest.META_FUZZY.search(text) or reftest_manifest.META_FUZZY_REV.search(text)
        if m:
            return ",".join(str(v) for v in reftest_manifest.parse_fuzzy(m.group(1)))
    return "-"


def select_tests():
    chosen, excluded = [], []
    for directory in DIRECTORIES:
        for dirpath, dirnames, filenames in os.walk(os.path.join(LAYOUT_TESTS, directory)):
            dirnames[:] = sorted(d for d in dirnames if d not in ("resources", "script-tests"))
            names = set(filenames)
            for name in sorted(filenames):
                base, ext = os.path.splitext(name)
                if ext not in EXTENSIONS or "-expected" in base:
                    continue
                refs = [(rel, base + suffix + e) for rel, suffix in (("match", "-expected"), ("mismatch", "-expected-mismatch"))
                        for e in EXTENSIONS if base + suffix + e in names]
                if not refs:
                    continue
                test = os.path.relpath(os.path.join(dirpath, name), LAYOUT_TESTS)
                for relation, ref_name in refs:
                    ref = os.path.relpath(os.path.join(dirpath, ref_name), LAYOUT_TESTS)
                    texts = [read(os.path.join(LAYOUT_TESTS, test)), read(os.path.join(LAYOUT_TESTS, ref))]
                    reason = exclusion(texts)
                    if reason:
                        excluded.append((test, reason))
                    else:
                        chosen.append((test, relation, ref, fuzzy_of(texts)))
    with open(LIST, "w") as f:
        f.write("# WebKit LayoutTests reftests run through the integrated engine (tests/layouttests/README.md).\n"
                "# test <TAB> match|mismatch <TAB> reference <TAB> fuzzy tolerance (maxDifference min,max,totalPixels min,max;\n"
                "# - for an exact comparison). Generated by scripts/verify/layouttests.py --select; paths below LayoutTests/.\n")
        for row in chosen:
            f.write("\t".join(row) + "\n")
    with open(EXCLUDED, "w") as f:
        f.write("# LayoutTests reftests in the scanned directories that are left out, and the rule that excluded them.\n")
        for test, reason in sorted(set(excluded)):
            f.write("%s\t%s\n" % (test, reason))
    reasons = collections.Counter(r for _, r in set(excluded))
    print("selected %d comparisons (%d with a fuzzy tolerance); excluded %d tests: %s" % (
        len(chosen), sum(1 for c in chosen if c[3] != "-"), len(set(excluded)), dict(reasons)))


def load_list():
    rows = []
    with open(LIST) as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            test, relation, ref, fuzzy = line.rstrip("\n").split("\t")
            rows.append({"test": test, "rel": relation, "ref": ref, "fuzzy": fuzzy})
    return rows


def suite_fonts(out):
    """The fonts the tests were written for, besides the bundled ones: (directories, configuration files).

    They are the files and the names of the test runner of WebKit's Linux ports, which the render tree dump tests use
    alone. The font step of those tests fetches them into the checkout and puts them in out/fonts."""
    os.makedirs(out, exist_ok=True)
    layouttest_dumps.webkit_font_env(out)
    names = os.path.join(layouttest_dumps.CHECKOUT, layouttest_dumps.WEBKIT_FONTS, "fonts.conf")
    # FontWithFeatures, the font of the tests of OpenType features: only the macOS runner installs it, and
    # fast/text/multiple-feature-properties.html compares nothing without it.
    features = os.path.join(out, "feature-fonts")
    os.makedirs(features, exist_ok=True)
    for name in ("FontWithFeatures.otf", "FontWithFeatures.ttf"):
        if not os.path.lexists(os.path.join(features, name)):
            os.symlink(os.path.join(LAYOUT_TESTS, "css3", "resources", name), os.path.join(features, name))
    return [os.path.join(out, "fonts"), features], [os.path.join(ROOT, "tests", "layouttests", "fonts.conf"), names]


def run(out, workers, update):
    """Runs the reference tests and writes out/; returns (exit status, one-line result)."""
    os.makedirs(out, exist_ok=True)
    rows = load_list()
    if not rows:
        return 1, "layouttests: ERROR, tests/layouttests/tests.tsv lists no test"
    for i, row in enumerate(rows):
        row["index"], row["input"] = i, "\t".join((row["rel"], row["test"], row["ref"], row["fuzzy"]))
    env = runner_fonts.environment(os.path.join(out, "fonts.conf"), os.path.join(out, "fc-cache"),
                                   *suite_fonts(os.path.join(out, "webkit-fonts")))
    start = time.time()
    command = [os.path.join(BUILD_DIR, "bin", "margen_reftest"), "--root", LAYOUT_TESTS, "--size", "800x600"]
    with open(os.path.join(out, "worker-stderr.log"), "ab") as stderr_log:
        results = layouttest_dumps.run_parallel(rows, command, env, stderr_log, workers, CHUNK, EDGE_TIMEOUT)

    # A test passes when every one of its comparisons passes (a test may have both a match and a mismatch reference).
    per_test = collections.OrderedDict()
    for row in rows:
        status, detail = results.get(row["index"], ("MISSING", ""))
        entry = per_test.setdefault(row["test"], {"status": "PASS", "details": [], "blank": True})
        if status != "PASS" and entry["status"] == "PASS":
            entry["status"] = status
        entry["details"].append("%s %s: %s" % (row["rel"], row["ref"], detail))
        entry["blank"] = entry["blank"] and "blank=1" in detail
    with open(os.path.join(out, "results.tsv"), "w") as f:
        for test, entry in per_test.items():
            f.write("%s\t%s\t%s\n" % (test, entry["status"], "; ".join(entry["details"])))
    passing = sorted(t for t, e in per_test.items() if e["status"] == "PASS")
    # Blank-versus-blank passes count as passes, but only non-blank ones join the baseline (as for tests/golden/).
    solid = [t for t in passing if not per_test[t]["blank"]]
    with open(os.path.join(out, "pass.txt"), "w") as f:
        f.write("".join(t + "\n" for t in solid))
    counts = collections.Counter(e["status"] for e in per_test.values())
    print("layouttests: %d tests (%d comparisons) in %.0f s: %s; %d of the passes are blank versus blank" % (
        len(per_test), len(rows), time.time() - start, ", ".join("%s=%d" % kv for kv in sorted(counts.items())),
        len(passing) - len(solid)))

    baseline = []
    if os.path.exists(BASELINE):
        baseline = [line.strip() for line in open(BASELINE) if line.strip() and not line.startswith("#")]
    lost = [t for t in baseline if per_test.get(t, {"status": "MISSING"})["status"] != "PASS"]
    gained = sorted(set(solid) - set(baseline))
    for t in lost:
        print("REGRESSION %s: %s" % (t, per_test.get(t, {"status": "MISSING"})["status"]))
    print("baseline: %d listed passes; %d no longer pass; %d new non-blank passes" % (len(baseline), len(lost), len(gained)))
    if update:
        merged = sorted(set(baseline) | set(solid))
        with open(BASELINE, "w") as f:
            f.write("# LayoutTests reftests that pass (non-blank), sorted. The list only grows (tests/layouttests/README.md).\n")
            f.write("".join(t + "\n" for t in merged))
        print("baseline: wrote %d tests to %s" % (len(merged), os.path.relpath(BASELINE, ROOT)))
    with open(os.path.join(out, "summary.txt"), "w") as f:
        f.write("tests %d\npassed %d\nblank_passes %d\nbaseline %d\nregressions %d\n" % (
            len(per_test), len(passing), len(passing) - len(solid), len(baseline), len(lost)))
    return (1 if lost else 0), "layouttests: %d of %d passed; %s" % (
        len(passing), len(per_test), "REGRESSED against tests/layouttests/pass.txt" if lost else "no regression")


def test_the_runner():
    """The runner's own test; returns (exit status, one-line result)."""
    done = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tests", "layouttests", "dumps", "test_runner.py")])
    return (1, "the runner's own test FAILED") if done.returncode else (0, "")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--select", action="store_true")
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "layouttests"))
    ap.add_argument("--workers", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    ap.add_argument("--update-baseline", action="store_true")
    args = ap.parse_args()
    if not os.path.isdir(LAYOUT_TESTS):
        sys.exit("missing %s: run scripts/verify/fetch-suites.sh" % LAYOUT_TESTS)
    if args.select:
        select_tests()
        layouttest_dumps.select_tests(DIRECTORIES)
        return 0
    outcomes = [run(args.out, args.workers, args.update_baseline)]
    print(outcomes[0][1], flush=True)
    outcomes.append(test_the_runner())
    outcomes.append(layouttest_dumps.run(os.path.join(BUILD_DIR, "bin", "margen_treedump"), DIRECTORIES,
                                         os.path.join(args.out, "dumps"), args.workers, args.update_baseline))
    # margen-engine shows the last line of the step.
    print(" | ".join(line for _, line in outcomes if line))
    return max(status for status, _ in outcomes)


if __name__ == "__main__":
    sys.exit(main())
