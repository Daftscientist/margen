#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Find which WebKit default settings (numbered in webkit/Source/Margen/WebKitDefaults.cpp) change reftest results.

For a list of tests that pass without the defaults, skipping a range of settings recovers some of them.
Recursive halving finds every setting whose removal recovers at least one test, and prints it with the
number of tests it fixes. Usage: scripts/bisect-defaults.py LOST_TESTS_FILE
"""
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
COUNT = 582


def passing(tests_file, lo, hi):
    env = dict(os.environ, MARGEN_DEFAULTS_SKIP="%d-%d" % (lo, hi))
    out = subprocess.run(["python3", "-I", os.path.join(ROOT, "scripts", "run-reftests.py"), "--tier", "full",
                          "--tests", tests_file, "--workers", "2", "--name", "bis"],
                         env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=ROOT).stdout.decode()
    match = re.search(r"PASS=(\d+)", out)
    return int(match.group(1)) if match else 0


def names():
    result, index = {}, 0
    for line in open(os.path.join(ROOT, "webkit", "Source", "Margen", "WebKitDefaults.cpp")):
        m = re.search(r"if \(include\((\d+)\)\) settings\.(\w+)\((.*)\);", line)
        if m:
            result.setdefault(int(m.group(1)), (m.group(2), m.group(3)))
    return result


def search(tests_file, lo, hi, base, found):
    gain = passing(tests_file, lo, hi) - base
    if gain <= 0:
        return
    if lo == hi:
        found.append((lo, gain))
        return
    mid = (lo + hi) // 2
    search(tests_file, lo, mid, base, found)
    search(tests_file, mid + 1, hi, base, found)


def main():
    tests_file = sys.argv[1]
    base = passing(tests_file, COUNT + 10, COUNT + 10)  # nothing skipped
    print("baseline passes with all defaults: %d" % base, flush=True)
    found = []
    search(tests_file, 0, COUNT - 1, base, found)
    table = names()
    print("settings whose removal recovers tests:")
    for index, gain in sorted(found):
        print("  #%d %s(%s): +%d tests" % (index, *table.get(index, ("?", "?")), gain))


if __name__ == "__main__":
    main()
