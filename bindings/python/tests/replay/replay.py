# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""The Python trace replayer (docs/TESTING.md, "One test suite, five languages").

It replays, through the public API of the `margen` package (`element.set_attribute(name, value)`,
`document.create_element("p")`, exceptions as `margen.DOMException`), the web API calls a WPT page made when it ran under
Bun. scripts/verify/wpt-bun/replay.py sends one step per line on standard input, as JSON, and reads one answer per line;
the protocol is the C replayer's (bindings/c/tests/replay/replay.c).

A step names the C function that Bun called. Which Python member that is comes from the description of the API that
margen-bindgen writes, crates/margen/webapi/api.json: `margen_element_set_attribute` is `Element.setAttribute` there, and
`Element.set_attribute` in Python. Nothing here calls a C function, and nothing here is written per member: a member the
package does not have, or has with another shape, fails.

Identity: an object has one Python wrapper, so an object returned twice must be the same Python object; the replayer
answers {"unequal": ...} when it is not, which replay.py reports as a difference.

Run with the package on the path and the library named: PYTHONPATH=bindings/python/src MARGEN_LIBRARY=... python3
bindings/python/tests/replay/replay.py
"""
import inspect
import json
import keyword
import math
import os
import re
import sys

import margen
from margen import _runtime

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", ".."))
with open(os.path.join(ROOT, "crates", "margen", "webapi", "api.json"), encoding="utf-8") as f:
    API = json.load(f)
UNIONS = {union["name"]: union for union in API["unions"]}
DICTIONARIES = {dictionary["name"]: dictionary for dictionary in API["dictionaries"]}
ENUMS = {enum["name"]: enum["values"] for enum in API["enums"]}
FUNCTIONS = {f["c"]: (interface["name"], f) for interface in API["interfaces"] for f in interface["functions"]}


class NotInApi(Exception):
    """The Python API has no way to make this call."""


class Difference(Exception):
    """The replayer cannot go on as the page did: Python gave it another kind of object, or takes other arguments."""


def python_name(name):
    """The package's name for a web name (docs/BINDINGS.md): `innerHTML` is `inner_html`, `is` is `is_`."""
    if name == "toString":
        return "__str__"
    name = name.replace("BBox", "Bbox")   # `getBBox` is `get_bbox`: a bounding box is one word
    name = re.sub(r"([A-Za-z])([0-9]+[A-Z])", r"\1_\2", name)   # `is2D` is `is_2d`
    name = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", name)
    name = re.sub(r"([a-z])([A-Z])", r"\1_\2", name).lower()
    return name + "_" if keyword.iskeyword(name) else name


def class_of(interface):
    cls = getattr(margen, interface, None)
    if cls is None:
        raise NotInApi("Python: no class %s" % interface)
    return cls


# ---- Objects ---------------------------------------------------------------------------------------------------------

objects = []          # number -> wrapper or listener (kept until the replayer exits, as a page keeps its objects)
numbers = {}          # wrapper -> number


def number_of(wrapper):
    if wrapper is None:
        return None
    n = numbers.get(wrapper)
    if n is None:
        n = len(objects)
        objects.append(wrapper)
        numbers[wrapper] = n
    elif objects[n] is not wrapper:
        return {"unequal": "the object has a second wrapper"}
    return {"o": n}


def object_as(v, interface):
    """The object numbered in `v`, which Bun used as an `interface`: its wrapper must be of that class already."""
    if v is None:
        return None
    wrapper = objects[v["o"]]
    if not isinstance(wrapper, class_of(interface)):
        raise Difference("a %s where Bun has a %s" % (type(wrapper).__name__, interface))
    return wrapper


def number(v):
    if isinstance(v, str):
        return {"NaN": math.nan, "Infinity": math.inf, "-Infinity": -math.inf, "-0": -0.0}[v]
    return v


def json_number(v):
    if isinstance(v, float):
        if math.isnan(v):
            return "NaN"
        if math.isinf(v):
            return "Infinity" if v > 0 else "-Infinity"
        if v == 0 and math.copysign(1, v) < 0:
            return "-0"
    return v


# ---- Arguments and results -------------------------------------------------------------------------------------------

# What C has in a struct's member that nothing was written to.
UNSET = {"bool": False, "string": "", "u16": 0, "i32": 0, "u32": 0, "f32": 0.0, "f64": 0.0}


def to_python(t, v):
    """The Python value for the argument `v` of the type `t` (api.json)."""
    kind = t["kind"]
    if kind == "dictionary":
        return to_keyframe(v) if t["name"] == "Keyframe" else to_dictionary(t["name"], v)
    if v is None:
        return None
    if kind == "interface":
        return object_as(v, t["name"])
    if kind == "callback_interface":
        return objects[v["o"]]
    if kind == "callback":
        return mutation_callback(v["callback"])
    if kind == "string":
        return v
    if kind == "enum":
        return ENUMS[t["name"]][v]
    if kind == "sequence":
        return [to_python(t["of"], x) for x in v]
    if kind == "union":
        return to_python(UNIONS[t["name"]]["members"][v["u"]]["type"], v["v"])
    if kind == "bool":
        return bool(v)
    if kind in ("f32", "f64"):
        return float(number(v))
    return int(number(v))


def to_keyframe(v):
    """A keyframe as Python writes one, `{"offset": 0, "margin-left": "1px"}`, for the C function's list of properties."""
    keyframe = to_dictionary("Keyframe", v)
    for declaration in keyframe.pop("properties", None) or []:
        name = declaration["name"]
        keyframe["css_offset" if name == "offset" else name] = declaration["value"]
    return keyframe


def from_keyframe(keyframe):
    """A keyframe that Python returned, with the properties in a list as in C. Vendor prefixes have no dash in Python."""
    own = ("offset", "computed_offset", "easing", "composite")
    properties = []
    for key, value in keyframe.items():
        if key in own:
            continue
        name = key if key.startswith("--") else {"css_offset": "offset", "css_float": "float"}.get(key, key.replace("_", "-"))
        properties.append({"name": "-" + name if name.startswith("webkit-") else name, "value": value})
    return {**{key: keyframe.get(key) for key in own}, "properties": properties}


def to_dictionary(name, v):
    """The dictionary that gives the C function what the trace says it got, whose members have their C names there.

    A trace is of calls into C, where a member that nothing was written to has a value all the same: false, 0 or the null
    string, which the engine reads as the empty one. The page's test layer lets a required member be left out like this.
    Python does not (it raises TypeError, as a browser does), so here such a member is given with the value that C had.
    A required object or enumeration has no such value. It stays out, and Python's TypeError is compared with the
    engine's.
    """
    fields = DICTIONARIES[name]["fields"]
    if v is None and not any(field["required"] for field in fields):
        return None
    v = v or {}
    result = {}
    for field in fields:
        given, value = field["c"] in v, v.get(field["c"])
        kind = field["type"]["kind"]
        if value is None and (field["required"] or (given and field["default"] not in (None, "null"))) and kind in UNSET:
            result[python_name(field["name"])] = UNSET[kind]
        elif given:
            result[python_name(field["name"])] = to_python(field["type"], value)
    return result


def from_python(t, value):
    """The answer for the result `value` of the type `t`."""
    if value is None or t is None:
        return None
    kind = t["kind"]
    if kind in ("interface", "callback_interface"):
        return number_of(value)
    if kind == "sequence":
        return [from_python(t["of"], x) for x in value]
    if kind == "union":
        members = UNIONS[t["name"]]["members"]
        for tag, member in enumerate(members):
            if is_member(member["type"], value):
                return {"u": tag, "v": from_python(member["type"], value)}
        raise Difference("a %s, which is no member of %s" % (type(value).__name__, t["name"]))
    if kind == "dictionary":
        value = from_keyframe(value) if t["name"] == "ComputedKeyframe" else value
        return {field["c"]: from_python(field["type"], value.get(python_name(field["name"])))
                for field in DICTIONARIES[t["name"]]["fields"]}
    if kind == "enum":
        return ENUMS[t["name"]].index(value)
    return json_number(value)


def is_member(t, value):
    """Is `value` what Python gives for the union member of the type `t`?"""
    kind = t["kind"]
    if kind == "interface":
        return isinstance(value, class_of(t["name"]))
    if kind in ("string", "enum"):
        return isinstance(value, str)
    if kind == "bool":
        return isinstance(value, bool)
    if kind == "sequence":
        return isinstance(value, list)
    return isinstance(value, (int, float)) and not isinstance(value, bool)


# ---- Callbacks -------------------------------------------------------------------------------------------------------

returned = [0]


def call_back(callback_id, args):
    """Tells replay.py that the engine called a callback, and makes the calls the page made inside it."""
    write({"cb": callback_id, "args": args})
    serve(inside_callback=True)
    return returned[0]


def mutation_callback(callback_id):
    def callback(records, observer):
        call_back(callback_id, [[number_of(record) for record in records], number_of(observer)])

    return callback


# ---- Steps -----------------------------------------------------------------------------------------------------------

window = [None]
ENGINES = [("style", margen.Style), ("layout", margen.Layout), ("animations", margen.Animations)]


class Member:
    """How Python spells a call of one C function."""

    def __init__(self, fn):
        found = FUNCTIONS.get(fn)
        if found is None:
            raise NotInApi("Python: not in the Python API")
        self.interface, self.function = found
        self.kind = self.function["kind"]
        self.static = self.function["static"] and self.kind != "constructor"
        self.types = [p["type"] for p in self.function["params"]]
        self.variadic = any(p["variadic"] for p in self.function["params"])
        self.returns = self.function["returns"]
        self.name = python_name(self.function["name"])
        cls = class_of(self.interface)
        if self.kind == "constructor":
            self.callee = cls
            signature = inspect.signature(cls.__new__)
        else:
            self.callee = inspect.getattr_static(cls, self.name, None)
            if self.callee is None:
                raise NotInApi("Python: %s has no %s" % (self.interface, self.name))
            if self.kind in ("getter", "setter"):
                return
            self.callee = getattr(cls, self.name)
            signature = inspect.signature(self.callee)
        # An options dictionary at the end is given as keyword arguments (docs/BINDINGS.md).
        self.keywords = any(p.kind is p.VAR_KEYWORD for p in signature.parameters.values())

    def call(self, args):
        """Makes the call with the arguments of the C function, self or the document first, and returns the answer."""
        if self.name == "value_as_date":   # a `datetime` in Python, which has no moment for JavaScript's invalid Date
            owner = object_as(args[0], self.interface)
            if self.kind == "getter":
                return json_number(_runtime.milliseconds_of(owner.value_as_date))
            if args[1] == "NaN":
                raise NotInApi("Python: a datetime is always a moment")
            owner.value_as_date = _runtime.date_of(args[1])
            return None
        if self.kind == "getter":
            return from_python(self.returns, getattr(object_as(args[0], self.interface), self.name))
        if self.kind == "setter":
            setattr(object_as(args[0], self.interface), self.name, to_python(self.types[0], args[1]))
            return None
        first = []
        if self.kind == "operation" and not self.static:
            first, args = [object_as(args[0], self.interface)], args[1:]
        elif self.function["document"]:
            first, args = [object_as(args[0], "Document")], args[1:]
        if len(args) != len(self.types):
            raise Difference("%d arguments where the member has %d" % (len(args), len(self.types)))
        values = [to_python(t, a) for t, a in zip(self.types, args)]
        options = {}
        if self.keywords and (values[-1] is None or isinstance(values[-1], dict)):   # not a number: `animate(keyframes, 100)`
            options = values.pop() or {}
        if self.variadic:
            values += values.pop() or []
        return from_python(self.returns or self.constructed(), self.callee(*first, *values, **options))

    def constructed(self):
        return {"kind": "interface", "name": self.interface} if self.kind == "constructor" else None


members = {}   # C function -> Member


def run(step):
    op = step["op"]
    if op == "call":
        fn = step["fn"]
        member = members.get(fn)
        if member is None:
            member = members[fn] = Member(fn)
        return member.call(step["args"])
    if op == "window":
        window[0] = margen.Window(html=step.get("html"), base_url=step.get("url"), content_type=step.get("type"),
                                  width=int(step.get("width") or 0), height=int(step.get("height") or 0),
                                  engines=[engine() for key, engine in ENGINES if step.get(key)])
        return number_of(window[0].document)
    if op == "computed_style":
        element, pseudo_element = step["args"]
        return number_of(window[0].get_computed_style(object_as(element, "Element"), pseudo_element))
    if op == "match_media":
        return number_of(window[0].match_media(*step["args"]))
    if op == "advance":
        window[0].advance(step["ms"])
        return None
    if op in ("listener", "filter"):
        # An EventListener or a NodeFilter is a function in Python. It is numbered like an object, because the page gives
        # the same one to several calls.
        callback_id = step["cb"]
        return number_of(lambda argument: call_back(callback_id, [number_of(argument)]))
    if op == "run_tasks":
        return window[0].run_tasks()
    raise NotInApi("unknown step")


def write(answer):
    sys.stdout.write(json.dumps(answer, ensure_ascii=False) + "\n")
    sys.stdout.flush()


def serve(inside_callback=False):
    for line in iter(sys.stdin.readline, ""):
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
        except margen.DOMException as e:
            answer = {"x": {"name": e.name}}
        except NotInApi as e:
            answer = {"skip": str(e)}
        except TypeError as e:
            # The package refused an argument before the call, where C has the engine refuse it: one TypeError to a program.
            answer = {"x": {"name": "TypeError", "message": str(e)}}
        except Exception as e:   # noqa: BLE001  (a failure of the replayer or of the package, reported as such)
            answer = {"err": "%s: %s" % (type(e).__name__, e)}
        write(answer)


if __name__ == "__main__":
    sys.stdin.reconfigure(encoding="utf-8", errors="surrogateescape")
    sys.stdout.reconfigure(encoding="utf-8", errors="surrogatepass")
    serve()
