"""Runs the shared conformance suite (bindings/conformance/cases.json) against the Python package.

The suite lists what every language binding must do; this file is Python's half: it reads the cases and carries out each
step with the Python API. The vocabulary is described in bindings/conformance/README.md. The result of every case is
written to the file named by MARGEN_CONFORMANCE_REPORT (default: build/conformance.txt), which bindings/conformance/check.py
reads.

Run from bindings/python:  python3 -m unittest tests.test_conformance
"""

import contextlib
import gc
import io
import json
import os
import re
import sys
import threading
import unittest
import weakref
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_dom import LIBRARY, _td, live_objects  # noqa: E402  (builds the test double and loads the package)

import margen  # noqa: E402
from margen import _runtime  # noqa: E402

CASES = json.loads((HERE.parents[1] / "conformance" / "cases.json").read_text(encoding="utf-8"))
LANGUAGE = "python"


class Context:
    """The state of one case: its variables, what its listeners logged, and the errors that were reported."""

    def __init__(self):
        self.vars = {}
        self.log = []
        self.callbacks = []   # weak references to the functions the case gave to the library
        self.stderr = io.StringIO()


def resolve(ctx, value):
    """Turns an argument of a step into a Python value."""
    if isinstance(value, str) and value.startswith("$"):
        return ctx.vars[value]
    if isinstance(value, dict):
        if "dict" in value:
            fields = {snake(name): resolve(ctx, field) for name, field in value.items() if name != "dict"}
            return getattr(margen, value["dict"])(**fields)
        if "repeat" in value:
            return value["repeat"] * value["times"]
        if "utf16" in value:
            return "".join(chr(unit) for unit in value["utf16"])
    return value


def snake(name):
    return re.sub(r"(?<!^)(?=[A-Z])", "_", name).lower()


def make_listener(ctx, actions):
    """A callback for margen.EventListener that does what the actions say (bindings/conformance/README.md)."""

    def callback(event):
        for action in actions:
            if "log" in action:
                kind = action["log"]
                if kind == "type":
                    ctx.log.append(event.type_)
                elif kind == "currentTargetIs":
                    ctx.log.append(event.current_target == ctx.vars[action["var"]])
                elif kind == "eventClass":
                    ctx.log.append(type(event).__name__)
                elif kind == "text":
                    ctx.log.append(action["text"])
            elif "keep" in action:
                ctx.vars[action["keep"]] = event
            elif "throw" in action:
                raise RuntimeError(action["throw"])
            elif "appendChild" in action:
                target = margen.Node.downcast(event.current_target)
                target.append_child(ctx.vars[action["document"]].create_element(action["appendChild"]))

    ctx.callbacks.append(weakref.ref(callback))
    return margen.EventListener(callback)


def drop_on_another_thread(ctx, name):
    holder = [ctx.vars.pop(name)]

    def drop():
        holder.clear()
        gc.collect()

    worker = threading.Thread(target=drop)
    worker.start()
    worker.join()


def collect(ctx):
    gc.collect()


def event_listener_new(ctx, args):
    return make_listener(ctx, args[0])


# The operations of the suite. Each takes the context, the receiver (None for those without one) and the resolved
# arguments.
OPERATIONS = {
    # A new, empty HTML document: the one a window without content holds (the window itself is dropped at once).
    "Document.new": lambda ctx, on, a: margen.Window().document,
    "Document.createElement": lambda ctx, on, a: on.create_element(*a),
    "Node.nodeName": lambda ctx, on, a: on.node_name,
    "Node.firstChild": lambda ctx, on, a: on.first_child,
    "Node.hasChildNodes": lambda ctx, on, a: on.has_child_nodes(),
    "Node.appendChild": lambda ctx, on, a: on.append_child(*a),
    "Element.tagName": lambda ctx, on, a: on.tag_name,
    "Element.id": lambda ctx, on, a: on.id,
    "Element.setId": lambda ctx, on, a: setattr(on, "id", a[0]),
    "Element.getAttribute": lambda ctx, on, a: on.get_attribute(*a),
    "Element.setAttribute": lambda ctx, on, a: on.set_attribute(*a),
    "Element.classList": lambda ctx, on, a: on.class_list,
    "DOMTokenList.add": lambda ctx, on, a: on.add(*a),
    "DOMTokenList.value": lambda ctx, on, a: on.value,
    "DOMTokenList.length": lambda ctx, on, a: on.length,
    "EventTarget.addEventListener": lambda ctx, on, a: on.add_event_listener(*a),
    "EventTarget.dispatchEvent": lambda ctx, on, a: on.dispatch_event(*a),
    "Event.new": lambda ctx, on, a: margen.Event(*a),
    "Event.type": lambda ctx, on, a: on.type_,
    "Event.bubbles": lambda ctx, on, a: on.bubbles,
    "Event.currentTarget": lambda ctx, on, a: on.current_target,
    "EventListener.new": lambda ctx, on, a: make_listener(ctx, a[0]),
    "Node.downcast": lambda ctx, on, a: margen.Node.downcast(*a),
    "Element.downcast": lambda ctx, on, a: margen.Element.downcast(*a),
    "Document.downcast": lambda ctx, on, a: margen.Document.downcast(*a),
    "sameObject": lambda ctx, on, a: on == a[0],
    "isA": lambda ctx, on, a: isinstance(on, getattr(margen, a[0])),
    "dropOnOtherThread": None,   # takes a variable name: handled by the interpreter
    "release": None,
    "liveObjects": lambda ctx, on, a: live_objects(),
    "liveStrings": lambda ctx, on, a: _td.margen_testing_live_strings(),
    "liveCallbacks": lambda ctx, on, a: sum(1 for ref in ctx.callbacks if ref() is not None),
    "pendingReleases": lambda ctx, on, a: _td.margen_testing_pending_releases(),
    "wrongThreadCalls": lambda ctx, on, a: _td.margen_testing_wrong_thread_calls(),
    "drainReleaseQueue": lambda ctx, on, a: margen.drain_release_queue(),
    "collect": lambda ctx, on, a: collect(ctx),
    "abiVersion": lambda ctx, on, a: margen.ABI_VERSION,
    "log": lambda ctx, on, a: list(ctx.log),
    "reportedErrors": lambda ctx, on, a: re.findall(r"^RuntimeError: (.*)$", ctx.stderr.getvalue(), re.M),
}
# Operations whose result is a count that settles after garbage collection.
SETTLES = {"liveObjects", "liveCallbacks"}


def describe_error(error):
    """What the suite compares of a failure: kind, code, name and message."""
    if isinstance(error, margen.DomException):
        # The library's own TypeError is both a DomException and a TypeError: the suite calls it a DomException.
        return {"kind": "DomException", "code": error.code, "name": error.name, "message": error.message}
    if isinstance(error, TypeError):
        return {"kind": "TypeError", "message": str(error)}
    raise error


def matches(actual, expected, ctx):
    if isinstance(expected, dict) and "same" in expected:
        return actual == ctx.vars[expected["same"]]
    if isinstance(expected, dict) and ("startsWith" in expected or "endsWith" in expected):
        return (
            isinstance(actual, str)
            and actual.startswith(expected.get("startsWith", ""))
            and actual.endswith(expected.get("endsWith", ""))
        )
    expected = resolve(ctx, expected)
    return type(actual) is type(expected) and actual == expected or (actual is None and expected is None)


def run_step(ctx, step):
    op = step["op"]
    if op == "release":
        del ctx.vars[step["var"]]
        gc.collect()
        return
    if op == "dropOnOtherThread":
        drop_on_another_thread(ctx, step["var"])
        return
    function = OPERATIONS[op]
    receiver = ctx.vars[step["on"]] if "on" in step else None
    args = [resolve(ctx, arg) for arg in step.get("args", [])]
    if op == "EventListener.new":
        args = [step["args"][0]]
    if "throws" in step:
        try:
            function(ctx, receiver, args)
        except Exception as error:   # noqa: BLE001 - whatever the binding raised is what is compared
            actual = describe_error(error)
            for key, want in step["throws"].items():
                assert actual.get(key) == want, f"{op}: the error's {key} is {actual.get(key)!r}, expected {want!r}"
            return
        raise AssertionError(f"{op} did not fail")
    if op in SETTLES and "is" in step:
        result = function(ctx, receiver, args)
        for _ in range(100):
            if result == step["is"]:
                break
            gc.collect()
            result = function(ctx, receiver, args)
    else:
        result = function(ctx, receiver, args)
    if "is" in step:
        assert matches(result, step["is"], ctx), f"{op}: got {result!r}, expected {step['is']!r}"
    if "as" in step:
        ctx.vars[step["as"]] = result


def run_case(case):
    """Runs one case. Raises when a step does not do what the case says."""
    ctx = Context()
    assert live_objects() == 0, "objects left over from an earlier case"
    saved_stderr = sys.stderr
    sys.stderr = ctx.stderr
    try:
        for index, step in enumerate(case["steps"]):
            try:
                run_step(ctx, step)
            except AssertionError as error:
                raise AssertionError(f"step {index + 1} ({json.dumps(step)}): {error}") from None
        ctx.vars.clear()
        for _ in range(100):
            gc.collect()
            if live_objects() == 0:
                break
        assert live_objects() == 0, f"{live_objects()} engine objects leaked"
        assert _td.margen_testing_live_strings() == 0, "strings leaked"
        assert _td.margen_testing_wrong_thread_calls() == 0, "calls were made off the document thread"
    finally:
        sys.stderr = saved_stderr
        ctx.vars.clear()
        gc.collect()


class ConformanceTests(unittest.TestCase):
    results = []

    @classmethod
    def setUpClass(cls):
        margen.load()

    @classmethod
    def tearDownClass(cls):
        default = HERE.parent / "build" / "conformance.txt"
        report = Path(os.environ.get("MARGEN_CONFORMANCE_REPORT", default))
        report.parent.mkdir(parents=True, exist_ok=True)
        report.write_text("".join(line + "\n" for line in cls.results), encoding="utf-8")

    def test_every_case(self):
        for case in CASES["cases"]:
            with self.subTest(case=case["id"]):
                if LANGUAGE in case.get("notApplicable", {}):
                    self.results.append(f"na {case['id']} {case['notApplicable'][LANGUAGE]}")
                    continue
                try:
                    run_case(case)
                except Exception as error:   # noqa: BLE001
                    self.results.append(f"not ok {case['id']} {str(error).splitlines()[0] if str(error) else type(error).__name__}")
                    raise
                self.results.append(f"ok {case['id']}")


if __name__ == "__main__":
    unittest.main()
