# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""The Python trace replayer (docs/TESTING.md, "One test suite, five languages").

It replays, through the public API of the `margen` package (`element.set_attribute(name, value)`,
`document.create_element("p")`, exceptions as `margen.DomException`), the web API calls a WPT page made when it ran under
Bun. scripts/verify/wpt-bun/replay.py sends one step per line on standard input, as JSON, and reads one answer per line;
the protocol is the C replayer's (bindings/c/tests/replay/replay.c).

Which Python member a step is: the package's classes are generated from a binding spec
(bindings/templates/sample-dom.json), which names, for every member, the C function it calls. This replayer reads the
same spec, so a C function maps to the member generated for it: `margen_element_set_attribute` is
`Element.set_attribute`, a getter is a property read, a setter a property assignment. A function the spec does not have
is answered "not in the Python API". Nothing here calls a C function.

Identity: Python wrappers are equal when they hold the same object (docs/BINDINGS.md, section 12), so an object returned
twice gets the same number exactly when the two wrappers compare equal.

Run with the package on the path and the library named: PYTHONPATH=bindings/python/src MARGEN_LIBRARY=... python3
bindings/python/tests/replay/replay.py
"""
import json
import math
import os
import sys

import margen

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", ".."))
SPEC = os.path.join(ROOT, "bindings", "templates", "sample-dom.json")


class NotInApi(Exception):
    pass


def load_spec():
    with open(SPEC, encoding="utf-8") as f:
        spec = json.load(f)
    members = {}
    for iface in spec["interfaces"]:
        cls = getattr(margen, iface["name"]["idl"], None) or getattr(margen, iface["name"]["pascal"], None)
        if cls is None:
            continue
        for m in iface["members"]:
            members[m["c_name"]] = (cls, m["kind"], m["name"]["py"], m["params"], m.get("returns"))
        if iface.get("constructor"):
            ctor = iface["constructor"]
            members[ctor["c_name"]] = (cls, "constructor", None, ctor["params"], {"kind": "handle"})
    dicts = {d["c"]: d for d in spec.get("dictionaries", [])}
    unions = {u["c"]: u for u in spec.get("unions", [])}
    return members, dicts, unions


MEMBERS, DICTS, UNIONS = load_spec()

# ---- Objects ---------------------------------------------------------------------------------------------------------

objects = []          # number -> wrapper (kept until the replayer exits, as a page keeps its objects)
numbers = {}          # wrapper -> number; wrappers hash and compare by the object they hold


def number_of(wrapper):
    if wrapper is None:
        return None
    n = numbers.get(wrapper)
    if n is None:
        n = len(objects)
        objects.append(wrapper)
        numbers[wrapper] = n
    return {"o": n}


def object_as(v, cls):
    """The wrapper numbered in `v`, as a `cls` (the package's own downcast when it was returned as a base class)."""
    if v is None:
        return None
    wrapper = objects[v["o"]]
    if cls is not None and not isinstance(wrapper, cls):
        cast = getattr(cls, "downcast", None)
        if cast is None:
            raise NotInApi("Python: cannot use a %s as a %s" % (type(wrapper).__name__, cls.__name__))
        wrapper = cast(wrapper)
    return wrapper


def number(v):
    if isinstance(v, str):
        return {"NaN": math.nan, "Infinity": math.inf, "-Infinity": -math.inf, "-0": -0.0}[v]
    return v


def json_number(v):
    if isinstance(v, bool) or v is None:
        return v
    if isinstance(v, float):
        if math.isnan(v):
            return "NaN"
        if math.isinf(v):
            return "Infinity" if v > 0 else "-Infinity"
        if v == 0 and math.copysign(1, v) < 0:
            return "-0"
    return v


# ---- Arguments and results -------------------------------------------------------------------------------------------

def py_type(t):
    iface = t.get("interface")
    return getattr(margen, iface, None) if iface else None


def to_python(t, v):
    kind = t["kind"]
    if v is None:
        return None
    if kind in ("handle", "nullable_handle"):
        return object_as(v, py_type(t))
    if kind in ("string", "nullable_string"):
        return v
    if kind == "str_slice":
        return list(v)
    if kind == "dict":
        return to_dict(t["c"], v)
    if kind == "union":
        union = UNIONS.get(t["c"])
        if union is None:
            raise NotInApi("Python: union %s" % t["c"])
        member = [m for m in union["members"] if m["tag_value"] == v["u"]]
        if not member:
            raise NotInApi("Python: union member %s" % v["u"])
        return to_python(member[0]["type"], v["v"])
    if kind == "bool":
        return bool(v)
    if kind in ("f32", "f64"):
        return float(number(v))
    return int(number(v))


def to_dict(c, v):
    d = DICTS.get(c)
    if d is None:
        raise NotInApi("Python: dictionary %s" % c)
    cls = getattr(margen, d["name"]["pascal"])
    values = {}
    for f in d["fields"]:
        if f["c_field"] in v:
            values[f["name"]["py"]] = to_python(f["type"], v[f["c_field"]])
    return cls(**values)


def from_python(t, value):
    kind = t["kind"] if t else None
    if value is None:
        return None
    if kind in ("handle", "nullable_handle"):
        return number_of(value)
    return json_number(value)


# ---- Callbacks -------------------------------------------------------------------------------------------------------

returned = [0]


def call_back(callback_id, args):
    sys.stdout.write(json.dumps({"cb": callback_id, "args": args}, ensure_ascii=False) + "\n")
    sys.stdout.flush()
    serve(inside_callback=True)
    return returned[0]


# ---- Steps -----------------------------------------------------------------------------------------------------------

window = [None]


def run(step):
    op = step["op"]
    if op == "window":
        engines = [margen.Style()] if step.get("style") else []
        window[0] = margen.Window(html=step.get("html"), base_url=step.get("url"), content_type=step.get("type"),
                                  width=int(step.get("width") or 0), height=int(step.get("height") or 0),
                                  engines=engines)
        return number_of(window[0].document)
    if op == "computed_style":
        raise NotInApi("Python: Window has no get_computed_style")
    if op == "listener":
        callback_id = step["cb"]
        return number_of(margen.EventListener(lambda event: call_back(callback_id, [number_of(event)])))
    if op == "filter":
        raise NotInApi("Python: no NodeFilter")
    if op == "deliver":
        raise NotInApi("Python: no MutationObserver")
    if op != "call":
        raise NotInApi("unknown step")
    fn = step["fn"]
    found = MEMBERS.get(fn)
    if found is None:
        raise NotInApi("Python: not in the Python API")
    cls, kind, name, params, returns = found
    args = step["args"]
    if kind == "constructor":
        if len(args) != len(params):
            raise NotInApi("Python: the constructor takes %d arguments, the C function %d" % (len(params), len(args)))
        values = [to_python(p["type"], a) for p, a in zip(params, args)]
        return number_of(cls(*values))
    receiver = object_as(args[0], cls)
    rest = args[1:]
    if kind == "getter":
        return from_python(returns, getattr(receiver, name))
    if kind == "setter":
        setattr(receiver, name, to_python(params[0]["type"], rest[0]))
        return None
    values = []
    for p, a in zip(params, rest):
        if p.get("variadic"):
            values += [to_python({"kind": "string"}, x) for x in (a or [])]
        else:
            values.append(to_python(p["type"], a))
    return from_python(returns, getattr(receiver, name)(*values))


def serve(inside_callback=False):
    for line in sys.stdin:
        step = json.loads(line)
        op = step.get("op")
        if op == "return":
            returned[0] = step.get("value", 0)
            if inside_callback:
                return
            continue
        if op == "end":
            return
        try:
            answer = {"r": run(step)}
        except margen.DomException as e:
            answer = {"x": {"name": e.name}}
        except NotInApi as e:
            answer = {"skip": str(e)}
        except Exception as e:   # noqa: BLE001  (a failure of the replayer itself, reported as such)
            answer = {"err": "%s: %s" % (type(e).__name__, e)}
        sys.stdout.write(json.dumps(answer, ensure_ascii=False) + "\n")
        sys.stdout.flush()


if __name__ == "__main__":
    sys.stdin.reconfigure(encoding="utf-8", errors="surrogateescape")
    sys.stdout.reconfigure(encoding="utf-8", errors="surrogatepass")
    serve()
