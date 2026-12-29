"""Runs the shared web suite (bindings/conformance/web-cases.json) through the Python package, against the real engine.

The suite's operations are the web API's own members (`Element.querySelector`), so this runner has no list of them: it
finds each by the name the package promises. The result of every case is written to the file named by
MARGEN_WEB_CONFORMANCE_REPORT (default: build/web-conformance.txt), which bindings/conformance/check.py reads.
"""

import json
import os
import re
import sys
import unittest
from datetime import datetime, timezone
from pathlib import Path

from test_dom import live_objects, margen
from margen import web

BINDINGS = Path(__file__).resolve().parents[2]
SUITE = json.loads((BINDINGS / "conformance" / "web-cases.json").read_text(encoding="utf-8"))
REPORT = Path(os.environ.get("MARGEN_WEB_CONFORMANCE_REPORT", BINDINGS / "python" / "build" / "web-conformance.txt"))


def python_name(name):
    """`innerHTML` is `inner_html` in Python."""
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])", "_", name).lower()


def make_window():
    init = SUITE["window"]
    return margen.Window(html=init["html"], base_url=init["baseURL"], width=init["width"], height=init["height"],
                         engines=[getattr(margen, name)() for name in init["engines"]])


#: What the callbacks wrote since the last "log" step.
logged = []


def make_callback(suite, variables):
    """A callback of the suite: conformance/README.md says what it writes. It finds the window in `variables`, which the
    case empties: a callback that held the window would keep it, because the window's document holds the callback."""
    def callback(what, *_):
        name = suite["callback"]
        line = [name, *(record.type for record in what)] if isinstance(what, list) else [name, what.type]
        if suite.get("path"):
            line += [getattr(target, "node_name", "window") for target in what.composed_path()]
        if suite.get("runsTasks"):
            try:
                variables["$window"].run_tasks()
                line.append("ran")
            except margen.DOMException as error:
                line.append(error.name)
        logged.append(" ".join(line))
        if suite.get("fails"):
            raise RuntimeError(name)
    return callback


def value_maker(variables):
    """The function that makes the value a case writes: a `$variable`, a callback, a dictionary, a date, a list."""
    def value(v):
        if isinstance(v, dict) and "callback" in v:
            return make_callback(v, variables)
        if isinstance(v, dict) and "date" in v:
            return datetime.fromtimestamp(v["date"] / 1000, timezone.utc)
        if isinstance(v, list):
            return [value(item) for item in v]
        if isinstance(v, dict):
            return {python_name(name): value(member) for name, member in v["dict"].items()}
        return variables[v] if isinstance(v, str) and v.startswith("$") else v

    return value


def call(function, args, value):
    """Calls a member with the arguments of a case. Options are keyword arguments in Python (docs/BINDINGS.md)."""
    options = {}
    if args and isinstance(args[-1], dict) and "dict" in args[-1]:
        *args, last = args
        options = value(last)
    return function(*map(value, args), **options)


def carry_out(step, variables):
    value = value_maker(variables)
    if step["op"] == "log":
        lines = logged[:]
        logged.clear()
        return lines

    interface, _, member = step["op"].rpartition(".")
    args = step.get("args", [])
    if member == "downcast":
        return getattr(margen, args[0]).downcast(variables[step["on"]])
    if member == "new":
        return call(getattr(margen, interface), args, value)
    owner = variables[step["on"]] if "on" in step else getattr(margen, interface)
    name = python_name(member)
    if "set" in step:
        return setattr(owner, name, value(step["set"]))
    found = getattr(owner, name)
    return call(found, args, value) if callable(found) else found


def run_step(step, variables):
    if "throws" in step:
        try:
            carry_out(step, variables)
        except margen.DOMException as error:
            for key, wanted in step["throws"].items():
                if getattr(error, key) != wanted:
                    raise AssertionError(f"the error's {key} is {getattr(error, key)!r}, expected {wanted!r}") from error
            return
        raise AssertionError("it did not fail")
    result = carry_out(step, variables)
    if "is" in step:
        wanted = value_maker(variables)(step["is"])
        # An object of the engine is one object of Python, so `==` compares identity.
        # A double is a float, which JSON does not tell from an int.
        if type(result) is float and type(wanted) is int:
            wanted = float(wanted)
        if result != wanted or type(result) is not type(wanted):
            raise AssertionError(f"got {result!r}, expected {wanted!r}")
    if "as" in step:
        if result is None:
            raise AssertionError("got None, expected an object")
        variables[step["as"]] = result


def run_case(case):
    before = live_objects()
    logged.clear()
    window = make_window()
    variables = {"$window": window, "$document": window.document}
    for index, step in enumerate(case["steps"]):
        try:
            run_step(step, variables)
        except Exception as error:
            raise AssertionError(f"step {index + 1} {step['op']}: {error}") from error
    variables.clear()
    del window
    left = live_objects() - before
    if left and "leavesBehind" not in case:
        raise AssertionError(f"{left} engine objects leaked")
    if not left and "leavesBehind" in case:
        raise AssertionError("it leaves nothing behind any more: remove leavesBehind from the case")


@unittest.skipUnless(web._c.find("margen_document_query_selector") is not None, "needs the real library: set MARGEN_LIBRARY to libmargen")
class WebSuite(unittest.TestCase):
    def setUp(self):
        self.addCleanup(setattr, sys, "unraisablehook", sys.unraisablehook)
        sys.unraisablehook = lambda error: logged.append(f"reported {error.exc_value}")

    def test_suite(self):
        lines = []
        for case in SUITE["cases"]:
            with self.subTest(case["id"]):
                try:
                    run_case(case)
                    lines.append(f"ok {case['id']}")
                except AssertionError as error:
                    lines.append(f"not ok {case['id']} {error}")
                    raise
        REPORT.parent.mkdir(parents=True, exist_ok=True)
        REPORT.write_text("\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    unittest.main()
