#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Put the results of web-platform-tests into README.md: three badges and a per-area table.

Conformance:  engine tests that pass, as a share of the engine tests: reftests and testharness.js tests whose data is read
              without running them, on the whole engine.
Script tests: the same share for the pages of JavaScript run as written under Bun, on the window of libmargen.
Coverage:     test files enrolled in either, as a share of the applicable test files (the files of web-platform-tests in the
              directories tests/wpt/scope.tsv marks "in"; counted by scripts/verify/wpt-scope.py).
The first two test different things on different builds and are never added together. All are defined in docs/TESTING.md. The
table's rows are the areas of scope.tsv, so the figures of a row are about the same part of web-platform-tests.

The engine tests' results come from the directory of a run (scripts/verify/wpt.py --out DIR writes areas.json and results.tsv
there; in CI: the engine workflow's results), or from tests/wpt/baseline.tsv with --baseline. The script tests' results always
come from the repository, tests/wpt/script/ and tests/wpt/script-causes.tsv, which jobs of their own check. The script replaces
the text between the README's markers:
  <!-- wpt-badge:begin --> ... <!-- wpt-badge:end -->       the badges in the header
  <!-- wpt-results:begin --> ... <!-- wpt-results:end -->   the definitions and table under "Web-platform-tests results"

Usage:
  scripts/verify/wpt-readme.py AREAS_JSON [--commit SHA] [--date YYYY-MM-DD] --write   update README.md from a run
  scripts/verify/wpt-readme.py AREAS_JSON [--commit SHA] [--date YYYY-MM-DD] --check   exit 1 if README.md differs from a run
  scripts/verify/wpt-readme.py AREAS_JSON --markdown                                   print the table (CI summary)
  scripts/verify/wpt-readme.py --baseline --write|--check|--markdown                   the same, from tests/wpt/baseline.tsv
  scripts/verify/wpt-readme.py --check-committed                                       exit 1 if README.md's numbers are stale
                                                                                       against the committed result files
  scripts/verify/wpt-readme.py --selftest                                              check the checks on made-up numbers

--check-committed needs only the repository. It reads the README's table and checks it against the expected results
(tests/wpt/baseline.tsv, tests/wpt/script/), tests/wpt/scope.tsv (the applicable counts) and tests/reftests/WPT_REV, and checks
that each figure follows from the others (percentages, sums, badges). A run that gained passes before the baseline was updated
makes the README's engine tests higher than the baseline, which is allowed; a README that is lower, whose script tests differ
from tests/wpt/script/, or that does not add up, is stale.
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
COLUMNS = ["Area", "Engine tests passing", "Conformance", "Script tests passing", "Share", "Test files enrolled", "Coverage"]
# The pairs of counts in a row, each a cell "PART of WHOLE" and a cell with its percentage.
PAIRS = (("passing", "enrolled"), ("script_passing", "script_enrolled"), ("files", "applicable"))


def _load_scope_module():
    """scripts/verify/wpt-scope.py has a dash in its name, so it is loaded by path."""
    spec = importlib.util.spec_from_file_location("wpt_scope", os.path.join(HERE, "wpt-scope.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


scope = _load_scope_module()
sys.path.insert(0, HERE)
import wpt_script_baseline  # noqa: E402


def percent_text(part, whole):
    return "%.1f%%" % (100.0 * part / whole if whole else 0.0)


def summarize(statuses, script_pages, entries):
    """Per README row: the tests enrolled and passing of each kind, test files enrolled and applicable test files.

    statuses is {test id: status} for every engine test, script_pages {page: (passing, cases)} for the script tests. A test
    belongs to the row of the scope.tsv directory its test file is in, so a row's figures describe the same part of
    web-platform-tests."""
    by_path = {e["path"]: e for e in entries}
    rows = collections.OrderedDict((area, {"enrolled": 0, "passing": 0, "script_enrolled": 0, "script_passing": 0,
                                           "files": set(), "applicable": n})
                                   for area, n in scope.applicable_per_area(entries).items())

    def row_of(test_file):
        entry = scope.entry_for(by_path, test_file)
        if entry is None or entry["status"] != "in":
            sys.exit("%s is enrolled but its directory is not in scope in tests/wpt/scope.tsv" % test_file)
        rows[entry["area"]]["files"].add(test_file)
        return rows[entry["area"]]

    for test, status in statuses.items():
        row = row_of(scope.test_file_of(test))
        row["enrolled"] += 1
        row["passing"] += status == "PASS"
    for page, (passing, cases) in script_pages.items():
        row = row_of(page)
        row["script_enrolled"] += cases
        row["script_passing"] += passing
    return collections.OrderedDict((area, dict(row, files=len(row["files"]))) for area, row in rows.items())


def totals(summary):
    return {key: sum(row[key] for row in summary.values()) for pair in PAIRS for key in pair}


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


def counted(part, whole):
    return "%s of %s" % (format(part, ","), format(whole, ","))


def badges(summary):
    total = totals(summary)
    out = []
    for (part, whole), label, meaning in zip(PAIRS, ("WPT conformance", "WPT script tests", "WPT coverage"), (
            "%s reftests and value tests pass on the engine", "%s tests written in JavaScript pass under Bun",
            "%s applicable test files are enrolled")):
        rate = percent_text(total[part], total[whole])
        url = "https://img.shields.io/badge/%s-%s-536F0A?labelColor=181B17" % (urllib.parse.quote(label), urllib.parse.quote(rate))
        out.append('<a href="#web-platform-tests-results"><img alt="%s %s: %s" src="%s"></a>' % (
            label, rate, meaning % counted(total[part], total[whole]), url))
    return "\n  ".join(out)


def row_text(name, row, bold=False):
    cells = [name]
    for part, whole in PAIRS:
        cells += [counted(row[part], row[whole]), percent_text(row[part], row[whole])] if row[whole] else ["none", "n/a"]
    if bold:
        cells = ["**%s**" % c for c in cells]
    return "| " + " | ".join(cells) + " |"


def table(summary):
    lines = ["| " + " | ".join(COLUMNS) + " |", "|---|---:|---:|---:|---:|---:|---:|"]
    lines += [row_text(area, row) for area, row in summary.items()]
    lines.append(row_text("All", totals(summary), bold=True))
    return "\n".join(lines)


def causes_text(causes, summary):
    """The sentence on why script tests do not pass, from the measured groups (tests/wpt/script-causes.tsv)."""
    failing = sum(tests for _, tests, _ in causes)
    if not failing:
        return ""
    said = ["%s (%.0f%%)" % (cause[0].lower() + cause[1:], 100.0 * tests / failing) for cause, tests, _ in causes[:4]]
    return ("Of the %s that do not pass, grouped by their messages: %s; the rest are smaller groups "
            "([all of them](docs/TESTING.md#running-a-page-under-bun))." % (format(failing, ","), "; ".join(said)))


def definitions(summary, causes):
    total = totals(summary)
    return "\n".join([
        "Two results, which test different things and are not added together:",
        "",
        "- **Engine tests: %s pass (%s).** Reftests, which compare how two pages render, and tests of parsing and of computed "
        "values, whose data is read without running a script. They run on the whole engine, layout and painting included. "
        "**Conformance** is the share of them that pass." % (
            counted(total["passing"], total["enrolled"]), percent_text(total["passing"], total["enrolled"])),
        "- **Script tests: %s pass (%s).** Pages of JavaScript, run as written in Bun on Margen's `window` and `document`. They "
        "test the web API that programs call through `libmargen`, which does not reach all of the engine yet. %s" % (
            counted(total["script_passing"], total["script_enrolled"]),
            percent_text(total["script_passing"], total["script_enrolled"]), causes_text(causes, summary)),
        "",
        "**Coverage** is one figure for both: the share of the applicable test files that are enrolled in either. The applicable "
        "files are those of web-platform-tests in the directories Margen implements or will implement "
        "([tests/wpt/scope.tsv](tests/wpt/scope.tsv)). All three are defined in "
        "[docs/TESTING.md](docs/TESTING.md#web-platform-tests-conformance-and-coverage)."])


def measured_line(revision, commit, date):
    where = "commit [`%s`](%s/commit/%s)" % (commit[:8], REPO, commit) if commit else "this checkout"
    return ("Measured on %s at %s, against web-platform-tests `%s`, by the [engine workflow](.github/workflows/engine.yml), "
            "which updates the engine tests in this table on every merge to `main`. The script tests are as in the "
            "[expected results](tests/wpt/script), which the same workflow checks on every run. "
            "What each area contains and how the tests run: [docs/TESTING.md](docs/TESTING.md)." % (date, where, revision[:8]))


def replace(text, name, content):
    """Puts content on its own lines between the two markers, which keep their indentation."""
    pattern = re.compile(r"(?P<indent>[ \t]*)<!-- %s:begin -->.*?<!-- %s:end -->" % (name, name), re.S)
    if not pattern.search(text):
        sys.exit("README.md has no <!-- %s:begin --> ... <!-- %s:end --> markers" % (name, name))
    return pattern.sub(lambda m: "%s<!-- %s:begin -->\n%s\n%s<!-- %s:end -->" % (m.group("indent"), name, content, m.group("indent"), name),
                       text, count=1)


def render(text, summary, causes, measured):
    updated = replace(text, "wpt-badge", "  " + badges(summary))
    return replace(updated, "wpt-results", "\n".join([definitions(summary, causes), "", table(summary), "", measured]))


def parse_readme(text):
    """The README's numbers: {row name: figures}, the badges' percentages in the order of PAIRS, and the revision in the footnote."""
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
        row = {}
        for (part, whole), text_of, rate in zip(PAIRS, cells[1::2], cells[2::2]):
            counts = [int(n.replace(",", "")) for n in text_of.split(" of ")] if " of " in text_of else [0, 0]
            row.update({part: counts[0], whole: counts[1], part + "_rate": rate})
        rows[cells[0]] = row
    badge_text = urllib.parse.unquote(head.group(1))
    shown = [re.search(r"badge/%s-([\d.]+%%)" % label, badge_text)
             for label in ("WPT conformance", "WPT script tests", "WPT coverage")]
    revision = re.search(r"against web-platform-tests `([0-9a-f]+)`", block.group(1))
    return rows, [match and match.group(1) for match in shown], revision and revision.group(1)


def check_committed(text, entries, baseline, script_pages, causes, revision):
    """Problems that make the README's numbers stale or wrong, found from the repository's own files."""
    rows, shown, named_revision = parse_readme(text)
    expected = summarize(baseline, script_pages, entries)
    if list(rows) != list(expected) + ["All"]:
        return ["the README's rows are [%s], scope.tsv's areas are [%s]" % (", ".join(rows), ", ".join(list(expected) + ["All"]))]
    problems = []
    names = {"enrolled": "engine tests", "passing": "engine tests passing", "script_enrolled": "script tests",
             "script_passing": "script tests passing", "files": "files enrolled", "applicable": "applicable files"}
    for area, want in expected.items():
        row = rows[area]
        for key in ("applicable", "script_enrolled", "script_passing"):
            if row[key] != want[key]:
                problems.append("%s: the README has %s %s, the repository's files have %s" % (area, row[key], names[key], want[key]))
        for key in ("enrolled", "passing", "files"):
            if row[key] < want[key]:
                problems.append("%s: the README has %s %s, the baseline has %s" % (area, row[key], names[key], want[key]))
    for area, row in rows.items():
        for part, whole in PAIRS:
            if row[part] > row[whole]:
                problems.append("%s: more %s than %s" % (area, names[part], names[whole]))
            rate = percent_text(row[part], row[whole]) if row[whole] else "n/a"
            if row[part + "_rate"] != rate:
                problems.append("%s: the README says %s, but %s of %s %s is %s" % (
                    area, row[part + "_rate"], row[part], row[whole], names[whole], rate))
    for pair in PAIRS:
        for key in pair:
            added = sum(row[key] for area, row in rows.items() if area != "All")
            if rows["All"][key] != added:
                problems.append("All: %s is %s, the rows add up to %s" % (names[key], rows["All"][key], added))
    for (part, whole), badge in zip(PAIRS, shown):
        if badge != rows["All"][part + "_rate"]:
            problems.append("the badge for %s says %s, the table's All row %s" % (names[part], badge, rows["All"][part + "_rate"]))
    failing, grouped = sum(cases - passing for passing, cases in script_pages.values()), sum(tests for _, tests, _ in causes)
    if failing != grouped:
        problems.append("tests/wpt/script-causes.tsv groups %d script tests, tests/wpt/script/ has %d that do not pass" % (grouped, failing))
    figures = r"<!-- wpt-results:begin -->(.*?)\n\| Area"
    good = definitions({a: row for a, row in rows.items() if a != "All"}, causes)
    if re.search(figures, text, re.S).group(1).strip() != good.strip():
        problems.append("the text above the table does not give the table's figures")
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
        pages, causes = {"dom/b.html": (1, 4), "dom/s.html": (4, 4)}, [("No layout", 2, 1), ("Other", 1, 1)]
        summary = summarize(statuses, pages, entries)
        assert summary["DOM"] == {"enrolled": 3, "passing": 2, "script_enrolled": 8, "script_passing": 5, "files": 3,
                                  "applicable": 10}, summary
        assert summary["SVG"] == {"enrolled": 1, "passing": 1, "script_enrolled": 0, "script_passing": 0, "files": 1,
                                  "applicable": 4}, summary
        revision = "a" * 40
        text = "<!-- wpt-badge:begin -->\n<!-- wpt-badge:end -->\n<!-- wpt-results:begin -->\n<!-- wpt-results:end -->\n"
        good = render(text, summary, causes, measured_line(revision, "", "2026-01-01"))
        # The two results stay apart, in the badges and in the table's last row.
        assert "WPT%20conformance-75.0%25" in good and "WPT%20script%20tests-62.5%25" in good and "WPT%20coverage-28.6%25" in good
        assert "| **All** | **3 of 4** | **75.0%** | **5 of 8** | **62.5%** | **4 of 14** | **28.6%** |" in good, good
        assert "no layout (67%); other (33%)" in good

        def problems(text=good, baseline=statuses, pages=pages, causes=causes, revision=revision):
            return check_committed(text, entries, baseline, pages, causes, revision)
        assert problems() == []
        # A README behind the baseline, one that does not add up, one with a wrong badge and one for another revision are stale.
        assert any("SVG" in p for p in problems(baseline=dict(statuses, **{"svg/d.svg": "PASS"})))
        assert problems(good.replace("| 66.7% |", "| 67.7% |"))
        assert any("badge" in p for p in problems(good.replace("conformance-75.0", "conformance-70.0")))
        assert any("badge" in p for p in problems(good.replace("tests-62.5", "tests-70.0")))
        assert any("above the table" in p for p in problems(good.replace("5 of 8 pass", "6 of 8 pass")))
        assert any("pinned revision" in p for p in problems(revision="b" * 40))
        # A run that gained passes before the baseline was updated is not stale. The script tests have to be the same.
        assert problems(baseline={"dom/a.html | one": "PASS"}) == []
        assert any("script tests passing" in p for p in problems(pages=dict(pages, **{"dom/s.html": (3, 4)})))
        assert any("script-causes" in p for p in problems(causes=causes[:1]))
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
        problems = check_committed(text, entries, scope.baseline_ids(), scope.script_pages(), wpt_script_baseline.read_causes(),
                                   pinned_revision())
        if problems:
            print("README.md's web-platform-tests numbers are stale or wrong; "
                  "scripts/verify/wpt-readme.py --baseline --write brings them up to date:")
            print("\n".join("  " + p for p in problems))
            return 1
        print("README.md's web-platform-tests numbers match tests/wpt/baseline.tsv, tests/wpt/script/, tests/wpt/scope.tsv and WPT_REV")
        return 0
    if args.baseline == bool(args.areas):
        sys.exit("give the areas.json of a run, or --baseline")
    summary = summarize(scope.baseline_ids() if args.baseline else read_results(args.areas), scope.script_pages(), entries)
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
    updated = render(text, summary, wpt_script_baseline.read_causes(), measured)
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
