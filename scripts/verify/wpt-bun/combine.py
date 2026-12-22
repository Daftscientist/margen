#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Puts the parts of a sharded run of the script tests together (.github/workflows/engine.yml, script-results).

Each part ran every N-th page and replayed its traces (job.sh with SHARD=I/N). This checks that the parts are the whole:
every one of the N is there, every step of each passed, together they ran every selected page once, and every enrolled
page was replayed in every language. Then it writes the files one run of everything writes, compares the results with
tests/wpt/baseline.tsv again as a whole, and prints the totals.

Usage: combine.py --out DIR PART...      (PART: the output directory of job.sh of one part)
       combine.py --selftest
Exit status 1 when a part is missing or failed, a test of the baseline did not pass, or a language differs from Bun.
"""
import argparse
import collections
import json
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import replay  # noqa: E402
import run  # noqa: E402
import wpt  # noqa: E402

STEPS = ["fetch", "bun", "replay"]


def lines(path):
    with open(path, encoding="utf-8") as f:
        return [line.rstrip("\n") for line in f if line.strip() and not line.startswith("#")]


def check_parts(parts):
    """What is wrong with the set of parts: [(directory, bun-shard.json)] -> problems."""
    problems = []
    counts = {shard["of"] for _, shard in parts}
    selected = {shard["selected"] for _, shard in parts}
    if len(counts) != 1 or len(selected) != 1:
        return ["the parts are not of one run: N is %s, selected pages %s" % (sorted(counts), sorted(selected))]
    present = sorted(shard["shard"] for _, shard in parts)
    if present != list(range(1, counts.pop() + 1)):
        problems.append("the parts are %s of %d" % (present, parts[0][1]["of"]))
    if sum(shard["pages"] for _, shard in parts) != selected.pop():
        problems.append("the parts do not add up to the %d selected pages" % parts[0][1]["selected"])
    return problems


def combine(directories, out, baseline):
    """Writes the combined files; returns the problems."""
    parts, problems = [], []
    for directory in directories:
        # summary.txt: one `step=OK 12s` per step.
        summary = os.path.join(directory, "summary.txt")
        steps = dict(line.split("=", 1) for line in lines(summary)) if os.path.exists(summary) else {}
        problems += ["%s: the step %s %s" % (directory, step, "failed" if step in steps else "did not run")
                     for step in STEPS if not steps.get(step, "").startswith("OK")]
        needed = ["wpt/bun-shard.json", "wpt/bun-pages.jsonl", "replay/replay.tsv", "replay/not-in-api.tsv", "replay/mismatches.txt"]
        missing = [n for n in needed if not os.path.exists(os.path.join(directory, n))]
        if missing:
            problems.append("%s: no %s" % (directory, ", ".join(missing)))
            continue
        with open(os.path.join(directory, "wpt", "bun-shard.json")) as f:
            parts.append((directory, json.load(f)))
    if not parts:
        return problems + ["no part has results"]
    problems += check_parts(parts)

    os.makedirs(os.path.join(out, "wpt"), exist_ok=True)
    os.makedirs(os.path.join(out, "replay"), exist_ok=True)
    pages, rows, differences = [], [], []
    lacking, stopped = collections.defaultdict(collections.Counter), collections.defaultdict(collections.Counter)
    for directory, shard in parts:
        with open(os.path.join(directory, "wpt", "bun-pages.jsonl"), encoding="utf-8") as f:
            mine = [json.loads(line) for line in f]
        if len(mine) != shard["pages"]:
            problems.append("%s: results of %d pages, not %d" % (directory, len(mine), shard["pages"]))
        pages += mine
        for line in lines(os.path.join(directory, "replay", "replay.tsv")):
            fields = line.split("\t")
            rows.append(fields[:2] + [int(x) for x in fields[2:]])
        for line in lines(os.path.join(directory, "replay", "not-in-api.tsv")):
            language, function, steps, tests = line.split("\t")
            lacking[language][function] += int(steps)
            stopped[language][function] += int(tests)
        with open(os.path.join(directory, "replay", "mismatches.txt"), encoding="utf-8") as f:
            differences += f.read().splitlines()
    if len({p["page"] for p in pages}) != len(pages):
        problems.append("a page is in more than one part")

    results, _ = run.write_results(pages, os.path.join(out, "wpt"), "in %d parts" % len(parts))
    with open(os.path.join(out, "wpt", "bun-summary.txt")) as f:
        print(f.read(), end="")
    # As scripts/verify/wpt.py --bun only: the baseline's rows of the pages that ran.
    ran, file_of = {p["page"] for p in pages}, wpt._scope().test_file_of
    compared, failed = wpt.compare({t: ("", s) for t, s in results.items()},
                                   {t: s for t, s in baseline.items() if file_of(t) in ran})
    with open(os.path.join(out, "wpt", "compare.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(compared) + "\n")
    print("\n".join(compared[:60]))
    if failed:
        problems.append("the results are below tests/wpt/baseline.tsv")

    enrolled = {p["page"] for p in pages if run.is_enrolled(p)}
    for language in replay.LANGUAGES:
        replayed = [r[0] for r in rows if r[1] == language]
        if sorted(replayed) != sorted(enrolled):
            problems.append("%s: %d replays of the %d enrolled pages" % (language, len(replayed), len(enrolled)))
    if replay.write_results(os.path.join(out, "replay"), rows, differences, lacking, stopped, replay.LANGUAGES):
        problems.append("a language differs from Bun")
    return problems


def selftest():
    """Two made-up parts, whole and then broken in turn."""
    import contextlib
    import io

    def part(root, index, page, status="PASS", mismatches=0, languages=replay.LANGUAGES):
        directory = os.path.join(root, str(index))
        os.makedirs(os.path.join(directory, "wpt"))
        os.makedirs(os.path.join(directory, "replay"))

        def put(name, text):
            with open(os.path.join(directory, name), "w") as f:
                f.write(text)
        put("summary.txt", "".join("%s=OK 1s\n" % s for s in STEPS))
        put("wpt/bun-shard.json", json.dumps({"shard": index, "of": 2, "pages": 1, "selected": 2}))
        put("wpt/bun-pages.jsonl", json.dumps({"page": page, "harness": "OK", "calls_engine": True,
                                               "tests": [{"name": "t", "status": status}]}) + "\n")
        counts = dict.fromkeys(replay.COLUMNS, 0)
        counts.update(engine_steps=3, translated=3, mismatches=mismatches)
        put("replay/replay.tsv", "# page\n" + "".join(
            "\t".join([page, lang] + [str(counts[c]) for c in replay.COLUMNS]) + "\n" for lang in languages))
        put("replay/not-in-api.tsv", "# language\npython\tf\t2\t1\n")
        put("replay/mismatches.txt", "")
        return directory

    baseline = {"dom/a.html | t": "PASS", "dom/b.html | t": "PASS", "dom/not-run.html | t": "PASS"}

    def problems_of(second={}, drop=False):   # noqa: B006  (never changed)
        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()):
            directories = [part(root, 1, "dom/a.html")] + ([] if drop else [part(root, 2, **dict({"page": "dom/b.html"}, **second))])
            problems = combine(directories, os.path.join(root, "out"), baseline)
            with open(os.path.join(root, "out", "replay", "summary.json")) as f:
                return problems, json.load(f)
    problems, summary = problems_of()
    assert not problems, problems
    assert summary["rust"]["translated"] == 6 and summary["rust"]["traces_complete"] == 2, summary
    assert problems_of(drop=True)[0], "a missing part is caught"
    assert problems_of({"status": "FAIL"})[0] == ["the results are below tests/wpt/baseline.tsv"]
    assert problems_of({"mismatches": 1})[0] == ["a language differs from Bun"]
    assert problems_of({"languages": ["python", "rust", "c"]})[0] == ["cpp: 1 replays of the 2 enrolled pages"]
    assert "a page is in more than one part" in problems_of({"page": "dom/a.html"})[0]
    print("combine.py: selftest passed")
    return 0


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True)
    ap.add_argument("parts", nargs="+")
    args = ap.parse_args()
    problems = combine(args.parts, args.out, wpt.read_baseline())
    for problem in problems:
        print("combine.py: " + problem)
    print("result: %s" % ("FAIL" if problems else "PASS"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
