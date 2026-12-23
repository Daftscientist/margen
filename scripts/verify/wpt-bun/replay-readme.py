#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""The table of the binding replay (docs/TESTING.md, "One test suite, five languages") in README.md and
docs/TESTING.md: one row per language, written from tests/wpt/replay-summary.json, the totals of the last replay that was
recorded.

  replay-readme.py --record SUMMARY [--commit SHA]   copy a replay's summary.json (scripts/verify/wpt-bun/replay.py)
                                                     into tests/wpt/replay-summary.json, with the date and commit
  replay-readme.py --write            rewrite the tables from tests/wpt/replay-summary.json
  replay-readme.py --check-committed  exit 1 if a table is not the one the committed summary gives, the summary does not
                                      add up, or it has a mismatch (needs no engine and no checkout of WPT)
  replay-readme.py --markdown [SUMMARY]   print the table (for a CI job's summary)
  replay-readme.py --selftest

The tables stand between the lines <!-- replay-results:begin --> and <!-- replay-results:end --> of the two files.
"""
import datetime
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
DOCUMENTS = ["README.md", os.path.join("docs", "TESTING.md")]
SUMMARY = os.path.join(ROOT, "tests", "wpt", "replay-summary.json")
BEGIN, END = "<!-- replay-results:begin -->", "<!-- replay-results:end -->"
LANGUAGES = [("python", "Python"), ("rust", "Rust"), ("c", "C"), ("cpp", "C++")]
FIELDS = ["traces", "traces_complete", "engine_steps", "translated", "callbacks", "delivered", "js_only", "not_in_api", "not_reached",
          "known", "mismatches", "traces_with_mismatches"]


def n(x):
    return "{:,}".format(x)


def table(summary, document="README.md"):
    """The Markdown between the markers of `document`, whose links are relative to it. README.md has the short table,
    docs/TESTING.md also how many tests were replayed to their end and the known differences."""
    full = document != "README.md"
    up = "../" * document.count(os.sep)
    columns = [("Test pages replayed", lambda s: s["traces"])]
    if full:
        columns.append(("Replayed to the end", lambda s: s["traces_complete"]))
    columns += [("Calls translated", lambda s: s["translated"]), ("Callbacks checked", lambda s: s["callbacks"]),
                ("JavaScript-only steps, skipped", lambda s: s["js_only"]),
                ("Calls beyond its API", lambda s: s["not_in_api"] + s["not_reached"])]
    if full:
        columns.append(("Known differences", lambda s: s["known"]))
    columns.append(("Mismatches", lambda s: s["mismatches"]))
    lines = ["| Language | " + " | ".join(name for name, _ in columns) + " |", "|---|" + "---:|" * len(columns)]
    for key, name in LANGUAGES:
        lines.append("| " + " | ".join([name] + [n(value(summary["languages"][key])) for _, value in columns]) + " |")
    commit = summary.get("commit")
    at = (" at commit [`%s`](https://github.com/Daftscientist/margen/commit/%s)" % (commit[:8], commit)) if commit else ""
    lines += ["", "Replayed on %s%s by [`margen-wpt-bun`](%sscripts/verify/wpt-bun/margen-wpt-bun). A mismatch is a result, "
              "an error, a callback or an object that differs from what the page got. Not counted as mismatches: up to %s "
              "differences per language that are not the binding's fault, [listed with their reasons](%stests/wpt/replay-known.tsv)." % (
                  summary["date"], at, up, n(max(s["known"] for s in summary["languages"].values())), up)]
    if full:
        lines.append("Not in the callbacks column: up to %s deliveries of mutation records per language, where the replay "
                     "called the function itself, as a host's event loop does." % (
                         n(max(s["delivered"] for s in summary["languages"].values()))))
    for key, name in LANGUAGES:
        s = summary["languages"][key]
        if s["traces_complete"] < s["traces"]:
            lines.append("**%s is only sampled.** Its package holds a small part of the API, so it can make %.1f%% of the calls, and "
                         "%s of its replays reach the end of their page; its mismatches count only the calls it made. The full "
                         "API is planned." % (name, 100.0 * s["translated"] / s["engine_steps"],
                                              n(s["traces_complete"]) if s["traces_complete"] else "none"))
    return "\n".join(lines)


def validate(summary):
    problems = []
    for key, name in LANGUAGES:
        s = summary.get("languages", {}).get(key)
        if s is None:
            problems.append("no totals for %s" % name)
            continue
        for f in FIELDS:
            if not isinstance(s.get(f), int) or s[f] < 0:
                problems.append("%s: %s is not a count" % (name, f))
        if not problems:
            accounted = s["translated"] + s["not_in_api"] + s["not_reached"]
            if accounted != s["engine_steps"]:
                problems.append("%s: translated, not in the API and not reached add up to %d, not the %d engine steps" % (
                    name, accounted, s["engine_steps"]))
    if not summary.get("date"):
        problems.append("no date")
    return problems


def read_summary(path=SUMMARY):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def readme_block(text):
    if BEGIN not in text or END not in text:
        return None
    return text.split(BEGIN, 1)[1].split(END, 1)[0].strip("\n")


def read_document(document):
    with open(os.path.join(ROOT, document), encoding="utf-8") as f:
        return f.read()


def write(summary):
    for document in DOCUMENTS:
        text = read_document(document)
        if readme_block(text) is None:
            sys.exit("%s has no %s ... %s block" % (document, BEGIN, END))
        head, rest = text.split(BEGIN, 1)
        tail = rest.split(END, 1)[1]
        with open(os.path.join(ROOT, document), "w", encoding="utf-8") as f:
            f.write(head + BEGIN + "\n" + table(summary, document) + "\n" + END + tail)


def selftest():
    s = {"date": "2026-12-22", "commit": "0" * 40, "languages": {
        k: {"traces": 2, "engine_steps": 10, "translated": 7, "callbacks": 1, "delivered": 1, "js_only": 3, "not_in_api": 1,
            "not_reached": 2, "known": 4, "mismatches": 0, "traces_with_mismatches": 0, "traces_complete": 1} for k, _ in LANGUAGES}}
    assert not validate(s), validate(s)
    t = table(s)
    assert "| C++ | 2 | 7 | 1 | 3 | 3 | 0 |" in t and "](tests/wpt/replay-known.tsv)" in t, t
    assert "**C++ is only sampled.**" in t and "can make 70.0% of the calls, and 1 of its replays" in t, t
    full = table(s, os.path.join("docs", "TESTING.md"))
    assert "| C++ | 2 | 1 | 7 | 1 | 3 | 3 | 4 | 0 |" in full and "](../tests/wpt/replay-known.tsv)" in full, full
    assert "up to 1 deliveries of mutation records" in full and "mutation records" not in t, full
    s["languages"]["rust"]["translated"] = 8
    assert validate(s), "a total that does not add up is caught"
    del s["languages"]["c"]
    assert validate(s), "a missing language is caught"
    assert readme_block("a %s\nx\n%s b" % (BEGIN, END)) == "x"
    print("replay-readme.py: selftest passed")


def main():
    args = sys.argv[1:]
    if args[:1] == ["--selftest"]:
        selftest()
        return 0
    if args[:1] == ["--record"] and len(args) >= 2:
        with open(args[1], encoding="utf-8") as f:
            languages = json.load(f)
        commit = args[args.index("--commit") + 1] if "--commit" in args else subprocess.run(
            ["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True, text=True).stdout.strip()
        summary = {"date": datetime.date.today().isoformat(), "commit": commit or None,
                   "languages": {k: {f: languages[k][f] for f in FIELDS} for k, _ in LANGUAGES}}
        problems = validate(summary)
        if problems:
            sys.exit("replay-readme.py: " + "; ".join(problems))
        with open(SUMMARY, "w", encoding="utf-8") as f:
            json.dump(summary, f, indent=1, sort_keys=True)
            f.write("\n")
        print("wrote %s" % os.path.relpath(SUMMARY, ROOT))
        return 0
    if args[:1] == ["--write"]:
        write(read_summary())
        print("wrote the replay table of %s" % " and ".join(DOCUMENTS))
        return 0
    if args[:1] == ["--markdown"]:
        summary = read_summary(args[1]) if len(args) > 1 else read_summary()
        if "languages" not in summary:   # a replay's own summary.json, not yet recorded
            summary = {"date": datetime.date.today().isoformat(), "languages": summary}
        print(table(summary))
        return 0
    if args[:1] == ["--check-committed"]:
        summary = read_summary()
        problems = validate(summary)
        for document in DOCUMENTS:
            block = readme_block(read_document(document))
            if block is None:
                problems.append("%s has no replay table (%s ... %s)" % (document, BEGIN, END))
            elif not problems and block != table(summary, document):
                problems.append("%s's replay table is not the one tests/wpt/replay-summary.json gives: run "
                                "scripts/verify/wpt-bun/replay-readme.py --write" % document)
        problems += ["%s: the recorded replay has %d mismatches" % (name, summary["languages"][key]["mismatches"])
                     for key, name in LANGUAGES if summary.get("languages", {}).get(key, {}).get("mismatches")]
        for p in problems:
            print("replay-readme.py: " + p)
        if not problems:
            print("replay-readme.py: the replay tables match tests/wpt/replay-summary.json")
        return 1 if problems else 0
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main())
