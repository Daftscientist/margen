#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Runs the web-platform-tests testharness.js pages of the in-scope directories under Bun, on Margen's real engine.

Which pages: every testharness.js test file (WPT's rule, scripts/verify/wpt-scope.py) in a directory that
tests/wpt/scope.tsv marks "in", except the pages the rest of the subset already reads (scripts/verify/wpt_cases.py), so
that no test is enrolled twice, and pages that cannot run without WPT's server (`.sub.` files, which the server fills in;
page.js does it for the pages about loading).

How: gen.py writes the thunks and the API description from the C headers, the thunks are compiled and linked to
libmargen.so, and each page runs in its own Bun process (page.js), several at a time.

Each test of a page is one result, `<page> | <test name>`, with testharness.js's status (PASS, FAIL, TIMEOUT, NOTRUN,
PRECONDITION_FAILED). A page whose harness does not finish cleanly also gets a result of its own, `<page>`, with status
ERROR, TIMEOUT or CRASH, so that the failure is counted.

A page is enrolled when it tested Margen. That takes two things:
  - at least one of its tests came to a result, PASS or FAIL. A page that needs something Margen's window does not have
    before its first test, such as `customElements`, or that waits for an input device, has none;
  - its scripts called the engine (page.js, calls_engine). The tests of a page that never does were answered by
    JavaScript alone: they check a class of Bun's, or that a name exists. Nor does a page count whose subject is
    something Bun or page.js supplies in place of the engine (NOT_THE_ENGINE).
Any other page gives no result, so it counts neither as passing, nor as failing, nor as covered. The run lists those pages
with the reason in bun-not-run.tsv.

Why tests fail: every enrolled test that did not pass is sorted into one of CAUSES by its message, so that a run says
what stands between it and more passes (bun-causes.tsv). The groups are a guide, not a diagnosis of each test.

Used by scripts/verify/wpt.py (`--bun`); on its own:
  run.py --library target/release/libmargen.so --wpt third_party/wpt --out DIR [--traces DIR] [--pages FILE] [--workers N]
writes DIR/bun-results.tsv (id, status), DIR/bun-pages.jsonl (one line per page), DIR/bun-not-run.tsv,
DIR/bun-causes.tsv and DIR/bun-summary.txt.
  run.py --causes DIR/bun-pages.jsonl     print the causes of a run's failures again
  run.py --selftest     check how pages become results, on made-up pages
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts", "verify"))
sys.path.insert(0, HERE)

PAGE_TIMEOUT = 90.0   # seconds of real time for one page, the Bun process included
INCLUDES = ["crates/loader/include", "crates/internal/margen-abi/include", "crates/domtree/webapi", "crates/markdom/webapi", "crates/svgdom/webapi",
            "crates/cssstyle/webapi", "crates/boxlayout/webapi", "crates/animtimeline/webapi", "crates/margen/include"]


# Pages about something that is not Margen's in this set-up, by the start of their path, and why. The engine calls such a
# page makes are beside the point.
NOT_THE_ENGINE = [
    ("dom/abort/", "AbortController and AbortSignal are Bun's own here (page.js, KEEP_BUN)"),
    ("css/css-font-loading/", "document.fonts is a stand-in of page.js, with nothing to load"),
]

# Directories about the style sheets, fonts and images a page loads. Their windows have the load engine, answered from the
# checkout (page.js, --load), which the other pages' windows do not have. Their server-filled pages (`.sub.`) run too.
LOADING = ("content-security-policy/", "html/infrastructure/fetching-resources/", "html/semantics/document-metadata/the-link-element/",
           "html/semantics/document-metadata/the-style-element/", "html/semantics/embedded-content/the-img-element/")

# The pages of those directories whose windows still load nothing: each says that an image waits until it is scrolled into
# view, or never loads. A window is never scrolled, so with the load engine it loads such images at once (docs/STUBS.md).
WAITS_FOR_SCROLLING = tuple("html/semantics/embedded-content/the-img-element/" + name for name in (
    "move-element-and-scroll.html", "remove-element-and-scroll.html", "not-rendered-below-viewport-image-loading-lazy.html",
    "not-rendered-image-loading-lazy.html", "image-loading-lazy-relevant-mutations.html"))

# Why an enrolled test did not pass: the first cause whose pattern is found in "<test name> \n <message>".
ANIMATIONS = "An animation or a transition gives another answer than the test expects"
CAUSES = [
    (ANIMATIONS,
     r"^(CSS (Animations|Transitions)|Web Animations|Compositing (CSS|Web) Animations)\b|Web Animations should be supported"
     r"|KeyframeEffect|\.animate\b|getAnimations|(Document|Scroll|View)Timeline|pauseAnimations"),
    ("The Layout engine cannot answer: a box it does not build yet, or a question about scrolling or points",
     r"the Layout engine|getBoundingClientRect|getClientRects|(offset|client|scroll)(Left|Top|Width|Height)\b|scroll(To|By|IntoView)\b"
     r"|data-(expected|offset|total)-|(elements?|caretPosition)FromPoint|getBBox|get(ComputedText|Total)Length"),
    ("An interface or member is not in the C interface yet",
     r"Can't find variable|\b\w+ is not defined\b|is not a function|is not a constructor|Illegal constructor"
     r"|undefined is not an object|is not an Object|got( disallowed value)? \(?undefined\b|expected \"function\" but got \"undefined\""),
    ("Needs a document in a frame or another window",
     r"fully active|contentDocument|contentWindow|Failed to create new rendered document"),
    ("Needs simulated keys and mouse, or WPT's own server", r"testdriver|\{\{(host|ports|domains)\b|fetch\(\) URL is invalid"),
    ("Switched off by a setting of the engine", r"disabled by a runtime setting"),
]
UNFINISHED = "Timed out, or never started because an earlier test did not end"
OTHER = "The engine gave another answer than the test expects"
HARNESS = "The page itself ended with an error or ran out of time"


def parse_shard(text):
    """(I, N) of "I/N", the I-th of N parts, counted from 1."""
    match = re.fullmatch(r"(\d+)/(\d+)", text)
    if not match or not 1 <= int(match.group(1)) <= int(match.group(2)):
        sys.exit("a shard is I/N with 1 <= I <= N, not %r" % text)
    return int(match.group(1)), int(match.group(2))


def shard_of(pages, index, count):
    """The index-th of count parts: every count-th page, so that a directory of slow pages is spread over the parts."""
    return pages[index - 1::count]


def _scope_module():
    import importlib.util
    spec = importlib.util.spec_from_file_location("wpt_scope", os.path.join(ROOT, "scripts", "verify", "wpt-scope.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def is_testharness(relpath, text):
    return relpath.endswith((".any.js", ".window.js")) or (
        relpath.endswith((".html", ".htm", ".xhtml", ".xht", ".svg")) and re.search(r"testharness\.js", text, re.I)
        and not re.search(r"<link\b[^>]*\brel\s*=\s*[\"']?(?:match|mismatch)\b", text, re.I))


def policy_in_headers(file):
    """Whether WPT's server sends the page with a Content-Security-Policy header. A window takes a page's text only, so it
    would test the page without its policy."""
    beside = [file + ending for ending in (".headers", ".sub.headers") if os.path.exists(file + ending)]
    return any(re.search(r"^content-security-policy(-report-only)?:", open(name, encoding="utf-8").read(), re.I | re.M) for name in beside)


def select_pages(wpt, already_read):
    """The testharness.js pages of the "in" directories, sorted, minus `already_read` and the server-filled ones."""
    scope = _scope_module()
    entries = scope.read_scope()
    by_path = {e["path"]: e for e in entries}
    pages = []
    for entry in entries:
        if entry["status"] != "in":
            continue
        top = os.path.join(wpt, entry["path"])
        if not os.path.isdir(top):
            continue
        for directory, subdirs, files in os.walk(top):
            rel_dir = os.path.relpath(directory, wpt).replace(os.sep, "/")
            subdirs[:] = sorted(d for d in subdirs if d != ".git" and "%s/%s" % (rel_dir, d) not in by_path)
            for name in sorted(files):
                relpath = "%s/%s" % (rel_dir, name)
                if relpath in already_read or (".sub." in name and not relpath.startswith(LOADING)) or not name.endswith((".html", ".htm", ".xhtml", ".xht", ".svg", ".js")):
                    continue
                with open(os.path.join(directory, name), encoding="utf-8", errors="replace") as f:
                    text = f.read()
                if relpath.startswith(LOADING) and policy_in_headers(os.path.join(directory, name)):
                    continue
                if scope.is_test(relpath, text) and is_testharness(relpath, text):
                    pages.append(relpath)
    return sorted(pages)


def build(library, out):
    """Generates and compiles the thunks; returns (thunks library, api.json)."""
    gen_dir = os.path.join(out, "gen")
    subprocess.run([sys.executable, os.path.join(HERE, "gen.py"), gen_dir], check=True, cwd=ROOT)
    lib_dir = os.path.dirname(os.path.abspath(library))
    thunks = os.path.join(gen_dir, "libwptthunks.so")
    cc = os.environ.get("CC") or shutil.which("clang-20") or shutil.which("clang") or "cc"
    cmd = [cc, "-std=c11", "-O1", "-shared", "-fPIC", "-o", thunks, os.path.join(gen_dir, "thunks.c")]
    cmd += ["-I" + os.path.join(ROOT, i) for i in INCLUDES]
    cmd += [os.path.abspath(library), "-Wl,-rpath," + lib_dir]
    subprocess.run(cmd, check=True)
    return thunks, os.path.join(gen_dir, "api.json")


def trace_name(page):
    return page.replace("/", "__") + ".jsonl"


# Pages whose script never ends. They are not run: such a script makes objects until the machine has no memory left, and the
# pages that run beside it are stopped with it.
ENDLESS = {
    "dom/events/Event-timestamp-safe-resolution.html": "not run: it loops until event.timeStamp changes, which is always 0 in a Window",
}


def loads_files(page):
    """Whether the page's window has the load engine (LOADING)."""
    return page.startswith(LOADING) and page not in WAITS_FOR_SCROLLING


def run_page(page, thunks, api, wpt, traces, bun, out):
    """The result of one page. With `traces`, its calls are left there for the replay in the other languages."""
    if page in ENDLESS:
        return {"page": page, "harness": "TIMEOUT", "message": ENDLESS[page], "tests": []}
    trace = traces and os.path.join(traces, trace_name(page))
    if not loads_files(page):
        return run_once(page, thunks, api, wpt, bun, out, trace=trace)
    # A replay has no files to give to its window. So the calls of a page that loads are traced in a run of its own, which
    # loads nothing, as its replay does; that run's results are of no interest.
    if trace:
        run_once(page, thunks, api, wpt, bun, out, trace=trace)
    return run_once(page, thunks, api, wpt, bun, out, load=True)


def run_once(page, thunks, api, wpt, bun, out, load=False, trace=None):
    result_file = os.path.join(out, "pages", page.replace("/", "__") + ".json")
    os.makedirs(os.path.dirname(result_file), exist_ok=True)
    cmd = [bun, os.path.join(HERE, "page.js"), "--thunks", thunks, "--api", api, "--wpt", wpt, "--page", page,
           "--timeout-ms", str(int(PAGE_TIMEOUT * 1000 * 0.8)), "--result", result_file]
    if load:
        cmd += ["--load"]
    if trace:
        cmd += ["--trace", trace]
    env = dict(os.environ, LC_ALL="C.UTF-8", GSETTINGS_BACKEND="memory")
    try:
        proc = subprocess.run(cmd, capture_output=True, timeout=PAGE_TIMEOUT, env=env)
    except subprocess.TimeoutExpired:
        return {"page": page, "harness": "TIMEOUT", "message": "killed after %d s" % PAGE_TIMEOUT, "tests": []}
    if not os.path.exists(result_file):
        tail = proc.stderr.decode("utf-8", "replace")[-400:]
        return {"page": page, "harness": "CRASH", "message": "exit %s: %s" % (proc.returncode, tail), "tests": []}
    try:
        with open(result_file, encoding="utf-8") as f:
            result = json.load(f)
    except ValueError as e:
        return {"page": page, "harness": "CRASH", "message": "unreadable result: %s" % e, "tests": []}
    finally:
        os.remove(result_file)
    if proc.returncode:
        result["exit"] = proc.returncode   # the results were already written; kept to be looked into
    result["stderr"] = proc.stderr.decode("utf-8", "replace")[-2000:]
    return result


def clean_name(name):
    """A test name as one line of a TSV file: tabs and line breaks become spaces."""
    return re.sub(r"[\t\r\n]+", " ", name or "").strip() or "(unnamed)"


def came_to_a_result(result):
    return any(test["status"] in ("PASS", "FAIL") for test in result.get("tests", []))


def not_the_engine(page):
    """Why the page's subject is not Margen's (NOT_THE_ENGINE), or None."""
    return next((why for prefix, why in NOT_THE_ENGINE if page.startswith(prefix)), None)


def is_enrolled(result):
    """Whether the page tested Margen (see the module comment)."""
    return came_to_a_result(result) and bool(result.get("calls_engine")) and not not_the_engine(result["page"])


def reason_not_enrolled(result):
    """Why a page is not enrolled: what it tests is not Margen's, or why it did not run, which is its first uncaught
    error, else the harness's message or status."""
    if not_the_engine(result["page"]):
        return "not the engine: " + not_the_engine(result["page"])
    if came_to_a_result(result):
        passed = sum(test["status"] == "PASS" for test in result["tests"])
        return "not the engine: its scripts never called it (%d of its %d tests passed)" % (passed, len(result["tests"]))
    text = (result.get("errors") or [None])[0] or result.get("message") or result.get("harness") or ""
    return clean_name(text.split("\n", 1)[0])[:200]


def rows_of(result):
    """{id: status} for one page's result (see the module comment)."""
    if not is_enrolled(result):
        return {}
    page = result["page"]
    rows = collections.OrderedDict()
    for test in result.get("tests", []):
        base = "%s | %s" % (page, clean_name(test["name"]))
        key, n = base, 1
        while key in rows:
            n += 1
            key = "%s (%d)" % (base, n)
        rows[key] = test["status"]
    if result.get("harness") not in ("OK", None):
        harness = result["harness"]
        rows[page] = harness if harness in ("ERROR", "TIMEOUT", "CRASH") else "ERROR"
    return rows


def cause_of(test):
    """The cause (see CAUSES) of a test that did not pass."""
    if test["status"] in ("TIMEOUT", "NOTRUN"):
        return UNFINISHED
    text = "%s\n%s" % (test["name"], test.get("message") or "")
    return next((cause for cause, pattern in CAUSES if re.search(pattern, text)), OTHER)


def count_causes(results):
    """[(cause, tests, pages)] for the rows (rows_of) of the enrolled pages that did not pass, most first."""
    tests, pages = collections.Counter(), collections.defaultdict(set)
    for result in results:
        if is_enrolled(result):
            for test in result["tests"]:
                if test["status"] != "PASS":
                    cause = cause_of(test)
                    tests[cause] += 1
                    pages[cause].add(result["page"])
            if len(rows_of(result)) > len(result["tests"]):
                tests[HARNESS] += 1   # the page's own row (rows_of)
                pages[HARNESS].add(result["page"])
    return [(cause, n, len(pages[cause])) for cause, n in tests.most_common()]


def run_all(pages, library, wpt, out, traces=None, workers=None, bun=None):
    """Runs the pages; returns ({id: status}, [page results])."""
    bun = bun or shutil.which("bun") or os.path.expanduser("~/.bun/bin/bun")
    os.makedirs(out, exist_ok=True)
    if traces:
        # Only this run's traces: the replay takes every trace it finds here.
        os.makedirs(traces, exist_ok=True)
        for name in os.listdir(traces):
            if name.endswith(".jsonl"):
                os.remove(os.path.join(traces, name))
    thunks, api = build(library, out)
    workers = workers or max(1, os.cpu_count() or 2)
    results = []
    start = time.time()
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        futures = {pool.submit(run_page, p, thunks, api, wpt, traces, bun, out): p for p in pages}
        for i, future in enumerate(concurrent.futures.as_completed(futures), 1):
            results.append(future.result())
            if i % 500 == 0:
                print("  bun: %d of %d pages (%.0f s)" % (i, len(pages), time.time() - start), flush=True)
    for result in results:
        if traces and not is_enrolled(result) and os.path.exists(os.path.join(traces, trace_name(result["page"]))):
            os.remove(os.path.join(traces, trace_name(result["page"])))   # only enrolled tests are replayed
    return write_results(results, out, "%.0f s with %d workers" % (time.time() - start, workers))


def write_results(results, out, took):
    """Writes the result files of the pages' results (see the module comment); returns ({id: status}, [page results])."""
    results = sorted(results, key=lambda r: r["page"])
    rows = collections.OrderedDict()
    not_run = []
    for result in results:
        rows.update(rows_of(result))
        if not is_enrolled(result):
            not_run.append(result)
    with open(os.path.join(out, "bun-not-run.tsv"), "w", encoding="utf-8") as f:
        f.write("# page\tharness status\treason\n")
        for result in not_run:
            f.write("%s\t%s\t%s\n" % (result["page"], result.get("harness"), reason_not_enrolled(result)))
    with open(os.path.join(out, "bun-pages.jsonl"), "w", encoding="utf-8") as f:
        for result in results:
            f.write(json.dumps(result, ensure_ascii=False) + "\n")
    with open(os.path.join(out, "bun-results.tsv"), "w", encoding="utf-8") as f:
        for test in sorted(rows):
            f.write("%s\t%s\n" % (test, rows[test]))
    causes = count_causes(results)
    with open(os.path.join(out, "bun-causes.tsv"), "w", encoding="utf-8") as f:
        f.write("# why enrolled tests did not pass\ttests\tpages\n")
        f.writelines("%s\t%d\t%d\n" % row for row in causes)
    harness = collections.Counter(r.get("harness") for r in results)
    statuses = collections.Counter(rows.values())
    with open(os.path.join(out, "bun-summary.txt"), "w") as f:
        f.write("pages: %d (%s)\n" % (len(results), ", ".join("%s %d" % kv for kv in sorted(harness.items()))))
        f.write("tests: %d (%s)\n" % (len(rows), ", ".join("%s %d" % kv for kv in sorted(statuses.items()))))
        ran = sum(came_to_a_result(r) for r in not_run)
        f.write("pages enrolled: %d; not enrolled: %d where no test came to a result, %d that did not test the engine\n" % (
            len(results) - len(not_run), len(not_run) - ran, ran))
        f.writelines("not passing: %6d tests in %4d pages: %s\n" % (n, in_pages, cause) for cause, n, in_pages in causes)
        f.write("time: %s\n" % took)
    return rows, results


def selftest():
    """How pages become results, on made-up pages."""
    test = lambda name, status: {"name": name, "status": status}
    page = {"page": "a.html", "harness": "OK", "calls_engine": True, "tests": [test("one", "PASS"), test("one", "FAIL"), test("t\two", "NOTRUN")]}
    assert rows_of(page) == {"a.html | one": "PASS", "a.html | one (2)": "FAIL", "a.html | t wo": "NOTRUN"}, rows_of(page)
    assert rows_of(dict(page, harness="TIMEOUT"))["a.html"] == "TIMEOUT"
    # A page none of whose tests came to a result is not enrolled, whatever its harness says.
    for tests in ([], [test("one", "TIMEOUT"), test("two", "NOTRUN")]):
        idle = {"page": "b.html", "harness": "ERROR", "tests": tests, "calls_engine": True, "errors": ["ReferenceError: x\n at b.html:1"]}
        assert rows_of(idle) == {} and reason_not_enrolled(idle) == "ReferenceError: x"
    # Nor is one whose scripts never called the engine, or whose subject is Bun's.
    assert rows_of(dict(page, calls_engine=False)) == {}
    assert reason_not_enrolled(dict(page, calls_engine=False)) == "not the engine: its scripts never called it (1 of its 3 tests passed)"
    assert rows_of(dict(page, page="dom/abort/a.html")) == {} and "Bun's own" in reason_not_enrolled(dict(page, page="dom/abort/a.html"))
    # Every test of an enrolled page that did not pass has one cause.
    failing = lambda name, message, status="FAIL": dict(test(name, status), message=message)  # noqa: E731
    page = {"page": "c.html", "calls_engine": True, "tests": [
        test("fine", "PASS"), failing("a", "Can't find variable: DOMParser"), failing("b", "x.getBoundingClientRect is not a function"),
        failing("CSS Transitions: property <top>", "assert_equals: expected 1 but got 2"), failing("c", None, "NOTRUN"),
        failing("d", 'assert_equals: expected "1" but got "2"'), failing("e", "Error: action_sequence() is not implemented by testdriver-vendor.js"),
        failing("f", "ReferenceError: DOMParser is not defined")]}
    assert {c: n for c, n, _ in count_causes([page, dict(page, page="d.html", tests=[test("z", "NOTRUN")])])} == {
        CAUSES[2][0]: 2, CAUSES[1][0]: 1, CAUSES[0][0]: 1, CAUSES[4][0]: 1, UNFINISHED: 1, OTHER: 1}
    # So the causes add up to the rows that did not pass, a page's own row included.
    late = dict(page, harness="TIMEOUT")
    assert sum(n for _, n, _ in count_causes([late])) == sum(s != "PASS" for s in rows_of(late).values()) == 8
    # Pages about loading get files, but for those that wait for scrolling.
    assert loads_files("html/semantics/embedded-content/the-img-element/a.html") and not loads_files("dom/a.html")
    assert WAITS_FOR_SCROLLING[0].startswith(LOADING) and not loads_files(WAITS_FOR_SCROLLING[0])
    # The parts of a sharded run are all the pages, each once.
    pages = ["%d.html" % i for i in range(11)]
    assert sorted(p for i in range(1, 5) for p in shard_of(pages, i, 4)) == sorted(pages) and parse_shard("2/4") == (2, 4)
    print("run.py: selftest passed")
    return 0


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    if sys.argv[1:2] == ["--causes"] and len(sys.argv) == 3:
        with open(sys.argv[2], encoding="utf-8") as f:
            for cause, tests, pages in count_causes(json.loads(line) for line in f):
                print("%7d tests in %5d pages: %s" % (tests, pages, cause))
        return 0
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--library", required=True, help="libmargen.so")
    ap.add_argument("--wpt", default=os.path.join(ROOT, "third_party", "wpt"))
    ap.add_argument("--out", required=True)
    ap.add_argument("--traces", help="write one trace per page here")
    ap.add_argument("--pages", help="a file of pages to run (one per line) instead of the selection")
    ap.add_argument("--workers", type=int)
    ap.add_argument("--list", action="store_true", help="print the selected pages and exit")
    args = ap.parse_args()
    if args.pages:
        with open(args.pages) as f:
            pages = [line.strip() for line in f if line.strip() and not line.startswith("#")]
    else:
        import wpt  # noqa: E402  (scripts/verify/wpt.py: the pages the rest of the subset reads)
        pages = select_pages(args.wpt, wpt.pages_read_without_bun(args.wpt))
    if args.list:
        print("\n".join(pages))
        return 0
    rows, _ = run_all(pages, args.library, args.wpt, args.out, args.traces, args.workers)
    with open(os.path.join(args.out, "bun-summary.txt")) as f:
        print(f.read(), end="")
    return 0


if __name__ == "__main__":
    sys.exit(main())
