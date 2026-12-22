#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Put the web-platform-tests subset's two metrics into README.md: two badges and a per-area table.

Conformance: enrolled tests that pass, as a share of the enrolled tests.
Coverage:    enrolled test files, as a share of the applicable test files (the files of web-platform-tests in the
             directories tests/wpt/scope.tsv marks "in"; counted by scripts/verify/wpt-scope.py).
Both are defined in docs/TESTING.md. The table's rows are the areas of scope.tsv, so the two metrics of a row are about
the same part of web-platform-tests.

The results come from the directory of a run (scripts/verify/wpt.py --out DIR writes areas.json and results.tsv there; in
CI: the engine workflow's results), or from tests/wpt/baseline.tsv with --baseline. The script replaces the text between
the README's markers:
  <!-- wpt-badge:begin --> ... <!-- wpt-badge:end -->       the two badges in the header
  <!-- wpt-results:begin --> ... <!-- wpt-results:end -->   the definitions and table under "Web-platform-tests results"

Usage:
  scripts/verify/wpt-readme.py AREAS_JSON [--commit SHA] [--date YYYY-MM-DD] --write   update README.md from a run
  scripts/verify/wpt-readme.py AREAS_JSON [--commit SHA] [--date YYYY-MM-DD] --check   exit 1 if README.md differs from a run
  scripts/verify/wpt-readme.py AREAS_JSON --markdown                                   print the table (CI summary)
  scripts/verify/wpt-readme.py --baseline --write|--check|--markdown                   the same, from tests/wpt/baseline.tsv
  scripts/verify/wpt-readme.py --check-committed                                       exit 1 if README.md's numbers are stale
                                                                                       against the committed result files
  scripts/verify/wpt-readme.py --selftest                                              check the checks on made-up numbers

--check-committed needs only the repository. It reads the README's table and checks it against tests/wpt/baseline.tsv (every
enrolled test with its status), tests/wpt/scope.tsv (the applicable counts) and tests/reftests/WPT_REV, and checks that each
figure follows from the others (percentages, sums, badges). A run that gained passes before the baseline was updated makes
the README higher than the baseline, which is allowed; a README that is lower, or that does not add up, is stale.
"""
import argparse
import collections
import datetime
import importlib.util
import json
import os
import re
import sys
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
README = os.path.join(ROOT, "README.md")
REPO = "https://github.com/Daftscientist/margen"
COLUMNS = ["Area", "Tests passing", "Tests enrolled", "Conformance", "Files enrolled", "Files applicable", "Coverage"]


def _load_scope_module():
    """scripts/verify/wpt-scope.py has a dash in its name, so it is loaded by path."""
    spec = importlib.util.spec_from_file_location("wpt_scope", os.path.join(HERE, "wpt-scope.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


scope = _load_scope_module()


def percent_text(part, whole):
    return "%.1f%%" % (100.0 * part / whole if whole else 0.0)


def summarize(statuses, entries):
    """Per README row: tests enrolled, tests passing, test files enrolled and applicable test files.

    statuses is {test id: status} for every enrolled test. A test belongs to the row of the scope.tsv directory its test
    file is in, so a row's two metrics describe the same part of web-platform-tests."""
    by_path = {e["path"]: e for e in entries}
    rows = collections.OrderedDict((area, {"enrolled": 0, "passing": 0, "files": set(), "applicable": n})
                                   for area, n in scope.applicable_per_area(entries).items())
    for test, status in statuses.items():
        test_file = scope.test_file_of(test)
        entry = scope.entry_for(by_path, test_file)
        if entry is None or entry["status"] != "in":
            sys.exit("%s is enrolled but its directory is not in scope in tests/wpt/scope.tsv" % test)
        row = rows[entry["area"]]
        row["enrolled"] += 1
        row["passing"] += status == "PASS"
        row["files"].add(test_file)
    return collections.OrderedDict((area, dict(row, files=len(row["files"]))) for area, row in rows.items())


def totals(summary):
    return {key: sum(row[key] for row in summary.values()) for key in ("enrolled", "passing", "files", "applicable")}


def read_results(areas_json):
    """{test id: status} from the results.tsv beside areas.json."""
    path = os.path.join(os.path.dirname(os.path.abspath(areas_json)), "results.tsv")
    if not os.path.exists(path):
        sys.exit("%s has no results.tsv beside it; scripts/verify/wpt.py writes both" % areas_json)
    statuses = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            fields = line.rstrip("\n").split("\t")
            if len(fields) >= 3:
                statuses[fields[0]] = fields[-1]
    return statuses


def pinned_revision():
    with open(scope.WPT_REV) as f:
        return [line.strip() for line in f if line.strip() and not line.startswith("#")][0]


def revision_of(areas_json):
    if areas_json:
        with open(areas_json) as f:
            return json.load(f)["wpt_revision"]
    return pinned_revision()


def badges(summary):
    total = totals(summary)
    out = []
    for label, part, whole, meaning in (
            ("WPT conformance", total["passing"], total["enrolled"],
             "%s of %s enrolled tests pass" % (format(total["passing"], ","), format(total["enrolled"], ","))),
            ("WPT coverage", total["files"], total["applicable"],
             "%s of %s applicable test files are enrolled" % (format(total["files"], ","), format(total["applicable"], ",")))):
        rate = percent_text(part, whole)
        url = "https://img.shields.io/badge/%s-%s-536F0A?labelColor=181B17" % (urllib.parse.quote(label), urllib.parse.quote(rate))
        out.append('<a href="#web-platform-tests-results"><img alt="%s %s: %s" src="%s"></a>' % (label, rate, meaning, url))
    return "\n  ".join(out)


def row_text(name, row, bold=False):
    cells = [name, format(row["passing"], ","), format(row["enrolled"], ","),
             percent_text(row["passing"], row["enrolled"]) if row["enrolled"] else "n/a",
             format(row["files"], ","), format(row["applicable"], ","), percent_text(row["files"], row["applicable"])]
    if bold:
        cells = ["**%s**" % c for c in cells]
    return "| " + " | ".join(cells) + " |"


def table(summary):
    lines = ["| " + " | ".join(COLUMNS) + " |", "|---|---:|---:|---:|---:|---:|---:|"]
    lines += [row_text(area, row) for area, row in summary.items()]
    lines.append(row_text("All", totals(summary), bold=True))
    return "\n".join(lines)


DEFINITIONS = (
    "**Conformance** is the share of the enrolled tests that pass. **Coverage** is the share of the applicable test files "
    "that are enrolled: the applicable files are those of web-platform-tests in the directories Margen implements or will "
    "implement ([tests/wpt/scope.tsv](tests/wpt/scope.tsv)), and a file is enrolled when any of its tests is in the subset. "
    "Both are defined in [docs/TESTING.md](docs/TESTING.md#web-platform-tests-conformance-and-coverage).")


def measured_line(revision, commit, date):
    where = "commit [`%s`](%s/commit/%s)" % (commit[:8], REPO, commit) if commit else "this checkout"
    return ("Measured on %s at %s, against web-platform-tests `%s`, by the [engine workflow](.github/workflows/engine.yml), "
            "which updates this table on every merge to `main`. The script tests that run in Bun are the exception: their "
            "results are those of [the baseline](tests/wpt/baseline.tsv), which "
            "[`margen-wpt-bun`](scripts/verify/wpt-bun/margen-wpt-bun) measured and the same workflow checks on every run. "
            "What each area contains and how the tests run: [docs/TESTING.md](docs/TESTING.md)." % (date, where, revision[:8]))


def replace(text, name, content):
    """Puts content on its own lines between the two markers, which keep their indentation."""
    pattern = re.compile(r"(?P<indent>[ \t]*)<!-- %s:begin -->.*?<!-- %s:end -->" % (name, name), re.S)
    if not pattern.search(text):
        sys.exit("README.md has no <!-- %s:begin --> ... <!-- %s:end --> markers" % (name, name))
    return pattern.sub(lambda m: "%s<!-- %s:begin -->\n%s\n%s<!-- %s:end -->" % (m.group("indent"), name, content, m.group("indent"), name),
                       text, count=1)


def render(text, summary, measured):
    updated = replace(text, "wpt-badge", "  " + badges(summary))
    return replace(updated, "wpt-results", "\n".join([DEFINITIONS, "", table(summary), "", measured]))


def parse_readme(text):
    """The README's numbers: {row name: figures}, the two badges' percentages, and the revision in the footnote."""
    block = re.search(r"<!-- wpt-results:begin -->(.*?)<!-- wpt-results:end -->", text, re.S)
    head = re.search(r"<!-- wpt-badge:begin -->(.*?)<!-- wpt-badge:end -->", text, re.S)
    if not block or not head:
        sys.exit("README.md has no wpt-badge and wpt-results markers")
    rows = collections.OrderedDict()
    for line in block.group(1).split("\n"):
        line = line.strip()
        if not line.startswith("|"):
            continue
        cells = [c.strip().strip("*") for c in line.strip("|").split("|")]
        if len(cells) != len(COLUMNS) or cells[0] == COLUMNS[0] or set(cells[0]) <= set("-:"):
            continue
        number = lambda t: int(t.replace(",", ""))
        rows[cells[0]] = {"passing": number(cells[1]), "enrolled": number(cells[2]), "conformance": cells[3],
                          "files": number(cells[4]), "applicable": number(cells[5]), "coverage": cells[6]}
    badge_text = urllib.parse.unquote(head.group(1))
    conformance = re.search(r"WPT conformance-([\d.]+%)", badge_text)
    coverage = re.search(r"WPT coverage-([\d.]+%)", badge_text)
    revision = re.search(r"against web-platform-tests `([0-9a-f]+)`", block.group(1))
    return rows, (conformance and conformance.group(1), coverage and coverage.group(1)), revision and revision.group(1)


def check_committed(text, entries, baseline, revision):
    """Problems that make the README's numbers stale or wrong, found from the repository's own files."""
    rows, (badge_conformance, badge_coverage), named_revision = parse_readme(text)
    expected = summarize(baseline, entries)
    if list(rows) != list(expected) + ["All"]:
        return ["the README's rows are [%s], scope.tsv's areas are [%s]" % (", ".join(rows), ", ".join(list(expected) + ["All"]))]
    problems = []
    for area, want in expected.items():
        row = rows[area]
        if row["applicable"] != want["applicable"]:
            problems.append("%s: the README has %s applicable files, scope.tsv has %s" % (area, row["applicable"], want["applicable"]))
        for key, label in (("enrolled", "tests enrolled"), ("passing", "tests passing"), ("files", "files enrolled")):
            if row[key] < want[key]:
                problems.append("%s: the README has %s %s, the baseline has %s" % (area, row[key], label, want[key]))
    for area, row in rows.items():
        if row["passing"] > row["enrolled"]:
            problems.append("%s: more tests pass than are enrolled" % area)
        if row["files"] > row["applicable"]:
            problems.append("%s: more files are enrolled than are applicable" % area)
        conformance = percent_text(row["passing"], row["enrolled"]) if row["enrolled"] else "n/a"
        if row["conformance"] != conformance:
            problems.append("%s: conformance is %s, but %s of %s is %s" % (area, row["conformance"], row["passing"], row["enrolled"], conformance))
        coverage = percent_text(row["files"], row["applicable"])
        if row["coverage"] != coverage:
            problems.append("%s: coverage is %s, but %s of %s is %s" % (area, row["coverage"], row["files"], row["applicable"], coverage))
    for key in ("passing", "enrolled", "files", "applicable"):
        added = sum(row[key] for area, row in rows.items() if area != "All")
        if rows["All"][key] != added:
            problems.append("All: %s is %s, the rows add up to %s" % (key, rows["All"][key], added))
    if badge_conformance != rows["All"]["conformance"]:
        problems.append("the conformance badge says %s, the table's All row %s" % (badge_conformance, rows["All"]["conformance"]))
    if badge_coverage != rows["All"]["coverage"]:
        problems.append("the coverage badge says %s, the table's All row %s" % (badge_coverage, rows["All"]["coverage"]))
    if not named_revision or not revision.startswith(named_revision):
        problems.append("the README names web-platform-tests %s, the pinned revision is %s" % (named_revision, revision[:8]))
    return problems


def selftest():
    """The summary and the check, on made-up numbers."""
    entries = [{"path": "dom", "status": "in", "area": "DOM", "tests": "10", "reason": "x", "line": 1},
               {"path": "svg", "status": "in", "area": "SVG", "tests": "4", "reason": "x", "line": 2},
               {"path": "media", "status": "out", "area": "-", "tests": "-", "reason": "x", "line": 3}]
    saved, scope.AREA_ORDER = scope.AREA_ORDER, ["DOM", "SVG"]
    try:
        statuses = {"dom/a.html | one": "PASS", "dom/a.html | two": "FAIL", "dom/b.html": "PASS", "svg/c.svg": "PASS"}
        summary = summarize(statuses, entries)
        assert summary["DOM"] == {"enrolled": 3, "passing": 2, "files": 2, "applicable": 10}, summary
        assert summary["SVG"] == {"enrolled": 1, "passing": 1, "files": 1, "applicable": 4}, summary
        assert totals(summary) == {"enrolled": 4, "passing": 3, "files": 3, "applicable": 14}
        revision = "a" * 40
        text = "<!-- wpt-badge:begin -->\n<!-- wpt-badge:end -->\n<!-- wpt-results:begin -->\n<!-- wpt-results:end -->\n"
        good = render(text, summary, measured_line(revision, "", "2026-01-01"))
        assert "WPT%20conformance-75.0%25" in good and "WPT%20coverage-21.4%25" in good
        assert check_committed(good, entries, statuses, revision) == []
        # A README behind the baseline, one that does not add up, one with a wrong badge and one for another revision are stale.
        assert any("SVG" in p for p in check_committed(good, entries, dict(statuses, **{"svg/d.svg": "PASS"}), revision))
        assert check_committed(good.replace("| 66.7% |", "| 67.7% |"), entries, statuses, revision)
        assert any("badge" in p for p in check_committed(good.replace("conformance-75.0", "conformance-70.0"), entries, statuses, revision))
        assert any("pinned revision" in p for p in check_committed(good, entries, statuses, "b" * 40))
        # A run that gained passes before the baseline was updated is not stale.
        assert check_committed(good, entries, {"dom/a.html | one": "PASS"}, revision) == []
    finally:
        scope.AREA_ORDER = saved
    print("wpt-readme selftest: ok")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("areas", nargs="?", help="areas.json of a run; results.tsv must be beside it")
    ap.add_argument("--baseline", action="store_true", help="use tests/wpt/baseline.tsv instead of a run")
    ap.add_argument("--commit", default="")
    ap.add_argument("--date", default=datetime.date.today().isoformat())
    mode = ap.add_mutually_exclusive_group(required=True)
    for flag in ("write", "check", "markdown", "check-committed", "selftest"):
        mode.add_argument("--" + flag, action="store_true")
    args = ap.parse_args()
    if args.selftest:
        selftest()
        return 0
    entries = scope.read_scope()
    with open(README, encoding="utf-8") as f:
        text = f.read()
    if args.check_committed:
        problems = check_committed(text, entries, scope.baseline_ids(), pinned_revision())
        if problems:
            print("README.md's web-platform-tests numbers are stale or wrong; "
                  "scripts/verify/wpt-readme.py --baseline --write brings them up to date:")
            print("\n".join("  " + p for p in problems))
            return 1
        print("README.md's web-platform-tests numbers match tests/wpt/baseline.tsv, tests/wpt/scope.tsv and WPT_REV")
        return 0
    if args.baseline == bool(args.areas):
        sys.exit("give the areas.json of a run, or --baseline")
    summary = summarize(scope.baseline_ids() if args.baseline else read_results(args.areas), entries)
    if args.markdown:
        print(table(summary))
        return 0
    revision = revision_of(None if args.baseline else args.areas)
    if args.baseline:
        # The baseline has no date or commit: keep the README's own line, which says when the run was.
        old = re.search(r"^Measured on .*$", text, re.M)
        measured = old.group(0) if old else measured_line(revision, "", args.date)
    else:
        measured = measured_line(revision, args.commit, args.date)
    updated = render(text, summary, measured)
    if args.check:
        # The date and commit always differ from run to run; compare the numbers only.
        strip = lambda t: re.sub(r"Measured on .*", "", t)
        if strip(updated) != strip(text):
            print("README.md's web-platform-tests results differ from %s" % ("the baseline" if args.baseline else args.areas))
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
