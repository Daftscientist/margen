#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""The expected results of the script tests (the web-platform-tests pages run under Bun), in a compact form.

tests/wpt/script/ has one file per "in" directory of tests/wpt/scope.tsv: css/css-grid.tsv for css/css-grid. There are over
300,000 cases, so a file does not list them all by name. A page is one line, then a line for each case that does not pass:

  PAGE <TAB> PASSING/CASES <TAB> KEYS       the page, relative to the file's directory
  <TAB> STATUS <TAB> NAME                   a case that does not pass: F FAIL, T TIMEOUT, N NOTRUN, E ERROR, C CRASH,
                                            P PRECONDITION_FAILED. A long name is cut in the middle and ends in ~ and its
                                            key. An empty name is the page's own row: its harness ended with that status

KEYS are those of the passing cases: four characters each, a hash of the case's name, sorted. So a case that is lost is
noticed, and a case that is gone is too, although no name is written. A page with many has them on lines of their own, by
first character, so that one case changes one short line:

  <TAB> + <TAB> CHARACTER REST REST ...     (three characters each, no spaces)

A page where nothing passes has no case lines. Its line has the keys of all its cases, to notice one that is gone.

Pages and lines are sorted, so the same results give the same files. Two names of a page have the same key once in 16
million pairs; keys are counted, so a case that is gone would go unnoticed only if a new case of its page had its key.

Usage: wpt_script_baseline.py --selftest | --totals
       wpt_script_baseline.py --update RUN
       wpt_script_baseline.py --take RUN PAGE...
RUN is the wpt/ directory of the results of a run of every page: `gh run download <run> -n script-test-results -D build/script`
of a run of the engine workflow, then build/script/wpt.
--update takes every result, and so all that is new, but changes nothing and exits with 1 when a listed test got worse.
--take is for a loss that is expected, after its reason is written down (tests/wpt/README.md): it takes the results of the
named pages, and only those. A page without results in RUN is taken out. RUN's causes (script-causes.tsv) come with them.
"""
import base64
import collections
import hashlib
import os
import re
import shutil
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
DIRECTORY = os.path.join(ROOT, "tests", "wpt", "script")
CAUSES = os.path.join(ROOT, "tests", "wpt", "script-causes.tsv")
CODES = {"FAIL": "F", "TIMEOUT": "T", "NOTRUN": "N", "ERROR": "E", "CRASH": "C", "PRECONDITION_FAILED": "P"}
STATUSES = {code: status for status, code in CODES.items()}
HEAD, TAIL = 24, 12        # the characters kept of a long name
KEYS_IN_LINE = 64          # a page with more keys has them on lines of their own

# passed, total: numbers of cases. keys: a Counter of the passing cases' keys, or of all cases' when none passes.
# failing: [(status, short name)] of the cases that do not pass, or None when none passes (then only keys tells them).
Page = collections.namedtuple("Page", "passed total keys failing")


def key_of(name):
    return base64.urlsafe_b64encode(hashlib.sha256(name.encode("utf-8", "surrogatepass")).digest()[:3]).decode()


def short_name(name):
    """The name as the files have it: control characters written out, and the middle of a long one left out."""
    text = re.sub(r"[\x00-\x1f\x7f-\x9f\u2028\u2029\ud800-\udfff]", lambda m: "\\u%04x" % ord(m.group()), name)
    if len(text) <= HEAD + TAIL + 6:
        return text
    return "%s…%s~%s" % (text[:HEAD], text[-TAIL:], key_of(name))


def by_page(results):
    """{page: {case name: status}} from {id: status}; the page's own row has the name ""."""
    pages = {}
    for test, status in results.items():
        page, _, name = test.partition(" | ")
        pages.setdefault(page, {})[name] = status
    return pages


def page_of(cases):
    """The Page of one page's {case name: status}."""
    passing = [name for name, status in cases.items() if status == "PASS"]
    if not passing:
        return Page(0, len(cases), collections.Counter(map(key_of, cases)), None)
    return Page(len(passing), len(cases), collections.Counter(map(key_of, passing)),
                sorted(((s, short_name(n)) for n, s in cases.items() if s != "PASS"), key=lambda f: (f[1], f[0])))


def from_results(results):
    return {page: page_of(cases) for page, cases in by_page(results).items()}


def page_lines(name, page):
    keys = sorted(page.keys.elements())
    if len(keys) <= KEYS_IN_LINE:
        lines = ["%s\t%d/%d\t%s" % (name, page.passed, page.total, "".join(keys))]
    else:
        groups = collections.OrderedDict()
        for key in keys:
            groups.setdefault(key[0], []).append(key[1:])
        lines = ["%s\t%d/%d\t" % (name, page.passed, page.total)]
        lines += ["\t+\t%s%s" % (first, "".join(rest)) for first, rest in groups.items()]
    return lines + ["\t%s\t%s" % (CODES[status], short) for status, short in page.failing or []]


def write(pages, directory_of, top=DIRECTORY):
    """Writes {page: Page} as the files of `top`, and removes the files no page is in any more. directory_of(page) is the
    scope directory the page is counted under."""
    files = collections.defaultdict(list)
    for page in sorted(pages):
        files[directory_of(page)].append(page)
    shutil.rmtree(top, ignore_errors=True)
    for directory, names in files.items():
        path = os.path.join(top, directory + ".tsv")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("# Expected results of the script tests in %s/ (scripts/verify/wpt_script_baseline.py has the format).\n" % directory)
            for name in names:
                f.write("\n".join(page_lines(name[len(directory) + 1:], pages[name])) + "\n")


def read(top=DIRECTORY):
    """{page: Page} from the files. A file that contradicts itself is an error."""
    pages = {}

    def finish(where, name, passed, total, keys, failing):
        page = Page(passed, total, collections.Counter(keys), failing if passed else None)
        if name in pages:
            sys.exit("%s: %s is listed twice" % (where, name))
        if len(keys) != (passed or total) or len(failing) != (total - passed if passed else 0):
            sys.exit("%s: the lines of %s do not add up to %d/%d" % (where, name, passed, total))
        pages[name] = page

    for folder, _, names in sorted(os.walk(top)):
        for file in sorted(n for n in names if n.endswith(".tsv")):
            path = os.path.join(folder, file)
            directory = os.path.relpath(path, top)[:-len(".tsv")].replace(os.sep, "/")
            current = None
            with open(path, encoding="utf-8", newline="\n") as f:
                for line in f:
                    if line.startswith("#"):
                        continue
                    fields = line.rstrip("\n").split("\t")
                    if fields[0]:
                        if current:
                            finish(path, *current)
                        passed, total = map(int, fields[1].split("/"))
                        current = ["%s/%s" % (directory, fields[0]), passed, total, re.findall("....", fields[2]), []]
                    elif fields[1] == "+":
                        current[3].extend(fields[2][0] + rest for rest in re.findall("...", fields[2][1:]))
                    else:
                        current[4].append((STATUSES[fields[1]], fields[2]))
            if current:
                finish(path, *current)
    return pages


def totals(pages):
    return sum(p.passed for p in pages.values()), sum(p.total for p in pages.values())


def take(counter, key):
    """Takes one `key` out of the counter; whether there was one."""
    if counter[key] <= 0:
        return False
    counter[key] -= 1
    return True


def compare(results, baseline):
    """Lines describing how a run's {id: status} differs from the baseline {page: Page}, and whether the run is worse: a case
    that passed does not, or a case or page of the baseline is gone."""
    pages = by_page(results)
    regressions, missing, gained, new = [], [], [], 0
    for page, expected in sorted(baseline.items()):
        if page not in pages:
            missing.append((expected.total, "the whole page %s (%d of its %d cases passed)" % (page, expected.passed, expected.total)))
            continue
        keys, failing = collections.Counter(expected.keys), collections.Counter(short for _, short in expected.failing or [])
        for name, status in pages[page].items():
            test = "%s | %s" % (page, name) if name else page
            if take(failing, short_name(name)):
                known, passed = True, False
            else:
                known = take(keys, key_of(name))
                passed = known and expected.passed > 0
            new += not known
            if passed and status != "PASS":
                regressions.append("%s: %s" % (test, status))
            elif status == "PASS" and not passed:
                gained.append(test)
        gone = sum(keys.values())
        if gone:
            missing.append((gone, "%d cases of %s that %s" % (gone, page, "passed" if expected.passed else "did not pass")))
        missing += [(1, "%s | %s" % (page, short)) for short in sorted(failing.elements())]
    for page in sorted(set(pages) - set(baseline)):
        new += len(pages[page])
        gained += ["%s | %s" % (page, n) for n, s in pages[page].items() if s == "PASS"]
    passed, total = totals(baseline)
    lines = ["baseline: %d tests, %d passing" % (total, passed),
             "regressions (listed as PASS, did not pass): %d" % len(regressions)]
    lines += ["  REGRESSION " + r for r in regressions]
    lines.append("missing from this run: %d" % sum(n for n, _ in missing))
    lines += ["  MISSING " + text for _, text in missing[:200]]
    lines.append("new passes (not PASS in the baseline): %d" % len(gained))
    lines += ["  GAINED " + test for test in gained[:200]]
    lines.append("tests not in the baseline: %d" % new)
    return lines, bool(regressions or missing)


def write_causes(causes, path=CAUSES):
    """causes: [(cause, tests, pages)] (scripts/verify/wpt-bun/run.py, count_causes)."""
    with open(path, "w", encoding="utf-8") as f:
        f.write("# Why script tests do not pass, by their messages (scripts/verify/wpt-bun/run.py): cause, tests, pages\n")
        f.writelines("%s\t%d\t%d\n" % row for row in causes)


def read_causes(path=CAUSES):
    with open(path, encoding="utf-8") as f:
        rows = [line.rstrip("\n").split("\t") for line in f if line.strip() and not line.startswith("#")]
    return [(cause, int(tests), int(pages)) for cause, tests, pages in rows]


def scope_directory_of():
    """The function that gives a page's directory in tests/wpt/scope.tsv."""
    import importlib.util
    spec = importlib.util.spec_from_file_location("wpt_scope", os.path.join(ROOT, "scripts", "verify", "wpt-scope.py"))
    scope = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(scope)
    entries = {e["path"]: e for e in scope.read_scope()}
    return lambda page: scope.entry_for(entries, page)["path"]


def taken(expected, results, names):
    """The expected pages with the named ones as in the results; a page that is in neither is a mistake."""
    found = from_results({t: s for t, s in results.items() if t.split(" | ", 1)[0] in names})
    unknown = sorted(names - set(found) - set(expected))
    if unknown:
        sys.exit("neither expected nor in the results: %s" % ", ".join(unknown))
    return dict({page: p for page, p in expected.items() if page not in names}, **found)


def update(results, directory_of, top=DIRECTORY):
    """Makes the results the expected ones, unless a listed test got worse: (what changed, whether one did)."""
    lines, worse = compare(results, read(top))
    if not worse:
        write(from_results(results), directory_of, top)
    return lines, worse


def results_of(run):
    """{test: status} of a run of every page, from its wpt/ directory."""
    with open(os.path.join(run, "bun-results.tsv"), encoding="utf-8", newline="\n") as f:
        return dict(line.rstrip("\n").rsplit("\t", 1) for line in f)


def selftest():
    import tempfile
    long = "CSS Animations: property <font-palette> from [light] to [dark] at (%s) should be [light]"
    results = {"css/a/one.html | %s" % n: s for n, s in {
        "passes": "PASS", "passes too": "PASS", "fails": "FAIL", "odd\x01 \u2028name": "NOTRUN", long % 0.3: "FAIL", long % 0.6: "PASS"}.items()}
    results["css/a/one.html"] = "TIMEOUT"
    results.update({"css/a/b/none.html | n%d" % i: "FAIL" for i in range(3)})
    results.update({"dom/many.html | case %d" % i: "PASS" if i % 5 else "FAIL" for i in range(1000)})
    directory_of = lambda page: "dom" if page.startswith("dom/") else "css/a"  # noqa: E731
    with tempfile.TemporaryDirectory() as top:
        write(from_results(results), directory_of, top)
        baseline = read(top)

        def text_of():
            return {os.path.relpath(os.path.join(d, n), top): open(os.path.join(d, n), encoding="utf-8").read()
                    for d, _, names in os.walk(top) for n in names}
        texts = text_of()
        assert baseline == from_results(results) and sorted(texts) == ["css/a.tsv", "dom.tsv"], texts
        # The order the results came in does not matter, and one lost pass changes few lines.
        write(from_results(dict(reversed(list(results.items())))), directory_of, top)
        assert text_of() == texts
        write(from_results(dict(results, **{"dom/many.html | case 1": "FAIL"})), directory_of, top)
        changed = set(text_of()["dom.tsv"].split("\n")) ^ set(texts["dom.tsv"].split("\n"))
        assert len(changed) == 5, changed   # the page's count and one line of keys, before and after; the new failing case
        assert "\nb/none.html\t0/3\t" in texts["css/a.tsv"] and "n0" not in texts["css/a.tsv"]
        with open(os.path.join(top, "dom.tsv"), "a") as f:
            f.write("\tF\tone too many\n")
        try:
            read(top)
        except SystemExit as error:
            assert "do not add up" in str(error)
        else:
            raise AssertionError("a file that does not add up is read")
    assert totals(baseline) == (803, 1010)
    # --update takes what is better, and nothing at all when a test got worse too.
    with tempfile.TemporaryDirectory() as top:
        write(baseline, directory_of, top)
        better = dict(results, **{"css/a/one.html | fails": "PASS", "css/a/new.html | n": "FAIL"})
        assert update(dict(better, **{"css/a/one.html | passes": "FAIL"}), directory_of, top)[1] and read(top) == baseline
        assert not update(better, directory_of, top)[1] and read(top) == from_results(better)

    def differs(change=None, drop=()):
        now = {t: s for t, s in results.items() if t not in drop}
        now.update(change or {})
        lines, worse = compare(now, baseline)
        return worse, [line.strip() for line in lines if line.startswith("  ")]
    assert differs() == (False, [])
    # A lost pass, by name, in a small page, in a large one, and with a long name.
    for test in ("css/a/one.html | passes", "dom/many.html | case 7", "css/a/one.html | " + long % 0.6):
        assert differs({test: "FAIL"}) == (True, ["REGRESSION %s: FAIL" % test]), test
    # A case that is gone: one that passed, one that did not, one of a page where nothing passes. A new case does not hide it.
    for extra in ({}, {"css/a/one.html | new": "PASS", "css/a/b/none.html | new": "FAIL"}):
        for test, said in (("css/a/one.html | passes", "1 cases of css/a/one.html that passed"),
                           ("css/a/one.html | fails", "css/a/one.html | fails"),
                           ("css/a/one.html | " + long % 0.3, "css/a/one.html | " + short_name(long % 0.3)),
                           ("css/a/b/none.html | n1", "1 cases of css/a/b/none.html that did not pass")):
            worse, said_lines = differs(extra, [test])
            assert worse and "MISSING " + said in said_lines, (test, said_lines)
    # A page that vanished, whether or not something in it passed.
    for page, said in (("css/a/one.html", "3 of its 7"), ("css/a/b/none.html", "0 of its 3")):
        worse, said_lines = differs(drop=[t for t in results if t.split(" | ")[0] == page])
        assert worse and said_lines == ["MISSING the whole page %s (%s cases passed)" % (page, said)], said_lines
    # What is better or only different is not worse: a new pass, a new case, another way to fail.
    assert differs({"css/a/one.html | fails": "PASS"}) == (False, ["GAINED css/a/one.html | fails"])
    assert differs({"css/a/b/none.html | n0": "PASS"}) == (False, ["GAINED css/a/b/none.html | n0"])
    assert differs({"css/a/one.html | new": "FAIL", "css/a/one.html | fails": "TIMEOUT"}) == (False, [])
    # --take changes the named pages only, and removes one that has no results.
    now = {t: "FAIL" for t in results if not t.startswith("css/a/b/")}
    after = taken(baseline, now, {"css/a/one.html", "css/a/b/none.html"})
    assert sorted(after) == ["css/a/one.html", "dom/many.html"] and after["css/a/one.html"].passed == 0
    assert after["dom/many.html"] == baseline["dom/many.html"]
    print("wpt_script_baseline.py: selftest passed")
    return 0


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    if sys.argv[1:] == ["--totals"]:
        pages = read()
        print("%d of %d cases pass, in %d pages" % (totals(pages) + (len(pages),)))
        return 0
    if sys.argv[1:2] == ["--update"] and len(sys.argv) == 3:
        lines, worse = update(results_of(sys.argv[2]), scope_directory_of())
        print("\n".join(lines))
        if worse:
            print("expected results NOT updated: this run has regressions")
            return 1
        write_causes(read_causes(os.path.join(sys.argv[2], "bun-causes.tsv")))
        print("wrote %s" % os.path.relpath(DIRECTORY, ROOT))
        return 0
    if sys.argv[1:2] == ["--take"] and len(sys.argv) > 3:
        run, names = sys.argv[2], set(sys.argv[3:])
        write(taken(read(), results_of(run), names), scope_directory_of())
        write_causes(read_causes(os.path.join(run, "bun-causes.tsv")))
        return 0
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main())
