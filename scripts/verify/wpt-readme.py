#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Put the web-platform-tests subset's results into README.md: a badge with the overall pass rate and a per-area table.

Reads the areas.json that scripts/verify/wpt.py writes (in CI: the engine workflow's results) and replaces the text
between the README's markers:
  <!-- wpt-badge:begin --> ... <!-- wpt-badge:end -->       the badge in the header
  <!-- wpt-results:begin --> ... <!-- wpt-results:end -->   the table under "Web-platform-tests results"

Usage:
  scripts/verify/wpt-readme.py AREAS_JSON [--commit SHA] [--date YYYY-MM-DD] --write    update README.md
  scripts/verify/wpt-readme.py AREAS_JSON [--commit SHA] [--date YYYY-MM-DD] --check    exit 1 if README.md differs
  scripts/verify/wpt-readme.py AREAS_JSON --markdown                                    print the table (CI summary)
"""
import argparse
import datetime
import json
import os
import re
import sys
import urllib.parse

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
README = os.path.join(ROOT, "README.md")
REPO = "https://github.com/Daftscientist/margen"


def percent(passed, total):
    return 100.0 * passed / total if total else 0.0


def badge(summary):
    rate = "%.1f%%" % percent(summary["passed"], summary["total"])
    url = "https://img.shields.io/badge/%s-%s-536F0A?labelColor=181B17" % (
        urllib.parse.quote("WPT subset"), urllib.parse.quote("%s passing" % rate))
    alt = "Web-platform-tests subset: %s of %s passing (%s)" % (format(summary["passed"], ","), format(summary["total"], ","), rate)
    return '<a href="#web-platform-tests-results"><img alt="%s" src="%s"></a>' % (alt, url)


def table(summary):
    lines = ["| Area | Passed | Total | Pass rate |", "|---|---:|---:|---:|"]
    for area, counts in summary["areas"].items():
        lines.append("| %s | %s | %s | %.1f%% |" % (area, format(counts["passed"], ","), format(counts["total"], ","),
                                                    percent(counts["passed"], counts["total"])))
    lines.append("| **All** | **%s** | **%s** | **%.1f%%** |" % (format(summary["passed"], ","), format(summary["total"], ","),
                                                             percent(summary["passed"], summary["total"])))
    return "\n".join(lines)


def results_block(summary, commit, date):
    where = "commit [`%s`](%s/commit/%s)" % (commit[:8], REPO, commit) if commit else "this checkout"
    return "\n".join([
        table(summary),
        "",
        "Measured on %s at %s, against web-platform-tests `%s`, by the [engine workflow](.github/workflows/engine.yml), "
        "which updates this table on every merge to `main`. What each area contains and how the tests run without a "
        "JavaScript engine: [docs/TESTING.md](docs/TESTING.md)." % (date, where, summary["wpt_revision"][:8]),
    ])


def replace(text, name, content):
    """Puts content on its own lines between the two markers, which keep their indentation."""
    pattern = re.compile(r"(?P<indent>[ \t]*)<!-- %s:begin -->.*?<!-- %s:end -->" % (name, name), re.S)
    if not pattern.search(text):
        sys.exit("README.md has no <!-- %s:begin --> ... <!-- %s:end --> markers" % (name, name))
    return pattern.sub(lambda m: "%s<!-- %s:begin -->\n%s\n%s<!-- %s:end -->" % (m.group("indent"), name, content, m.group("indent"), name),
                       text, count=1)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("areas")
    ap.add_argument("--commit", default="")
    ap.add_argument("--date", default=datetime.date.today().isoformat())
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--write", action="store_true")
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--markdown", action="store_true")
    args = ap.parse_args()
    with open(args.areas) as f:
        summary = json.load(f)
    if args.markdown:
        print(table(summary))
        return 0
    with open(README, encoding="utf-8") as f:
        text = f.read()
    updated = replace(text, "wpt-badge", "  " + badge(summary))
    updated = replace(updated, "wpt-results", results_block(summary, args.commit, args.date))
    if args.check:
        # The date and commit always differ from run to run; compare the numbers only.
        strip = lambda t: re.sub(r"Measured on .*", "", t)
        if strip(updated) != strip(text):
            print("README.md's web-platform-tests results differ from %s" % args.areas)
            return 1
        return 0
    if updated != text:
        with open(README, "w", encoding="utf-8") as f:
            f.write(updated)
        print("README.md: web-platform-tests results updated")
    else:
        print("README.md: web-platform-tests results already up to date")
    return 0


if __name__ == "__main__":
    sys.exit(main())
