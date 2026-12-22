#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Ratchet check: a golden pass list may only grow.

  ratchet.py check GOLDEN CURRENT     exit 1 if any test in GOLDEN is missing from CURRENT
  ratchet.py grow  GOLDEN CURRENT     add tests that pass in CURRENT to GOLDEN (never removes anything)

Both files hold one test id per line (sorted). Lines starting with '#' are ignored.
"""
import sys


def load(path):
    try:
        with open(path) as f:
            return {line.strip() for line in f if line.strip() and not line.startswith("#")}
    except FileNotFoundError:
        return set()


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ("check", "grow"):
        sys.exit(__doc__)
    mode, golden_path, current_path = sys.argv[1:]
    golden, current = load(golden_path), load(current_path)

    if mode == "check":
        lost = sorted(golden - current)
        gained = current - golden
        print("golden: %d   current: %d   lost: %d   newly passing: %d" % (len(golden), len(current), len(lost), len(gained)))
        if lost:
            print("RED: tests that left the golden set:")
            for t in lost[:25]:
                print("  " + t)
            if len(lost) > 25:
                print("  ... and %d more" % (len(lost) - 25))
            sys.exit(1)
        print("GREEN")
        return

    merged = sorted(golden | current)
    with open(golden_path, "w") as f:
        f.write("\n".join(merged) + "\n")
    print("golden grew from %d to %d" % (len(golden), len(merged)))


if __name__ == "__main__":
    main()
