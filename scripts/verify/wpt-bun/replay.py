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
step inside a callback names the callback in `in`, and a callback names the call it happened during in `during`. A
mutation observer's callback has no such call (null): the engine queues the records and the host's event loop delivers
them, so the replayer takes that part too ("deliver" in the protocol).

Each language has a replayer: a program that reads one step per line from its standard input, makes the call through
that language's public API and answers with what it got (the protocol is described in bindings/c/tests/replay/replay.c).
This script sends the engine steps of a trace to each replayer in order and compares every answer with the trace:

  - the result: strings exactly (they are well-formed Unicode: Bun's layer has replaced a lone surrogate before the C
    call the trace records, so what a language does with one is not checked here), numbers exactly (NaN, the infinities and -0 included), null, sequences item by item;
  - the status: the same DOMException name, or a result where Bun had one;
  - identity: an object is the same object in the language exactly when it is the same in the trace;
  - callbacks: the replayer registers its own listener, filter or observer for each one the page made; when the engine
    calls it, the call must be the one the trace has next, with the same arguments, and then the steps the page took
    inside it are replayed before it returns. Mutation records, which the replayer delivers to its callback itself, are
    compared the same way and counted apart, as delivered.

A replayer that takes longer than STEP_TIMEOUT over one step is stopped, which counts as a difference.

A step the language's API has no member for is counted as not in the API. After such a step, if it could have changed
the document (a setter, or an operation that does not only read), the rest of the trace is not replayed in that
language, because its results could no longer be compared; those steps are counted as not reached.

A difference that is understood and is not the language's fault (CSS random() gives another number on every run) is
listed with its reason in tests/wpt/replay-known.tsv: it is counted on its own, as known, and does not fail the replay.

Usage: replay.py --traces DIR --out DIR --replayer LANG=COMMAND ... [--pages FILE] [--workers N]
       replay.py --selftest       check the comparison and the counting, on made-up traces and a made-up replayer
Writes OUT/replay.tsv (one row per page and language: page, language, then the counts of COLUMNS), OUT/summary.json
(the totals per language), OUT/not-in-api.tsv (per language, the functions its API lacks: how many steps called each, and
in how many tests it was where the replay had to stop) and OUT/mismatches.txt (each difference, at most MAX_REPORTED per
page and language; the known ones marked so).
Exit status 1 when any language has a difference or a replayer failed.
"""
import argparse
import collections
import concurrent.futures
import json
import math
import os
import re
import shlex
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

LANGUAGES = ["python", "rust", "c", "cpp"]
LANGUAGE_NAMES = {"python": "Python", "rust": "Rust", "c": "C", "cpp": "C++"}
COLUMNS = ["engine_steps", "translated", "callbacks", "delivered", "js_only", "not_in_api", "not_reached", "known", "mismatches"]
KNOWN = os.path.join(os.path.abspath(os.path.join(HERE, "..", "..", "..")), "tests", "wpt", "replay-known.tsv")
MAX_REPORTED = 20
STEP_TIMEOUT = 60.0     # seconds a replayer may take over one step before it is stopped

# Operations and static functions whose name says that they only read, or that they make an object of their own (which is
# in no document yet): a language that does not have one has not changed the document by skipping it, so the replay of the
# trace goes on. A constructor is the same. Every other operation, `CSS.registerProperty` and every setter may change it.
READING_PREFIXES = ("get", "query", "item", "named_item", "has", "contains", "matches", "closest", "compare",
                    "is_", "lookup", "supports", "to_string", "to_json", "entries", "keys", "values", "for_each",
                    "create_", "clone_", "escape")

NUMBER_KINDS = {"bool", "i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64", "f32", "f64"}


def load_api():
    import capi
    import gen
    return gen.describe(capi.load())


def read_known(path=KNOWN):
    """[(page, language, text)] from tests/wpt/replay-known.tsv: `*` stands for any language, and `text` is what the
    difference's description contains (see is_known). A page is always named, so that a new page with a difference of a
    known kind is looked at."""
    known = []
    with open(path, encoding="utf-8") as f:
        for number_, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            fields = line.split("\t")
            if len(fields) != 4 or not all(x.strip() for x in fields) or fields[1] not in LANGUAGES + ["*"] or fields[0] == "*":
                sys.exit("%s:%d: expected page, language, text and reason, separated by tabs" % (path, number_))
            known.append(tuple(fields[:3]))
    return known


NUMBERS_ONLY = "numbers only: "


def is_known(text, difference):
    """Whether the description `difference` is the one `text` stands for: it contains it and, when `text` starts with
    NUMBERS_ONLY, the two values it names are the same but for their numbers."""
    if not text.startswith(NUMBERS_ONLY):
        return text in difference
    if text[len(NUMBERS_ONLY):] not in difference:
        return False
    values = re.search(r"result: (.*) where Bun got (.*)$", difference)
    got, traced = (re.sub(r"-?\d+(\.\d+)?(e[-+]?\d+)?", "0", v) for v in values.groups()) if values else (0, 1)
    return got == traced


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


class Watchdog:
    """Kills a replayer that takes longer than `seconds` over one step. The replay reads and writes the replayer's pipes
    without a limit of its own; killing the process ends whichever of the two it is waiting in.

    One thread per replay looks at the clock now and then, because a timer for each of a replay's many steps would cost
    more than the step."""

    def __init__(self, proc, seconds):
        self.proc, self.seconds = proc, seconds
        self.deadline = None    # when the step in progress is overdue; None between steps
        self.expired = False
        self.finished = threading.Event()
        self.thread = threading.Thread(target=self.watch, daemon=True)
        self.thread.start()

    def step_begins(self):
        self.deadline = time.monotonic() + self.seconds

    def step_ends(self):
        self.deadline = None

    def watch(self):
        while not self.finished.wait(min(1.0, self.seconds / 4)):
            deadline = self.deadline
            if deadline is not None and time.monotonic() > deadline:
                self.expired = True
                self.proc.kill()
                return

    def stop(self):
        self.finished.set()
        self.thread.join()


class Session:
    """One trace replayed in one language."""

    def __init__(self, api, trace, language, command, page, known=(), engine_exit=0, step_timeout=STEP_TIMEOUT):
        self.api, self.trace, self.language, self.page = api, trace, language, page
        self.command = command
        self.engine_exit = engine_exit   # how the C replay of this trace exited (replay_page)
        self.known = [text for p, l, text in known if p == page and l in ("*", language)]
        self.lacking = collections.Counter()   # C functions the language's API does not have -> steps
        self.counts = collections.Counter({c: 0 for c in COLUMNS})
        self.counts["engine_steps"] = trace.engine_steps
        self.problems = []
        self.h_to_o, self.o_to_h = {}, {}
        self.diverged = None    # the C function of the first step that could not be made and may change the document
        self.failed = False     # the replayer stopped before the end of the trace
        self.proc = None
        self.step_timeout = step_timeout
        self.watchdog = None
        self.stderr = None      # the file the replayer's standard error goes to

    # ---- Reporting ---------------------------------------------------------------------------------------------------

    def mismatch(self, step, what, known=False):
        where = ("step %s %s" % (step["id"], step.get("fn") or step.get("kind") or "")) if step.get("id") else "the replayer"
        known = known or any(is_known(text, "%s: %s" % (where, what)) for text in self.known)
        self.counts["known" if known else "mismatches"] += 1
        if len(self.problems) < MAX_REPORTED:
            self.problems.append("%s\t%s\t%s\t%s%s" % (self.page, self.language, where, what, "\t(known)" if known else ""))

    # ---- The replayer process ----------------------------------------------------------------------------------------

    def stopped(self):
        """The error for a replayer that no longer reads or answers."""
        try:
            self.proc.wait(timeout=5)
        except subprocess.TimeoutExpired:   # it closed its pipes and lives on
            self.proc.kill()
            self.proc.wait()
        if self.watchdog.expired:
            return ReplayerFailed("the replayer gave no answer for %g seconds and was stopped %s" % (
                self.step_timeout, self.last_words()))
        return ReplayerFailed("the replayer exited (status %s) %s" % (self.proc.returncode, self.last_words()))

    def last_words(self):
        """The end of what the replayer wrote to its standard error."""
        self.stderr.seek(0, os.SEEK_END)
        self.stderr.seek(max(0, self.stderr.tell() - 300))
        return self.stderr.read().decode("utf-8", "replace").strip()

    def send(self, message):
        self.watchdog.step_begins()
        line = json.dumps(message, ensure_ascii=False, separators=(",", ":")) + "\n"
        try:
            self.proc.stdin.write(line.encode("utf-8", "replace"))
            self.proc.stdin.flush()
        except OSError:
            raise self.stopped()

    def receive(self):
        line = self.proc.stdout.readline()
        self.watchdog.step_ends()
        if not line:
            raise self.stopped()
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
        if k == "record":
            if traced is None or got is None:
                return None if traced is got else "%s: null in only one of the two" % path
            for f in self.api["records"][a]:
                if f["name"] not in got:
                    return "%s: no member %s" % (path, f["name"])
                d = self.same(f["kind"], traced[f["js"]], got[f["name"]], "%s.%s" % (path, f["name"]))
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
                    "style": a[5], "layout": a[6], "animations": a[7]}, "out-handle:margen_document"
        if fn == "margen_window_advance":
            return {"op": "advance", "ms": a[0]}, None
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
        if not info or info["kind"] in ("getter", "constructor"):
            return False
        if info["kind"] in ("operation", "static"):
            if info["iface"] == "HTMLTableElement":
                return True   # createCaption() and the others put what they create into the table
            member = re.sub(r"(?<!^)(?=[A-Z])", "_", info["member"] or "").lower()
            return not member.startswith(READING_PREFIXES)
        return True

    def skip_all(self, steps):
        """Counts the steps (and the callbacks inside them) that are not replayed."""
        for s in steps:
            if s["t"] == "callback":
                self.skip_all(self.trace.inside.get(s["id"], []))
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
            if t == "callback":
                self.deliver(step)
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
            self.check(step, self.answered(step, message, self.trace.during.get(step["id"], [])), result_kind)

    def answered(self, step, message, callbacks):
        """Sends `message` and returns its answer, after serving the callbacks made on the way: `callbacks` in the trace."""
        self.send(message)
        expected = collections.deque(callbacks)
        while True:
            answer = self.receive()
            if "cb" not in answer:
                break
            self.callback(step, answer, expected)
        for cb in expected:
            if not self.diverged and ("r" in answer or "x" in answer):
                self.mismatch(cb, "callback %s was not called (Bun's was)" % cb.get("kind"))
            self.skip_all(self.trace.inside.get(cb["id"], []))
        return answer

    def deliver(self, step):
        """A callback the page's event loop made, not the engine: mutation records given to their observer's callback. The
        replayer calls the callback it registered with its own objects for the records and the observer."""
        inside = self.trace.inside.get(step["id"], [])
        if self.diverged:
            self.skip_all(inside)
            return
        try:
            records, observer = step["args"]
            message = {"op": "deliver", "cb": step["callback"], "records": [self.obj(r) for r in records],
                       "observer": self.obj(observer)}
        except Unreachable:
            self.skip_all(inside)
            self.diverged = next((s["fn"] for s in inside if s["t"] == "engine" and self.may_change(s)), None)
            return
        answer = self.answered(step, message, [step])
        if "err" in answer:
            self.mismatch(step, "the replayer could not deliver the records: %s" % answer["err"])

    def callback(self, step, answer, expected):
        if self.diverged:
            # A step inside an earlier callback of this call could not be made, so what the engine calls now is no
            # longer the page's course of events. The trace's remaining callbacks are counted as not reached.
            self.send({"op": "return", "value": 0})
            return
        if not expected:
            self.mismatch(step, "the engine called callback %s, which it did not call under Bun" % answer.get("cb"))
            self.send({"op": "return", "value": 0})
            return
        cb = expected.popleft()
        # A delivery's callback is called by the replayer itself, so it says nothing about the engine calling the function
        # that the binding registered: the two are counted apart.
        self.counts["delivered" if step["t"] == "callback" else "callbacks"] += 1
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
        if self.diverged:
            self.counts["not_reached"] += 1   # a step inside its callback could not be made: nothing to compare with
            return
        if "skip" in answer:
            self.counts["not_in_api"] += 1
            self.lacking[step["fn"]] += 1
            if self.may_change(step):
                self.diverged = step["fn"]
            return
        self.counts["translated"] += 1
        if "err" in answer:
            self.mismatch(step, "the replayer could not make the call: %s" % answer["err"])
            return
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
        # Standard error goes to a file: a pipe that nobody reads during the replay would fill up and block the replayer.
        with tempfile.TemporaryFile() as self.stderr:
            try:
                self.proc = subprocess.Popen(self.command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                             stderr=self.stderr, env=dict(os.environ, LC_ALL="C.UTF-8"))
            except OSError as e:
                self.mismatch({}, "the replayer could not start: %s" % e)
                return
            self.replay()

    def replay(self):
        self.watchdog = Watchdog(self.proc, self.step_timeout)
        try:
            self.run_steps(self.trace.top)
            self.send({"op": "end"})
        except ReplayerFailed as e:
            self.failed = True
            self.mismatch({}, str(e))
            done = self.counts["translated"] + self.counts["not_in_api"]
            self.counts["not_reached"] = max(0, self.trace.engine_steps - done)
        finally:
            self.watchdog.stop()    # from here the wait below has a limit of its own
            try:
                self.proc.stdin.close()
            except OSError:
                pass
            try:
                self.proc.wait(timeout=30)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()
            if self.proc.returncode not in (0, None) and not self.failed:
                # C has no wrapper between the replayer and the engine, so when its replay of this trace ended the same
                # way, the fault is the engine's and not this language's binding.
                self.mismatch({}, "the replayer exited with status %s after the last step %s" % (
                    self.proc.returncode, self.last_words().replace("\n", " | ")),
                    known=self.language != "c" and self.proc.returncode == self.engine_exit)


def short(v):
    text = json.dumps(v, ensure_ascii=False)
    return text if len(text) <= 200 else text[:197] + "..."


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
            else:
                self.top.append(s)


_API = _KNOWN = None


def replay_page(args):
    page, trace_path, replayers = args
    global _API, _KNOWN
    if _API is None:
        _API, _KNOWN = load_api(), read_known()
    trace = Trace(trace_path)
    rows, problems, lacking = [], [], []
    engine_exit = 0
    for language, command in sorted(replayers, key=lambda r: r[0] != "c"):   # C first: the others are judged by its exit
        session = Session(_API, trace, language, command, page, _KNOWN, engine_exit)
        try:
            session.run()
        except Exception as e:   # noqa: BLE001  (a fault of this script: reported for the page, the others go on)
            session.mismatch({}, "replay.py failed: %s: %s" % (type(e).__name__, e))
        if language == "c" and session.proc is not None and not session.failed:
            engine_exit = session.proc.returncode
        rows.append([page, language] + [session.counts[c] for c in COLUMNS])
        problems += session.problems
        lacking.append((language, session.lacking, session.diverged))
    return rows, problems, lacking


def page_of(trace_file):
    return trace_file[:-len(".jsonl")].replace("__", "/")


SELFTEST_REPLAYER = """
import json, os, sys, time
def answer(a): print(json.dumps(a), flush=True)
def serve():
    for line in sys.stdin:
        step = json.loads(line)
        op, fn = step["op"], step.get("fn", "")
        if op == "end": os._exit(int(sys.argv[1]) if len(sys.argv) > 1 else 0)
        if op == "return": return
        if op == "window": answer({"r": {"o": 0}})
        elif fn == "margen_document_create_element": answer({"r": {"o": 1}})
        elif op == "advance": answer({"cb": 1, "args": [{"o": 2}]}); serve(); answer({"r": None})
        elif fn == "margen_animation_effect_get_timing":
            answer({"r": {"delay": 0, "end_delay": 0, "fill": 1, "iteration_start": 0, "iterations": "Infinity",
                          "duration": {"u": 0, "v": 100}, "direction": 0, "easing": "linear"}})
        elif fn == "margen_element_id": answer({"r": "wrong"})
        elif fn == "margen_element_class_name": answer({"r": "right"})
        elif fn == "margen_element_slot": time.sleep(60)
        elif fn == "margen_element_local_name":
            print("a long complaint " * 20000 + "the end", file=sys.stderr, flush=True)   # more than a pipe holds
            answer({"r": "p"})
        elif fn == "margen_mutation_observer_new": answer({"r": {"o": 4}})
        elif fn == "margen_mutation_observer_take_records": answer({"r": [{"o": 5}]})
        elif op == "deliver":
            if len(sys.argv) < 3: answer({"cb": step["cb"], "args": [step["records"], step["observer"]]}); serve()
            answer({"r": None})
        elif fn == "margen_node_remove_child": answer({"x": {"name": "NotFoundError"}})
        elif fn == "margen_event_target_dispatch_event":
            answer({"cb": 1, "args": [{"o": 2}]}); serve(); answer({"r": True})
        else: answer({"skip": "not in the API"})
serve()
"""


def selftest():
    """The comparison and the counting, against a made-up replayer that gets some answers wrong."""
    api = load_api()
    document, element = {"h": 1}, {"h": 2}

    def engine(id_, fn, result, in_=None, self_=element, args=(), **more):
        return dict({"t": "engine", "id": id_, "in": in_, "fn": fn, "self": self_, "args": list(args), "result": result,
                     "status": 0}, **more)
    window = engine(1, "margen_window_new", document, self_=None, args=["", "", "text/html", 800, 600, True, True, True])
    create = engine(2, "margen_document_create_element", element, self_=document, args=["p", None])
    dispatch = engine(6, "margen_event_target_dispatch_event", True, args=[element])
    callback = {"t": "callback", "id": 7, "in": None, "during": 6, "kind": "event-listener", "callback": 1, "args": [{"h": 3}]}

    def replayed(steps, known=(), language="c", exit_status=0, engine_exit=0, options=(), step_timeout=STEP_TIMEOUT):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "t.jsonl")
            with open(path, "w") as f:
                f.write("".join(json.dumps(s) + "\n" for s in steps))
            session = Session(api, Trace(path), language, [sys.executable, "-c", SELFTEST_REPLAYER, str(exit_status), *options],
                              "a.html", known, engine_exit, step_timeout)
            session.run()
        counts = dict(session.counts)
        assert counts["translated"] + counts["not_in_api"] + counts["not_reached"] == counts["engine_steps"], counts
        return counts, session
    # Every answer right, an exception and a JavaScript-only step included.
    counts, _ = replayed([window, create, engine(3, "margen_element_class_name", "right"), {"t": "js-only", "id": 4, "in": None, "op": "instanceof"},
                          engine(5, "margen_node_remove_child", None, args=[element], status=8, error="NotFoundError"), dispatch, callback])
    assert (counts["translated"], counts["callbacks"], counts["js_only"], counts["mismatches"]) == (5, 1, 1, 0), counts
    # The clock, with an event that the engine dispatched when it moved, and a returned dictionary, right and wrong.
    advance = engine(6, "margen_window_advance", None, self_=None, args=[16.5])
    timing = {"delay": 0, "endDelay": 0, "fill": "forwards", "iterationStart": 0, "iterations": "Infinity",
              "duration": {"member": "f64_value", "value": 100}, "direction": "normal", "easing": "linear"}
    for iterations, mismatches in (("Infinity", 0), (1, 1)):
        read = engine(8, "margen_animation_effect_get_timing", dict(timing, iterations=iterations))
        counts, _ = replayed([window, create, advance, callback, read])
        assert (counts["translated"], counts["callbacks"], counts["mismatches"]) == (4, 1, mismatches), counts
    # A wrong string, and the same difference when it is listed as known.
    wrong = [window, create, engine(3, "margen_element_id", "right")]
    assert replayed(wrong)[0]["mismatches"] == 1
    counts, _ = replayed(wrong, [("a.html", "*", 'margen_element_id: result: "wrong"')])
    assert (counts["mismatches"], counts["known"]) == (0, 1), counts
    assert replayed(wrong, [("b.html", "*", "margen_element_id")])[0]["mismatches"] == 1
    # A known difference in numbers only is not one in anything else.
    known = NUMBERS_ONLY + "margen_element_id: result: "
    difference = 'step 3 margen_element_id: result: "%s" where Bun got "1.5px"'
    assert is_known(known, difference % "-27px") and not is_known(known, difference % "-27em") and not is_known(known, "step 3 margen_element_id: result: identity")
    # Identity: Bun saw a new object where the replayer returns the one it had.
    assert replayed([window, create, engine(3, "margen_document_create_element", {"h": 9}, self_=document, args=["p", None])])[0]["mismatches"] == 1
    # An exception with another name, and a callback that Bun did not see.
    assert replayed([window, create, engine(5, "margen_node_remove_child", None, args=[element], status=3, error="HierarchyRequestError")])[0]["mismatches"] == 1
    assert replayed([window, create, dispatch])[0]["mismatches"] == 1
    # Mutation records, which the replayer delivers itself: to its callback, with the same records and observer.
    observing = [window, engine(2, "margen_mutation_observer_new", {"h": 7}, self_=None, document=document, args=[{"callback": 1}]),
                 engine(3, "margen_mutation_observer_take_records", [{"h": 8}], self_={"h": 7})]
    delivery = {"t": "callback", "id": 4, "in": None, "during": None, "kind": "mutation-callback", "callback": 1,
                "args": [[{"h": 8}], {"h": 7}]}
    inside = engine(5, "margen_document_create_element", element, in_=4, self_=document, args=["p", None])
    counts, _ = replayed(observing + [delivery, inside])
    assert (counts["translated"], counts["callbacks"], counts["delivered"], counts["mismatches"]) == (4, 0, 1, 0), counts
    assert replayed(observing + [delivery], options=["no delivery"])[0]["mismatches"] == 1
    # Records the language never got cannot be delivered; what the callback did to the document is then missing.
    counts, session = replayed([window, delivery, engine(5, "margen_element_set_id", None, in_=4, args=["x"])])
    assert (counts["callbacks"], counts["not_reached"], session.diverged) == (0, 1, "margen_element_set_id"), counts
    # A changing step the API lacks ends the comparison; one that only reads does not. Inside a callback, the call that
    # made the callback cannot be compared either.
    counts, session = replayed([window, create, engine(3, "margen_element_set_id", None, args=["x"]), engine(4, "margen_element_id", "x")])
    assert (counts["not_in_api"], counts["not_reached"], counts["mismatches"], session.diverged) == (1, 1, 0, "margen_element_set_id"), counts
    counts, _ = replayed([window, create, engine(3, "margen_element_tag_name", "P"), engine(4, "margen_element_class_name", "right")])
    assert (counts["not_in_api"], counts["not_reached"], counts["translated"]) == (1, 0, 3), counts
    counts, _ = replayed([window, create, dispatch, callback, engine(8, "margen_element_set_id", None, in_=7, args=["x"])])
    assert (counts["not_in_api"], counts["not_reached"], counts["mismatches"]) == (1, 1, 0), counts
    # A replayer that ends badly is a difference; it is known only when the C replay of the trace ended the same way.
    ended = lambda **how: tuple(replayed([window, create], exit_status=3, **how)[0][c] for c in ("mismatches", "known"))  # noqa: E731
    assert ended() == (1, 0) and ended(language="rust") == (1, 0) and ended(language="rust", engine_exit=4) == (1, 0)
    assert ended(language="rust", engine_exit=3) == (0, 1) and ended(engine_exit=3) == (1, 0)
    # A replayer that does not answer is stopped, and the steps after that are counted as not reached.
    counts, session = replayed([window, create, engine(3, "margen_element_slot", ""), engine(4, "margen_element_id", "x")], step_timeout=0.5)
    assert (counts["translated"], counts["not_reached"], counts["mismatches"]) == (2, 2, 1), counts
    assert "gave no answer for 0.5 seconds" in session.problems[0], session.problems
    # One that writes a lot to its standard error goes on; the end of it is reported when it fails.
    counts, session = replayed([window, create, engine(3, "margen_element_local_name", "p")], exit_status=3)
    assert (counts["translated"], counts["mismatches"]) == (3, 1) and session.problems[0].endswith("the end"), session.problems
    # Numbers.
    assert same_number("NaN", "NaN", "f64") and same_number(1, 1.0, "f64") and not same_number(0, "-0", "f64")
    read_known()
    print("replay.py: selftest passed")
    return 0


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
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
    lacking = {language: collections.Counter() for language, _ in replayers}
    stopped = {language: collections.Counter() for language, _ in replayers}
    with concurrent.futures.ProcessPoolExecutor(max_workers=args.workers) as pool:
        for i, (r, p, missing) in enumerate(pool.map(replay_page, jobs, chunksize=4), 1):
            rows += r
            problems += p
            for language, functions, diverged in missing:
                lacking[language].update(functions)
                if diverged:
                    stopped[language][diverged] += 1
            if i % 1000 == 0:
                print("  replay: %d of %d traces" % (i, len(jobs)), flush=True)
    return write_results(args.out, rows, problems, lacking, stopped, [language for language, _ in replayers])


def write_results(out, rows, problems, lacking, stopped, languages):
    """Writes the result files (see the module comment) and prints the table; returns the exit status. rows are the lines of
    replay.tsv; lacking and stopped count, per language, the functions not in its API and where replays stopped."""
    rows.sort()
    with open(os.path.join(out, "replay.tsv"), "w", encoding="utf-8") as f:
        f.write("# page\tlanguage\t%s\n" % "\t".join(COLUMNS))
        for row in rows:
            f.write("\t".join(str(x) for x in row) + "\n")
    with open(os.path.join(out, "mismatches.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(problems) + ("\n" if problems else ""))
    with open(os.path.join(out, "not-in-api.tsv"), "w", encoding="utf-8") as f:
        f.write("# language\tC function\tsteps\ttests whose replay stopped there\n")
        for language in languages:
            for fn in sorted(set(lacking[language]) | set(stopped[language]), key=lambda n: (-stopped[language][n], -lacking[language][n], n)):
                f.write("%s\t%s\t%d\t%d\n" % (language, fn, lacking[language][fn], stopped[language][fn]))
    totals = {}
    for language in languages:
        mine = [r for r in rows if r[1] == language]
        total = {c: sum(r[2 + i] for r in mine) for i, c in enumerate(COLUMNS)}
        total["traces"] = len(mine)
        total["traces_with_mismatches"] = sum(1 for r in mine if r[2 + COLUMNS.index("mismatches")])
        total["traces_complete"] = sum(1 for r in mine if r[2 + COLUMNS.index("translated")] == r[2])
        totals[language] = total
    with open(os.path.join(out, "summary.json"), "w") as f:
        json.dump(totals, f, indent=1, sort_keys=True)
    print("%-8s %8s %12s %12s %10s %10s %12s %12s %8s %10s" % (
        "language", "traces", "engine", "translated", "callbacks", "js-only", "not in API", "not reached", "known",
        "mismatches"))
    for language, t in totals.items():
        print("%-8s %8d %12d %12d %10d %10d %12d %12d %8d %10d" % (
            LANGUAGE_NAMES[language], t["traces"], t["engine_steps"], t["translated"], t["callbacks"], t["js_only"],
            t["not_in_api"], t["not_reached"], t["known"], t["mismatches"]))
    unknown = [p for p in problems if not p.endswith("\t(known)")]
    if unknown:
        print("first differences (all in %s):" % os.path.join(out, "mismatches.txt"))
        for p in unknown[:15]:
            print("  " + p)
    return 1 if any(t["mismatches"] for t in totals.values()) else 0


if __name__ == "__main__":
    sys.exit(main())
