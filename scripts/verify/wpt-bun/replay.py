#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Replays the traces of the WPT pages that ran under Bun through the bindings of Python, Rust, C and C++, and checks
that each language gets what Bun got (docs/TESTING.md, "One test suite, five languages").

A trace (written by page.js with --trace) is one JSON line per step, in the order the steps ended:

  {"t":"engine","id":7,"in":null,"fn":"margen_element_set_attribute","self":{"h":3},"args":["id","x"],"result":null,
   "status":0}                                                    a call into the C interface, as the C function saw it
  {"t":"callback","id":9,"in":null,"during":8,"kind":"event-listener","callback":2,"args":[{"h":5}]}
                                                                  the engine calling back into the page
  {"t":"js-only","id":4,"in":null,"op":"instanceof"}                 what only JavaScript did (never translated)
  {"t":"mark","id":12,"test":"...","status":"PASS"}               the end of a test

Objects are numbered (`{"h":n}`) in the order the page first saw them. Steps are taken in the order of their `id`; a
step inside a callback names the callback in `in`, and a callback names the call it happened during in `during`.

Each language has a replayer: a program that reads one step per line from its standard input, makes the call through
that language's public API and answers with what it got (the protocol is described in bindings/c/tests/replay/replay.c).
This script sends the engine steps of a trace to each replayer in order and compares every answer with the trace:

  - the result: strings exactly (so UTF-8 and UTF-16 round trips, and lone surrogates turned into U+FFFD, are checked),
    numbers exactly (NaN, the infinities and -0 included), null, sequences item by item;
  - the status: the same DOMException name, or a result where Bun had one;
  - identity: an object is the same object in the language exactly when it is the same in the trace;
  - callbacks: the replayer registers its own listener, filter or observer for each one the page made; when the engine
    calls it, the call must be the one the trace has next, with the same arguments, and then the steps the page took
    inside it are replayed before it returns.

A step the language's API has no member for is counted as not in the API. After such a step, if it could have changed
the document (a setter, or an operation that does not only read), the rest of the trace is not replayed in that
language, because its results could no longer be compared; those steps are counted as not reached.

Usage: replay.py --traces DIR --out DIR --replayer LANG=COMMAND ... [--pages FILE] [--workers N]
Writes OUT/replay.tsv (one row per page and language: page, language, then the counts of COLUMNS), OUT/summary.json
(the totals per language), OUT/mismatches.txt (each difference, at most MAX_REPORTED per page and language).
Exit status 1 when any language has a difference or a replayer failed.
"""
import argparse
import collections
import concurrent.futures
import json
import math
import os
import shlex
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

LANGUAGES = ["python", "rust", "c", "cpp"]
LANGUAGE_NAMES = {"python": "Python", "rust": "Rust", "c": "C", "cpp": "C++"}
COLUMNS = ["engine_steps", "translated", "callbacks", "js_only", "not_in_api", "not_reached", "mismatches"]
MAX_REPORTED = 20
STEP_TIMEOUT = 60.0     # seconds a replayer may take to answer one step

# Operations whose name says they only read: a language that does not have one has not changed the document by
# skipping it, so the replay of the trace goes on. Every other operation and every setter may change the document.
READING_PREFIXES = ("get", "query", "item", "named_item", "has", "contains", "matches", "closest", "compare",
                    "is_", "lookup", "supports", "to_string", "to_json", "entries", "keys", "values", "for_each")

NUMBER_KINDS = {"bool", "i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64", "f32", "f64"}


def load_api():
    import capi
    import gen
    return gen.describe(capi.load())


class Unreachable(Exception):
    """The step needs an object this language never got (an earlier step was not translated)."""


class ReplayerFailed(Exception):
    pass


def number(v):
    if isinstance(v, str):
        return {"NaN": math.nan, "Infinity": math.inf, "-Infinity": -math.inf, "-0": -0.0}.get(v, math.nan)
    if isinstance(v, bool):
        return float(v)
    return float(v) if v is not None else None


def same_number(a, b, kind):
    if kind == "bool":
        return bool(a) == bool(b)
    x, y = number(a), number(b)
    if x is None or y is None:
        return x is y
    if math.isnan(x) or math.isnan(y):
        return math.isnan(x) and math.isnan(y)
    return x == y and math.copysign(1, x) == math.copysign(1, y)


class Session:
    """One trace replayed in one language."""

    def __init__(self, api, trace, language, command, page):
        self.api, self.trace, self.language, self.page = api, trace, language, page
        self.command = command
        self.counts = collections.Counter({c: 0 for c in COLUMNS})
        self.counts["engine_steps"] = trace.engine_steps
        self.problems = []
        self.h_to_o, self.o_to_h = {}, {}
        self.diverged = None
        self.proc = None

    # ---- Reporting ---------------------------------------------------------------------------------------------------

    def mismatch(self, step, what):
        self.counts["mismatches"] += 1
        if len(self.problems) < MAX_REPORTED:
            where = "step %s %s" % (step.get("id"), step.get("fn") or step.get("kind") or "")
            self.problems.append("%s\t%s\t%s\t%s" % (self.page, self.language, where, what))

    # ---- The replayer process ----------------------------------------------------------------------------------------

    def send(self, message):
        line = json.dumps(message, ensure_ascii=False, separators=(",", ":")) + "\n"
        try:
            self.proc.stdin.write(line.encode("utf-8", "replace"))
            self.proc.stdin.flush()
        except (BrokenPipeError, OSError) as e:
            raise ReplayerFailed("the replayer stopped: %s" % e)

    def receive(self):
        line = self.proc.stdout.readline()
        if not line:
            self.proc.wait(timeout=5)
            err = self.proc.stderr.read().decode("utf-8", "replace")[-300:] if self.proc.stderr else ""
            raise ReplayerFailed("the replayer exited (status %s) %s" % (self.proc.returncode, err.strip()))
        try:
            answer = json.loads(line.decode("utf-8", "replace"))
        except ValueError:
            raise ReplayerFailed("unreadable answer: %r" % line[:200])
        # One of {"r": value}, {"x": {"name": ...}}, {"skip": why}, {"err": why} or {"cb": n, "args": [...]}.
        if not isinstance(answer, dict) or not (
                "r" in answer or isinstance(answer.get("x"), dict) or "skip" in answer or "err" in answer
                or "cb" in answer):
            raise ReplayerFailed("not an answer of the protocol: %r" % line[:200])
        return answer

    # ---- Values ------------------------------------------------------------------------------------------------------

    def obj(self, v):
        if v is None:
            return None
        o = self.h_to_o.get(v["h"])
        if o is None:
            raise Unreachable()
        return {"o": o}

    def arg(self, kind, v):
        """A traced argument of `kind`, as the replayers read it (bindings/c/tests/replay/replay.c)."""
        k, _, a = kind.partition(":")
        if v is None:
            return None
        if k == "handle":
            if "callback" in v:
                raise Unreachable()
            return self.obj(v)
        if k == "enum":
            return self.api["enums"][a].index(v)
        if k == "opt-enum":
            return self.api["enums"][a].index(v)
        if k == "slice":
            return [self.arg(a, x) for x in v]
        if k in ("union", "union-ptr"):
            members = self.api["unions"][a]
            tag = [m["name"] for m in members].index(v["member"])
            return {"u": tag, "v": self.arg(members[tag]["kind"], v["value"])}
        if k == "dict":
            out = {}
            for f in self.api["dicts"][a]:
                if f["js"] in v:
                    out[f["name"]] = self.arg(f["kind"], v[f["js"]])
            return out
        return v

    def same(self, kind, traced, got, path="result"):
        """None when `got` (an answer) is what the trace has for a value of `kind`; else a description."""
        k, _, a = kind.partition(":")
        if k.startswith("out-"):
            return self.same(kind[4:], traced, got, path)
        if traced is None or got is None:
            if traced is None and got is None:
                return None
            return "%s: %s where Bun got %s" % (path, short(got), short(traced))
        if k == "handle":
            return self.bind(traced, got, path)
        if k == "string" or k == "str":
            return None if traced == got else "%s: %s where Bun got %s" % (path, short(got), short(traced))
        if k in NUMBER_KINDS:
            return None if same_number(traced, got, k) else "%s: %s where Bun got %s" % (path, got, traced)
        if k in ("enum", "opt-enum"):
            values = self.api["enums"][a]
            name = values[got] if isinstance(got, int) and 0 <= got < len(values) else got
            return None if name == traced else "%s: %s where Bun got %s" % (path, short(name), short(traced))
        if k == "opt":
            return None if same_number(traced, got, a) else "%s: %s where Bun got %s" % (path, got, traced)
        if k == "array":
            if not isinstance(got, list) or len(got) != len(traced):
                return "%s: %s items where Bun got %d" % (path, len(got) if isinstance(got, list) else "no", len(traced))
            for i, (t, g) in enumerate(zip(traced, got)):
                d = self.same(a, t, g, "%s[%d]" % (path, i))
                if d:
                    return d
            return None
        if k == "union-result":
            members = self.api["unions"][a]
            tag = got.get("u") if isinstance(got, dict) else None
            if not isinstance(tag, int) or not 0 <= tag < len(members):
                return "%s: not a union member: %s" % (path, short(got))
            if members[tag]["name"] != traced.get("member"):
                return "%s: member %s where Bun got %s" % (path, members[tag]["name"], traced.get("member"))
            return self.same(members[tag]["kind"], traced["value"], got.get("v"), path)
        return None if traced == got else "%s: %s where Bun got %s" % (path, short(got), short(traced))

    def bind(self, traced, got, path):
        """Checks identity: trace object h and replayer object o must always be the same pair."""
        h, o = traced.get("h"), got.get("o") if isinstance(got, dict) else None
        if o is None:
            return "%s: %s where Bun got an object" % (path, short(got))
        known_o, known_h = self.h_to_o.get(h), self.o_to_h.get(o)
        if known_o is None and known_h is None:
            self.h_to_o[h], self.o_to_h[o] = o, h
            return None
        if known_o == o and known_h == h:
            return None
        if known_o is not None and known_o != o:
            return "%s: identity: a different object where Bun got the same object as before" % path
        return "%s: identity: the same object as before where Bun got a different one" % path

    # ---- Steps -------------------------------------------------------------------------------------------------------

    def message(self, step):
        fn = step["fn"]
        a = step.get("args") or []
        if fn == "margen_window_new":
            return {"op": "window", "html": a[0], "url": a[1], "type": a[2], "width": a[3], "height": a[4],
                    "style": a[5]}, "out-handle:margen_document"
        if fn == "margen_window_get_computed_style":
            return {"op": "computed_style", "args": [self.obj(a[0]), a[1]]}, "out-handle:margen_css_style_declaration"
        if fn in ("margen_event_listener_new", "margen_node_filter_new"):
            op = "listener" if fn == "margen_event_listener_new" else "filter"
            return {"op": op, "cb": a[0]["callback"]}, "handle:" + fn[:-len("_new")]
        info = self.api["functions"].get(fn)
        if info is None:
            return {"op": "call", "fn": fn, "args": a}, None
        args = []
        if info["kind"] in ("getter", "setter", "operation"):
            args.append(self.obj(step.get("self")))
        if info["document_first"]:
            args.append(self.obj(step.get("document")))
        for inp, v in zip(info["inputs"], a):
            args.append(self.arg(inp["kind"], v))
        return {"op": "call", "fn": fn, "args": args}, info["result"]

    def may_change(self, step):
        info = self.api["functions"].get(step.get("fn"))
        if not info or info["kind"] == "getter":
            return False
        if info["kind"] == "operation":
            member = step["fn"][len(info["self"]) + 1:] if info["self"] else ""
            return not member.startswith(READING_PREFIXES)
        return True

    def skip_all(self, steps):
        """Counts the steps (and the callbacks inside them) that are not replayed."""
        for s in steps:
            if s["t"] == "engine":
                self.counts["not_reached"] += 1
                for cb in self.trace.during.get(s["id"], []):
                    self.skip_all(self.trace.inside.get(cb["id"], []))
            elif s["t"] == "js-only":
                self.counts["js_only"] += 1

    def run_steps(self, steps):
        for step in steps:
            t = step["t"]
            if t == "js-only":
                self.counts["js_only"] += 1
                continue
            if t != "engine":
                continue
            if self.diverged:
                self.skip_all([step])
                continue
            try:
                message, result_kind = self.message(step)
            except Unreachable:
                self.skip_all([step])
                if self.may_change(step):
                    self.diverged = step["fn"]
                continue
            self.send(message)
            expected = collections.deque(self.trace.during.get(step["id"], []))
            while True:
                answer = self.receive()
                if "cb" not in answer:
                    break
                self.callback(step, answer, expected)
            for cb in expected:
                self.mismatch(cb, "callback %s was not called (Bun's was)" % cb.get("kind"))
                self.skip_all(self.trace.inside.get(cb["id"], []))
            self.check(step, answer, result_kind)

    def callback(self, step, answer, expected):
        if not expected:
            self.mismatch(step, "the engine called callback %s, which it did not call under Bun" % answer.get("cb"))
            self.send({"op": "return", "value": 0})
            return
        cb = expected.popleft()
        self.counts["callbacks"] += 1
        if answer.get("cb") != cb.get("callback"):
            self.mismatch(cb, "callback %s called where Bun's engine called %s" % (answer.get("cb"), cb.get("callback")))
        else:
            kinds = {"event-listener": ["handle:margen_event"], "node-filter": ["handle:margen_node"],
                     "mutation-callback": ["array:handle:margen_mutation_record", "handle:margen_mutation_observer"]}
            got = answer.get("args") or []
            for i, (kind, traced) in enumerate(zip(kinds.get(cb.get("kind"), []), cb.get("args") or [])):
                d = self.same(kind, traced, got[i] if i < len(got) else None, "callback argument %d" % (i + 1))
                if d:
                    self.mismatch(cb, d)
        self.run_steps(self.trace.inside.get(cb["id"], []))
        self.send({"op": "return", "value": cb.get("returned", 0)})

    def check(self, step, answer, result_kind):
        if "skip" in answer:
            self.counts["not_in_api"] += 1
            if self.may_change(step):
                self.diverged = step["fn"]
            return
        if "err" in answer:
            self.mismatch(step, "the replayer could not make the call: %s" % answer["err"])
            return
        self.counts["translated"] += 1
        if step.get("note"):
            return   # a callback threw: what the call returns then is JavaScript's business
        if step.get("status", 0) != 0:
            if "x" not in answer:
                self.mismatch(step, "a result where Bun got %s" % step.get("error"))
            elif answer["x"].get("name") != step.get("error"):
                self.mismatch(step, "%s where Bun got %s" % (answer["x"].get("name"), step.get("error")))
            return
        if "x" in answer:
            self.mismatch(step, "%s where Bun got a result" % answer["x"].get("name"))
            return
        if result_kind:
            d = self.same(result_kind, step.get("result"), answer.get("r"))
            if d:
                self.mismatch(step, d)

    def run(self):
        try:
            self.proc = subprocess.Popen(self.command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                         stderr=subprocess.PIPE, env=dict(os.environ, LC_ALL="C.UTF-8"))
        except OSError as e:
            self.mismatch({}, "the replayer could not start: %s" % e)
            return
        try:
            self.run_steps(self.trace.top)
            self.send({"op": "end"})
        except ReplayerFailed as e:
            self.mismatch({}, str(e))
            done = self.counts["translated"] + self.counts["not_in_api"]
            self.counts["not_reached"] = max(0, self.trace.engine_steps - done)
        finally:
            try:
                self.proc.stdin.close()
            except OSError:
                pass
            try:
                self.proc.wait(timeout=30)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()
            if self.proc.returncode not in (0, None) and not self.problems:
                self.mismatch({}, "the replayer exited with status %s" % self.proc.returncode)


def short(v):
    text = json.dumps(v, ensure_ascii=False)
    return text if len(text) <= 80 else text[:77] + "..."


class Trace:
    def __init__(self, path):
        steps = []
        with open(path, encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.strip():
                    steps.append(json.loads(line))
        steps.sort(key=lambda s: s["id"])
        self.engine_steps = sum(1 for s in steps if s["t"] == "engine")
        self.during = collections.defaultdict(list)   # engine step id -> callback steps, in order
        self.inside = collections.defaultdict(list)   # callback step id -> its steps, in order
        self.top = []
        for s in steps:
            if s["t"] == "callback" and s.get("during") is not None:
                self.during[s["during"]].append(s)
            elif s.get("in") is not None:
                self.inside[s["in"]].append(s)
            elif s["t"] != "callback":
                self.top.append(s)


_API = None


def replay_page(args):
    page, trace_path, replayers = args
    global _API
    if _API is None:
        _API = load_api()
    trace = Trace(trace_path)
    rows, problems = [], []
    for language, command in replayers:
        session = Session(_API, trace, language, command, page)
        try:
            session.run()
        except Exception as e:   # noqa: BLE001  (a fault of this script: reported for the page, the others go on)
            session.mismatch({}, "replay.py failed: %s: %s" % (type(e).__name__, e))
        rows.append([page, language] + [session.counts[c] for c in COLUMNS])
        problems += session.problems
    return rows, problems


def page_of(trace_file):
    return trace_file[:-len(".jsonl")].replace("__", "/")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--traces", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--replayer", action="append", required=True, help="LANG=COMMAND (python, rust, c, cpp)")
    ap.add_argument("--pages", help="replay only these pages (one per line)")
    ap.add_argument("--workers", type=int, default=os.cpu_count() or 2)
    args = ap.parse_args()
    replayers = []
    for spec in args.replayer:
        language, _, command = spec.partition("=")
        if language not in LANGUAGES:
            sys.exit("unknown language %s" % language)
        replayers.append((language, shlex.split(command)))
    files = sorted(f for f in os.listdir(args.traces) if f.endswith(".jsonl"))
    if args.pages:
        with open(args.pages) as f:
            wanted = {line.strip() for line in f if line.strip()}
        files = [f for f in files if page_of(f) in wanted]
    os.makedirs(args.out, exist_ok=True)
    jobs = [(page_of(f), os.path.join(args.traces, f), replayers) for f in files]
    rows, problems = [], []
    with concurrent.futures.ProcessPoolExecutor(max_workers=args.workers) as pool:
        for i, (r, p) in enumerate(pool.map(replay_page, jobs, chunksize=4), 1):
            rows += r
            problems += p
            if i % 1000 == 0:
                print("  replay: %d of %d traces" % (i, len(jobs)), flush=True)
    rows.sort()
    with open(os.path.join(args.out, "replay.tsv"), "w", encoding="utf-8") as f:
        f.write("# page\tlanguage\t%s\n" % "\t".join(COLUMNS))
        for row in rows:
            f.write("\t".join(str(x) for x in row) + "\n")
    with open(os.path.join(args.out, "mismatches.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(problems) + ("\n" if problems else ""))
    totals = {}
    for language, _ in replayers:
        mine = [r for r in rows if r[1] == language]
        total = {c: sum(r[2 + i] for r in mine) for i, c in enumerate(COLUMNS)}
        total["traces"] = len(mine)
        total["traces_with_mismatches"] = sum(1 for r in mine if r[2 + COLUMNS.index("mismatches")])
        totals[language] = total
    with open(os.path.join(args.out, "summary.json"), "w") as f:
        json.dump(totals, f, indent=1, sort_keys=True)
    print("%-8s %8s %12s %12s %10s %10s %12s %12s %10s" % ("language", "traces", "engine", "translated", "callbacks",
                                                            "js-only", "not in API", "not reached", "mismatches"))
    for language, t in totals.items():
        print("%-8s %8d %12d %12d %10d %10d %12d %12d %10d" % (
            LANGUAGE_NAMES[language], t["traces"], t["engine_steps"], t["translated"], t["callbacks"], t["js_only"],
            t["not_in_api"], t["not_reached"], t["mismatches"]))
    if problems:
        print("first differences (all in %s):" % os.path.join(args.out, "mismatches.txt"))
        for p in problems[:15]:
            print("  " + p)
    return 1 if any(t["mismatches"] for t in totals.values()) else 0


if __name__ == "__main__":
    sys.exit(main())
