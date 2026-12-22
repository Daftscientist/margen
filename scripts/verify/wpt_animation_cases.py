# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""The web-animations tests that margen_wpt runs, read from a WPT checkout without running a page's JavaScript.

wpt_cases.py reads the data that a test passes to a helper function. The animation-types tests of web-animations
(web-animations/animation-model/animation-types/) are different: their data is spread over two script files
(property-list.js says which properties have which animation type, property-types.js holds the tests of each type as
functions that call test() with the keyframes and the expected values written into them). To read them without a
JavaScript engine this module runs those two files with a small interpreter that understands only what they use
(literals, template strings, arrays, objects, functions and the statements `const`, `if`, `for ... of`, assignment and
calls), and replaces the browser objects with recorders: createElement() makes a record of the element, element.animate()
a record of the animation, testAnimationSamples() a record of the samples to check. Each test() call that ends with
samples becomes one case of kind "animate" (webkit/Source/Margen/wpt.cpp); a test that uses anything else (for example
assert_matrix_equals on a transform) is left out and counted, as wpt_cases.py counts the helper calls it cannot read.
"""
import math
import os
import re

ANIMATION_TYPES_DIR = "web-animations/animation-model/animation-types"


class Unsupported(Exception):
    """The script does something this interpreter does not model; the test that does it is left out."""


class _Undefined:
    def __repr__(self):
        return "undefined"


UNDEFINED = _Undefined()

# ---------------------------------------------------------------------------------------------------------------------
# Tokens

_IDENT = re.compile(r"[A-Za-z_$][\w$]*")
_NUMBER = re.compile(r"0[xX][0-9a-fA-F]+|(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?")
_OPERATORS = ["===", "!==", "...", "=>", "??", "&&", "||", "==", "!=", "<=", ">=", "**", "++", "--", "+=", "-=", "*=", "/="]
_ESCAPES = {"n": "\n", "t": "\t", "r": "\r", "b": "\b", "f": "\f", "v": "\v", "0": "\0"}


class Token:
    __slots__ = ("kind", "value", "pos")

    def __init__(self, kind, value, pos):
        self.kind, self.value, self.pos = kind, value, pos

    def __repr__(self):
        return "%s:%r" % (self.kind, self.value)


def _read_string(src, i):
    """The string literal at src[i] (a quote or a backtick). Returns (kind, value, next index): "str" with the text, or
    "template" with the list of its parts: text, or ("expr", source) for each ${...}."""
    quote = src[i]
    i += 1
    parts, text = [], []

    def flush():
        if text:
            parts.append("".join(text))
            text.clear()

    while i < len(src):
        c = src[i]
        if c == quote:
            flush()
            if quote != "`":
                return "str", "".join(p for p in parts if isinstance(p, str)), i + 1
            return "template", parts, i + 1
        if quote == "`" and src.startswith("${", i):
            flush()
            depth, j = 1, i + 2
            while j < len(src) and depth:
                if src[j] in "'\"`":
                    _, _, j = _read_string(src, j)
                    continue
                depth += src[j] == "{"
                depth -= src[j] == "}"
                j += 1
            parts.append(("expr", src[i + 2:j - 1]))
            i = j
            continue
        if c == "\\":
            i += 1
            e = src[i]
            if e in _ESCAPES and not (e == "0" and src[i + 1:i + 2].isdigit()):
                text.append(_ESCAPES[e])
                i += 1
            elif e == "x":
                text.append(chr(int(src[i + 1:i + 3], 16)))
                i += 3
            elif e == "u":
                if src[i + 1] == "{":
                    end = src.index("}", i)
                    text.append(chr(int(src[i + 2:end], 16)))
                    i = end + 1
                else:
                    text.append(chr(int(src[i + 1:i + 5], 16)))
                    i += 5
            elif e == "\n":
                i += 1
            else:
                text.append(e)
                i += 1
            continue
        text.append(c)
        i += 1
    raise Unsupported("unterminated string")


def tokenize(src):
    tokens, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        if c.isspace():
            i += 1
        elif src.startswith("//", i):
            j = src.find("\n", i)
            i = n if j < 0 else j + 1
        elif src.startswith("/*", i):
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
        elif c in "'\"`":
            kind, value, j = _read_string(src, i)
            tokens.append(Token(kind, value, i))
            i = j
        elif c.isdigit() or (c == "." and i + 1 < n and src[i + 1].isdigit()):
            m = _NUMBER.match(src, i)
            text = m.group(0)
            tokens.append(Token("num", float(int(text, 16)) if text[:2].lower() == "0x" else float(text), i))
            i = m.end()
        elif _IDENT.match(src, i):
            m = _IDENT.match(src, i)
            tokens.append(Token("ident", m.group(0), i))
            i = m.end()
        else:
            for op in _OPERATORS:
                if src.startswith(op, i):
                    tokens.append(Token("punct", op, i))
                    i += len(op)
                    break
            else:
                tokens.append(Token("punct", c, i))
                i += 1
    return tokens


# ---------------------------------------------------------------------------------------------------------------------
# Values

def js_string(value):
    """ToString of a value, as keyframe values and template substitutions are converted."""
    if isinstance(value, str):
        return value
    if value is True:
        return "true"
    if value is False:
        return "false"
    if value is None:
        return "null"
    if value is UNDEFINED:
        return "undefined"
    if isinstance(value, (int, float)):
        if value != value:
            return "NaN"
        if value in (math.inf, -math.inf):
            return "Infinity" if value > 0 else "-Infinity"
        if value == int(value) and abs(value) < 1e21:
            return str(int(value))
        text = repr(float(value))
        if "e" in text:
            mantissa, exponent = text.split("e")
            return "%se%s%d" % (mantissa.rstrip("0").rstrip(".") if "." in mantissa else mantissa,
                                "+" if int(exponent) > 0 else "-", abs(int(exponent)))
        return text
    if isinstance(value, list):
        return ",".join("" if v in (None, UNDEFINED) else js_string(v) for v in value)
    if isinstance(value, dict):
        return "[object Object]"
    raise Unsupported("string conversion of %r" % (value,))


def truthy(value):
    if value in (None, UNDEFINED, False, ""):
        return False
    if isinstance(value, float) and (value == 0 or value != value):
        return False
    return True


class Closure:
    """A function written in the script: its parameter names, its body's tokens and the scope it was written in."""

    def __init__(self, params, body, expression, scope, arrow):
        self.params, self.body, self.expression, self.scope, self.arrow = params, body, expression, scope, arrow


class Scope:
    def __init__(self, parent=None):
        self.vars, self.parent = {}, parent

    def lookup(self, name):
        scope = self
        while scope:
            if name in scope.vars:
                return scope.vars[name]
            scope = scope.parent
        raise Unsupported("unknown name %s" % name)

    def assign(self, name, value):
        scope = self
        while scope:
            if name in scope.vars:
                scope.vars[name] = value
                return
            scope = scope.parent
        raise Unsupported("assignment to unknown name %s" % name)


class Return(Exception):
    def __init__(self, value):
        self.value = value


# What the script's test elements, animations and effects are made into: steps that margen_wpt performs in order
# (webkit/Source/Margen/wpt.cpp, kind "program"). A value the script reads back from the engine (a timing member, the
# current time, a computed style) is a Sym, which only an assertion may use: it becomes a "check" step that compares
# what margen_wpt reads when it gets there.

class Sym:
    """A value read from the engine when the program runs: {what, var, field}."""

    def __init__(self, **read):
        self.read = read


class StyleRecorder:
    def __init__(self, test, element):
        self.test, self.element = test, element


class ElementRef:
    def __init__(self, test, var):
        self.test, self.var = test, var
        self.style = StyleRecorder(test, self)


class ComputedStyleRef:
    """getComputedStyle(element): reading a property gives a Sym."""

    def __init__(self, element):
        self.element = element


class AnimRef:
    """The Animation that element.animate() returns."""

    def __init__(self, test, var, element):
        self.test, self.var, self.element = test, var, element


class EffectRef:
    """animation.effect, or a KeyframeEffect made on its own."""

    def __init__(self, test, var):
        self.test, self.var = test, var


class TimingRef:
    """What effect.getTiming() or effect.getComputedTiming() returns: reading a member gives a Sym."""

    def __init__(self, var, computed):
        self.var, self.computed = var, computed


class TestRecord:
    """One call of test(): the steps its body made, in order."""

    def __init__(self):
        self.steps = []
        self.variables = 0
        self.expect_throw = None  # the error name while the function of assert_throws_js()/assert_throws_dom() runs
        self.engine_reads = 0  # checks that read the engine; a test without any proves nothing about it

    def new_var(self, prefix):
        self.variables += 1
        return "%s%d" % (prefix, self.variables)

    def add(self, step):
        self.steps.append(step)
        return step


def dashed(name):
    """The CSS property of an IDL attribute name (the web's camelCase form of it)."""
    if name == "cssFloat":
        return "float"
    if name.startswith("--") or "-" in name or name.lower() == name:
        return name
    out = re.sub(r"[A-Z]", lambda m: "-" + m.group(0).lower(), name)
    return "-" + out if out.startswith(("webkit-", "moz-")) else out


def host_keyframes(value):
    """The keyframes argument of animate() as the list of keyframes "process a keyframes argument" makes of it:
    [{offset?, easing?, composite?, properties: [[css name, value text], ...]}]. Values are strings, as the web converts them."""
    reserved = ("offset", "easing", "composite", "computedOffset")
    if value is None or value is UNDEFINED:
        return []
    if isinstance(value, list):
        out = []
        for frame in value:
            if not isinstance(frame, dict):
                raise Unsupported("keyframe that is not an object")
            keyframe = {"properties": []}
            for key, item in frame.items():
                if key == "offset":
                    if item is not None:
                        keyframe["offset"] = item
                elif key == "easing":
                    keyframe["easing"] = js_string(item)
                elif key == "composite":
                    keyframe["composite"] = js_string(item)
                elif key in reserved:
                    raise Unsupported("keyframe member " + key)
                elif isinstance(item, (list, dict)):
                    raise Unsupported("keyframe value that is not a single value")
                else:
                    keyframe["properties"].append([dashed(key), js_string(item)])
            out.append(keyframe)
        return out
    if isinstance(value, dict):
        easing = js_string(value["easing"]) if "easing" in value else None
        composite = js_string(value["composite"]) if "composite" in value else None
        offsets = value.get("offset", None)
        out = {}
        for key, item in value.items():
            if key in reserved:
                if key == "computedOffset":
                    raise Unsupported("computedOffset")
                continue
            values = item if isinstance(item, list) else [item]
            if isinstance(offsets, list):
                points = [None if o is None else o for o in offsets]
            elif offsets is not None:
                points = [offsets]
            else:
                points = []
            for index, v in enumerate(values):
                if isinstance(v, (list, dict)):
                    raise Unsupported("nested keyframe value")
                if index < len(points) and points[index] is not None:
                    offset = points[index]
                elif len(values) == 1:
                    offset = 1.0
                else:
                    offset = index / (len(values) - 1)
                frame = out.setdefault(offset, {"offset": offset, "properties": []})
                frame["properties"].append([dashed(key), js_string(v)])
        # The keyframes go to the engine in the order they were made, not sorted: the engine throws the TypeError of "not
        # loosely sorted by offset" ({opacity: [0, 1], offset: [1, 0]}), which sorting here would hide. Offsets that were
        # all computed from the number of values are the exception: properties with different numbers of values put their
        # keyframes in the dictionary one property after the other, and ordering those merges them as the web's keyframes.
        keyframes = list(out.values())
        if offsets is None:
            keyframes.sort(key=lambda f: f["offset"])
        if not keyframes and (easing is not None or composite is not None):
            # No property, so no keyframe: the web still parses the easing and the composite, and throws for a bad one
            # ({easing: "inherit"}). Keep them on a keyframe with no properties for the engine to check.
            keyframes = [{"properties": []}]
        for frame in keyframes:
            if easing is not None:
                frame["easing"] = easing
            if composite is not None:
                frame["composite"] = composite
        return keyframes
    raise Unsupported("keyframes argument")


def timing_dict(value):
    """The options of animate(): a number of milliseconds, or an object of timing members (and composite)."""
    if value is None or value is UNDEFINED:
        return {}, None
    if isinstance(value, float):
        return {"duration": value}, None
    if not isinstance(value, dict):
        raise Unsupported("options argument")
    timing, composite = {}, None
    for key, item in value.items():
        if key == "composite":
            composite = js_string(item)
        elif key in ("delay", "endDelay", "iterationStart", "iterations", "duration"):
            timing[key] = item
        elif key in ("fill", "direction", "easing"):
            timing[key] = js_string(item)
        elif key == "id":
            continue
        else:
            raise Unsupported("timing member " + key)
    return timing, composite


# ---------------------------------------------------------------------------------------------------------------------
# The interpreter

class Interpreter:
    def __init__(self):
        self.globals = Scope()
        self.current = None  # the TestRecord being filled while a test() body runs
        self.tests = []  # (name, TestRecord) of the test() calls that ran to the end, in order
        self.skipped = 0
        self._install()

    # -- the browser objects the scripts use

    def _install(self):
        g = self.globals.vars
        g.update({"undefined": UNDEFINED, "Infinity": math.inf, "NaN": math.nan, "true": True, "false": False,
                  "null": None, "MS_PER_SEC": 1000.0, "TIME_PRECISION": 0.0005,
                  "TypeError": "TypeError", "RangeError": "RangeError", "SyntaxError": "SyntaxError"})
        g["Math"] = {"PI": math.pi, "cos": math.cos, "sin": math.sin, "tan": math.tan, "sqrt": math.sqrt,
                     "abs": abs, "min": min, "max": max}
        g["test"] = self.native_test
        g["createElement"] = self.native_create_element
        g["createDiv"] = lambda t, doc=None: self.native_create_element(t, "div")
        g["createTestElement"] = self.native_create_test_element
        g["propertyToIDL"] = self.native_property_to_idl
        g["testAnimationSamples"] = lambda *a: self.native_samples(False, *a)
        g["testAnimationSamplesWithAnyOrder"] = lambda *a: self.native_samples(True, *a)
        g["assert_equals"] = lambda actual, expected, message=None: self.assert_compare(actual, expected, 0, False)
        g["assert_not_equals"] = lambda actual, expected, message=None: self.assert_compare(actual, expected, 0, True)
        g["assert_approx_equals"] = lambda actual, expected, tolerance, message=None: self.assert_compare(actual, expected, tolerance, False)
        # testcommon.js: times are compared at the precision of the API (TIME_PRECISION, twice that for assert_times_equal).
        g["assert_times_equal"] = lambda actual, expected, message=None: self.assert_compare(actual, expected, 0.001, False)
        g["assert_time_equals_literal"] = lambda actual, expected, message=None: self.assert_compare(actual, expected, 0.0005, False)
        g["assert_true"] = lambda actual, message=None: self.assert_compare(actual, True, 0, False)
        g["assert_false"] = lambda actual, message=None: self.assert_compare(actual, False, 0, False)
        g["getComputedStyle"] = lambda element, pseudo=None: self.computed_style(element, pseudo)
        g["assert_throws_js"] = lambda error, function, message=None: self.assert_throws(error, function)
        g["assert_throws_dom"] = lambda error, function, message=None: self.assert_throws(error, function)
        self.natives = set(g)

    def native_test(self, function, name, *rest):
        if not isinstance(function, Closure):
            raise Unsupported("test() without a function")
        title = js_string(name)
        record = TestRecord()
        previous, self.current = self.current, record
        try:
            self.call(function, [UNDEFINED])
            if not record.engine_reads:
                raise Unsupported("nothing read from the engine")
            self.tests.append((title, record))
        except Unsupported:
            self.skipped += 1
        finally:
            self.current = previous

    def test_record(self):
        if self.current is None:
            raise Unsupported("outside a test")
        return self.current

    def native_create_element(self, t, tag=None, doc=None):
        test = self.test_record()
        var = test.new_var("e")
        test.add({"op": "element", "var": var, "tag": "div" if tag in (None, UNDEFINED) else js_string(tag)})
        return ElementRef(test, var)

    def native_create_test_element(self, t, setup=None):
        if setup in (None, UNDEFINED):
            return self.native_create_element(t)
        return self.call(setup, [t])

    @staticmethod
    def native_property_to_idl(property):
        if property == "float":
            return "cssFloat"
        return re.sub(r"-[a-zA-Z]", lambda m: m.group(0)[1].upper(), property)

    @staticmethod
    def computed_style(element, pseudo):
        if not isinstance(element, ElementRef) or pseudo not in (None, UNDEFINED):
            raise Unsupported("getComputedStyle of something other than an element")
        return ComputedStyleRef(element)

    def native_samples(self, any_order, animation, idl_name, samples):
        if not isinstance(animation, AnimRef) or not isinstance(samples, list):
            raise Unsupported("samples of something that is not an animation")
        test = animation.test
        for sample in samples:
            if not isinstance(sample, dict) or not isinstance(sample.get("expected"), str):
                raise Unsupported("sample whose expected value is not a string")
            test.add({"op": "set-time", "animation": animation.var, "time": json_timing(sample["time"])})
            # The test compares the lower-cased computed value with the (lower-case) expected one.
            test.add({"op": "check", "what": "style", "element": animation.element.var, "field": dashed(js_string(idl_name)),
                      "expected": sample["expected"], "any_order": any_order, "lowercase": True})
            test.engine_reads += 1

    def assert_compare(self, actual, expected, tolerance, negate):
        """assert_equals(actual, expected), assert_not_equals and assert_approx_equals: a check step when one side is
        read from the engine, else the constants must agree (the test cannot show anything about the engine)."""
        if isinstance(expected, Sym) and not isinstance(actual, Sym):
            actual, expected = expected, actual
        if not isinstance(actual, Sym):
            raise Unsupported("assertion that does not read the engine")
        if isinstance(expected, (Sym, Closure, AnimRef, ElementRef, EffectRef, TimingRef)) or callable(expected):
            raise Unsupported("expected value that is not a literal")
        test = self.test_record()
        step = {"op": "check", "expected": json_value(expected), "negate": negate}
        step.update(actual.read)
        if tolerance:
            step["tolerance"] = tolerance
        test.add(step)
        test.engine_reads += 1

    def assert_throws(self, error, function):
        test = self.test_record()
        if not isinstance(function, Closure) or not isinstance(error, str):
            raise Unsupported("assert_throws without a function")
        before = len(test.steps)
        test.expect_throw = error
        try:
            self.call(function, [])
        finally:
            test.expect_throw = None
        if len(test.steps) == before:
            raise Unsupported("the function does nothing the engine does")
        test.steps[-1]["throws"] = error
        test.engine_reads += 1

    # -- calls and members

    def call(self, function, args, this=None):
        if callable(function):
            try:
                return function(*args)
            except TypeError as error:
                # A native called with arguments it does not take (a test() without a name): the script is not one it models.
                raise Unsupported("call of a native: %s" % error)
        if not isinstance(function, Closure):
            raise Unsupported("call of %r" % (function,))
        scope = Scope(function.scope)
        if not function.arrow:
            scope.vars["this"] = this
        for index, param in enumerate(function.params):
            if isinstance(param, tuple):  # ("rest", name) or ("default", name, tokens)
                kind = param[0]
                if kind == "rest":
                    scope.vars[param[1]] = list(args[index:])
                else:
                    value = args[index] if index < len(args) else UNDEFINED
                    scope.vars[param[1]] = self.eval_tokens(param[2], scope) if value is UNDEFINED else value
            else:
                scope.vars[param] = args[index] if index < len(args) else UNDEFINED
        if function.expression:
            return self.eval_tokens(function.body, scope)
        try:
            self.run_block(function.body, scope)
        except Return as r:
            return r.value
        return UNDEFINED

    def get_member(self, obj, name):
        if isinstance(obj, dict):
            return obj.get(name, UNDEFINED)
        if isinstance(obj, ElementRef):
            if name == "style":
                return obj.style
            if name == "animate":
                return lambda keyframes=None, timing=UNDEFINED: self.element_animate(obj, keyframes, timing)
            raise Unsupported("element member " + name)
        if isinstance(obj, AnimRef):
            test = obj.test
            if name == "effect":
                return EffectRef(test, obj.var)
            if name == "currentTime":
                return Sym(what="animation", var=obj.var, field="currentTime")
            if name in ("playState", "pending", "playbackRate"):
                return Sym(what="animation", var=obj.var, field=name)
            if name in ("play", "pause", "finish", "cancel", "reverse"):
                return lambda: self.animation_call(obj, name)
            raise Unsupported("animation member " + name)
        if isinstance(obj, EffectRef):
            if name in ("getTiming", "getComputedTiming"):
                return lambda: TimingRef(obj.var, name == "getComputedTiming")
            if name == "updateTiming":
                return lambda timing=UNDEFINED: self.update_timing(obj, timing)
            raise Unsupported("effect member " + name)
        if isinstance(obj, TimingRef):
            return Sym(what="computed" if obj.computed else "timing", var=obj.var, field=name)
        if isinstance(obj, ComputedStyleRef):
            if name == "getPropertyValue":
                return lambda prop: Sym(what="style", element=obj.element.var, field=js_string(prop))
            return Sym(what="style", element=obj.element.var, field=dashed(name))
        if isinstance(obj, Sym):
            raise Unsupported("member of a value read from the engine")
        if isinstance(obj, list):
            if name == "length":
                return float(len(obj))
            raise Unsupported("array member " + name)
        if isinstance(obj, str):
            if name == "toLowerCase":
                return obj.lower
            if name == "length":
                return float(len(obj))
            raise Unsupported("string member " + name)
        raise Unsupported("member %s of %r" % (name, obj))

    def get_index(self, obj, key):
        if isinstance(obj, list) and isinstance(key, float):
            index = int(key)
            return obj[index] if 0 <= index < len(obj) else UNDEFINED
        if isinstance(obj, dict) and isinstance(key, str):
            return obj.get(key, UNDEFINED)
        if isinstance(obj, str) and isinstance(key, float):
            index = int(key)
            return obj[index] if 0 <= index < len(obj) else UNDEFINED
        if isinstance(obj, ComputedStyleRef) and isinstance(key, str):
            return Sym(what="style", element=obj.element.var, field=dashed(key))
        raise Unsupported("index %r of %r" % (key, obj))

    def set_member(self, obj, name, value):
        if isinstance(obj, StyleRecorder):
            obj.test.add({"op": "style", "element": obj.element.var, "property": dashed(name), "value": js_string(value)})
        elif isinstance(obj, AnimRef) and name in ("currentTime", "playbackRate"):
            if isinstance(value, (Sym, Closure)) or not isinstance(value, float):
                raise Unsupported("animation.%s set to a non-number" % name)
            obj.test.add({"op": "set-time" if name == "currentTime" else "set-rate", "animation": obj.var,
                          "time" if name == "currentTime" else "rate": json_timing(value)})
        elif isinstance(obj, dict):
            obj[name] = value
        else:
            raise Unsupported("assignment to member %s" % name)

    def element_animate(self, element, keyframes, timing):
        test = element.test
        step = {"op": "animate", "var": test.new_var("a"), "element": element.var,
                "keyframes": host_keyframes(keyframes), "timing": {}}
        options, composite = timing_dict(timing)
        step["timing"] = {k: json_timing(v) for k, v in options.items()}
        if composite:
            step["composite"] = composite
        test.add(step)
        return AnimRef(test, step["var"], element)

    def animation_call(self, animation, method):
        step = {"op": "call", "animation": animation.var, "method": method}
        animation.test.add(step)
        return UNDEFINED

    def update_timing(self, effect, timing):
        options, composite = timing_dict(timing)
        if composite:
            raise Unsupported("composite in updateTiming")
        step = {"op": "update-timing", "var": effect.var, "timing": {k: json_timing(v) for k, v in options.items()}}
        effect.test.add(step)
        return UNDEFINED

    def new_effect(self, target, keyframes, timing):
        """new KeyframeEffect(target, keyframes, options). A null target is a scratch element (the engine's host entry
        points need one; the timing and the keyframes do not depend on it)."""
        test = self.test_record()
        if not isinstance(target, (ElementRef, type(None))):
            raise Unsupported("effect target")
        element = target.var if target else None
        if element is None:
            element = test.new_var("e")
            test.add({"op": "element", "var": element, "tag": "div"})
        options, composite = timing_dict(timing)
        step = {"op": "effect", "var": test.new_var("f"), "element": element, "keyframes": host_keyframes(keyframes),
                "timing": {k: json_timing(v) for k, v in options.items()}}
        if composite:
            step["composite"] = composite
        test.add(step)
        return EffectRef(test, step["var"])

    # -- expressions

    def eval_tokens(self, tokens, scope):
        parser = _Expr(self, tokens, scope)
        value = parser.expression()
        if parser.pos != len(tokens):
            raise Unsupported("trailing tokens in an expression")
        return value

    # -- statements

    def run_block(self, tokens, scope):
        pos = 0
        while pos < len(tokens):
            pos = self.run_statement(tokens, pos, scope)

    def run_statement(self, tokens, pos, scope):
        t = tokens[pos]
        if t.kind == "punct" and t.value == ";":
            return pos + 1
        if t.kind == "punct" and t.value == "{":
            end = match(tokens, pos)
            self.run_block(tokens[pos + 1:end], Scope(scope))
            return end + 1
        if t.kind == "ident":
            word = t.value
            if word in ("const", "let", "var"):
                return self.declaration(tokens, pos + 1, scope)
            if word == "if":
                return self.if_statement(tokens, pos, scope)
            if word == "for":
                return self.for_statement(tokens, pos, scope)
            if word == "return":
                end = statement_end(tokens, pos + 1)
                value = self.eval_tokens(tokens[pos + 1:end], scope) if end > pos + 1 else UNDEFINED
                raise Return(value)
            if word == "function" and pos + 1 < len(tokens) and tokens[pos + 1].kind == "ident":
                name = tokens[pos + 1].value
                params_end = match(tokens, pos + 2)
                body_end = match(tokens, params_end + 1)
                closure = Closure(parse_params(tokens[pos + 3:params_end]), tokens[params_end + 2:body_end], False, scope, False)
                # A function the browser objects replace (createElement) keeps its native version.
                if scope is not self.globals or name not in self.natives:
                    scope.vars[name] = closure
                return body_end + 1
        end = statement_end(tokens, pos)
        self.simple_statement(tokens[pos:end], scope)
        return end + 1 if end < len(tokens) and tokens[end].value == ";" else end

    def declaration(self, tokens, pos, scope):
        end = statement_end(tokens, pos)
        part = tokens[pos:end]
        # Several declarators in one statement are not used.
        eq = next((i for i, tk in enumerate(part) if tk.kind == "punct" and tk.value == "="), None)
        if eq is None:
            raise Unsupported("declaration without a value")
        target, value = part[:eq], self.eval_tokens(part[eq + 1:], scope)
        self.bind(target, value, scope)
        return end + 1 if end < len(tokens) and tokens[end].value == ";" else end

    def bind(self, target, value, scope):
        if len(target) == 1 and target[0].kind == "ident":
            scope.vars[target[0].value] = value
            return
        if target[0].value == "[" and match(target, 0) == len(target) - 1:
            if not isinstance(value, list):
                raise Unsupported("array pattern of a non-array")
            for index, name in enumerate([tk for tk in target[1:-1] if tk.value != ","]):
                if name.kind != "ident":
                    raise Unsupported("array pattern")
                scope.vars[name.value] = value[index] if index < len(value) else UNDEFINED
            return
        raise Unsupported("declaration pattern")

    def if_statement(self, tokens, pos, scope):
        cond_end = match(tokens, pos + 1)
        condition = truthy(self.eval_tokens(tokens[pos + 2:cond_end], scope))
        branch, after = self.branch(tokens, cond_end + 1)
        otherwise = None
        if after < len(tokens) and tokens[after].kind == "ident" and tokens[after].value == "else":
            if tokens[after + 1].kind == "ident" and tokens[after + 1].value == "if":
                end = self.statement_span(tokens, after + 1)
                otherwise = tokens[after + 1:end]
                after = end
            else:
                otherwise, after = self.branch(tokens, after + 1)
        chosen = branch if condition else otherwise
        if chosen:
            self.run_block(chosen, Scope(scope))
        return after

    def branch(self, tokens, pos):
        """A statement or a block after `if (...)` or `else`: its tokens, and the index after it."""
        if tokens[pos].value == "{" and tokens[pos].kind == "punct":
            end = match(tokens, pos)
            return tokens[pos + 1:end], end + 1
        end = self.statement_span(tokens, pos)
        return tokens[pos:end], end

    def statement_span(self, tokens, pos):
        """The index after the statement starting at tokens[pos] (for an `else if` chain: the whole chain)."""
        t = tokens[pos]
        if t.kind == "ident" and t.value == "if":
            cond_end = match(tokens, pos + 1)
            _, after = self.branch(tokens, cond_end + 1)
            if after < len(tokens) and tokens[after].kind == "ident" and tokens[after].value == "else":
                return self.statement_span(tokens, after + 1) if tokens[after + 1].value == "if" else self.branch(tokens, after + 1)[1]
            return after
        if t.kind == "ident" and t.value in ("for", "while"):
            return self.branch(tokens, match(tokens, pos + 1) + 1)[1]
        if t.kind == "ident" and t.value == "function" and tokens[pos + 1].kind == "ident":
            return match(tokens, match(tokens, pos + 2) + 1) + 1
        if t.kind == "punct" and t.value == "{":
            return match(tokens, pos) + 1
        end = statement_end(tokens, pos)
        return end + 1 if end < len(tokens) and tokens[end].value == ";" else end

    def for_statement(self, tokens, pos, scope):
        head_end = match(tokens, pos + 1)
        head = tokens[pos + 2:head_end]
        if not (len(head) > 3 and head[0].value in ("const", "let") and any(tk.kind == "ident" and tk.value == "of" for tk in head)):
            raise Unsupported("for statement other than for...of")
        of = next(i for i, tk in enumerate(head) if tk.kind == "ident" and tk.value == "of")
        target, iterable = head[1:of], self.eval_tokens(head[of + 1:], scope)
        if not isinstance(iterable, list):
            raise Unsupported("for...of over a non-array")
        body, after = self.branch(tokens, head_end + 1)
        for item in iterable:
            inner = Scope(scope)
            self.bind(target, item, inner)
            self.run_block(body, inner)
        return after

    def simple_statement(self, tokens, scope):
        """An expression statement or an assignment."""
        depth = 0
        for i, tk in enumerate(tokens):
            if tk.kind == "punct" and tk.value in "([{":
                depth += 1
            elif tk.kind == "punct" and tk.value in ")]}":
                depth -= 1
            elif depth == 0 and tk.kind == "punct" and tk.value == "=":
                self.assign(tokens[:i], self.eval_tokens(tokens[i + 1:], scope), scope)
                return
        self.eval_tokens(tokens, scope)

    def assign(self, target, value, scope):
        if len(target) == 1 and target[0].kind == "ident":
            scope.assign(target[0].value, value)
            return
        # object.member = value, object[expression] = value
        if target[-1].value == "]" and target[-1].kind == "punct":
            open_index = max(i for i in range(len(target)) if target[i].value == "[" and match(target, i) == len(target) - 1)
            obj = self.eval_tokens(target[:open_index], scope)
            key = self.eval_tokens(target[open_index + 1:-1], scope)
            self.set_member(obj, js_string(key), value)
            return
        if len(target) >= 3 and target[-2].value == "." and target[-1].kind == "ident":
            obj = self.eval_tokens(target[:-2], scope)
            self.set_member(obj, target[-1].value, value)
            return
        raise Unsupported("assignment target")


def match(tokens, pos):
    """The index of the bracket that closes the one at tokens[pos]."""
    depth = 0
    for i in range(pos, len(tokens)):
        tk = tokens[i]
        if tk.kind == "punct":
            if tk.value in "([{":
                depth += 1
            elif tk.value in ")]}":
                depth -= 1
                if depth == 0:
                    return i
    raise Unsupported("unbalanced brackets")


def statement_end(tokens, pos):
    """The index of the ';' that ends the statement starting at pos, or of the end of the tokens. A statement
    that lacks its ';' ends where the next declaration begins (automatic semicolon insertion, as property-types.js
    needs after its last type object)."""
    depth = 0
    for i in range(pos, len(tokens)):
        tk = tokens[i]
        if (depth == 0 and i > pos and tk.kind == "ident" and tk.value in ("const", "let", "var", "function")
                and (tokens[i - 1].kind != "punct" or tokens[i - 1].value in ")]}")):
            return i
        if tk.kind == "punct":
            if tk.value in "([{":
                depth += 1
            elif tk.value in ")]}":
                depth -= 1
            elif tk.value == ";" and depth == 0:
                return i
    return len(tokens)


def parse_params(tokens):
    """Parameter names of a function: names, `name = default`, `...rest`."""
    params, i = [], 0
    while i < len(tokens):
        tk = tokens[i]
        if tk.kind == "punct" and tk.value == ",":
            i += 1
        elif tk.kind == "punct" and tk.value == "...":
            params.append(("rest", tokens[i + 1].value))
            i += 2
        elif tk.kind == "ident":
            if i + 1 < len(tokens) and tokens[i + 1].value == "=":
                j, depth = i + 2, 0
                while j < len(tokens) and not (depth == 0 and tokens[j].kind == "punct" and tokens[j].value == ","):
                    if tokens[j].kind == "punct" and tokens[j].value in "([{":
                        depth += 1
                    elif tokens[j].kind == "punct" and tokens[j].value in ")]}":
                        depth -= 1
                    j += 1
                params.append(("default", tk.value, tokens[i + 2:j]))
                i = j
            else:
                params.append(tk.value)
                i += 1
        else:
            raise Unsupported("parameter pattern")
    return params


class _Expr:
    """A recursive-descent parser that evaluates as it goes. Both sides of && || ?? and both arms of ?: are
    evaluated; the scripts read have no side effects there."""

    BINARY = [("??", "||"), ("&&",), ("===", "!==", "==", "!="), ("<", ">", "<=", ">="), ("+", "-"), ("*", "/", "%")]

    def __init__(self, interp, tokens, scope):
        self.interp, self.tokens, self.scope, self.pos = interp, tokens, scope, 0

    def peek(self):
        return self.tokens[self.pos] if self.pos < len(self.tokens) else Token("eof", None, -1)

    def take(self):
        tk = self.peek()
        self.pos += 1
        return tk

    def is_punct(self, value):
        tk = self.peek()
        return tk.kind == "punct" and tk.value == value

    def expression(self):
        if self.arrow_ahead():
            return self.arrow()
        value = self.binary(0)
        if self.is_punct("?"):
            self.take()
            first = self.expression()
            if not self.is_punct(":"):
                raise Unsupported("conditional")
            self.take()
            second = self.expression()
            return first if truthy(value) else second
        return value

    def binary(self, level):
        if level == len(self.BINARY):
            return self.unary()
        left = self.binary(level + 1)
        while self.peek().kind == "punct" and self.peek().value in self.BINARY[level]:
            op = self.take().value
            right = self.binary(level + 1)
            left = self.apply(op, left, right)
        return left

    @staticmethod
    def apply(op, a, b):
        if op == "+":
            if isinstance(a, float) and isinstance(b, float):
                return a + b
            if isinstance(a, (str, float)) and isinstance(b, (str, float)) or isinstance(a, str) or isinstance(b, str):
                return js_string(a) + js_string(b)
            raise Unsupported("+ of %r and %r" % (a, b))
        if op in ("??",):
            return b if a in (None, UNDEFINED) else a
        if op == "||":
            return a if truthy(a) else b
        if op == "&&":
            return b if truthy(a) else a
        if op in ("===", "=="):
            return a == b
        if op in ("!==", "!="):
            return a != b
        if not (isinstance(a, float) and isinstance(b, float)):
            raise Unsupported("arithmetic on %r and %r" % (a, b))
        if op == "-":
            return a - b
        if op == "*":
            return a * b
        if op == "/":
            return a / b if b else (math.nan if a == 0 or a != a else math.copysign(math.inf, a))
        if op == "%":
            return math.fmod(a, b) if b else math.nan
        return {"<": a < b, ">": a > b, "<=": a <= b, ">=": a >= b}[op]

    def unary(self):
        tk = self.peek()
        if tk.kind == "punct" and tk.value in "-+!":
            self.take()
            value = self.unary()
            if tk.value == "!":
                return not truthy(value)
            if not isinstance(value, float):
                raise Unsupported("unary on a non-number")
            return -value if tk.value == "-" else value
        if tk.kind == "ident" and tk.value == "typeof":
            self.take()
            value = self.unary()
            return {float: "number", str: "string", bool: "boolean"}.get(type(value), "function" if callable(value) or isinstance(value, Closure) else "object")
        return self.postfix()

    def postfix(self):
        value = self.primary()
        this = None
        while True:
            tk = self.peek()
            if tk.kind == "punct" and tk.value == ".":
                self.take()
                name = self.take()
                this, value = value, self.interp.get_member(value, name.value)
            elif tk.kind == "punct" and tk.value == "[":
                end = match(self.tokens, self.pos)
                key = _Expr(self.interp, self.tokens[self.pos + 1:end], self.scope).expression()
                self.pos = end + 1
                this, value = value, self.interp.get_index(value, key)
            elif tk.kind == "punct" and tk.value == "(":
                end = match(self.tokens, self.pos)
                args = self.arguments(self.tokens[self.pos + 1:end])
                self.pos = end + 1
                value, this = self.interp.call(value, args, this), None
            else:
                return value

    def arguments(self, tokens):
        args, start, depth = [], 0, 0
        for i, tk in enumerate(tokens + [Token("punct", ",", -1)]):
            if tk.kind == "punct" and tk.value in "([{":
                depth += 1
            elif tk.kind == "punct" and tk.value in ")]}":
                depth -= 1
            elif tk.kind == "punct" and tk.value == "," and depth == 0:
                if i > start:
                    args.append(_Expr(self.interp, tokens[start:i], self.scope).run())
                start = i + 1
        return args

    def run(self):
        value = self.expression()
        if self.pos != len(self.tokens):
            raise Unsupported("trailing tokens")
        return value

    def arrow_ahead(self):
        tk = self.peek()
        if tk.kind == "ident" and self.pos + 1 < len(self.tokens) and self.tokens[self.pos + 1].value == "=>":
            return True
        if tk.kind == "ident" and tk.value == "function":
            return True
        if tk.kind == "punct" and tk.value == "(":
            end = match(self.tokens, self.pos)
            return end + 1 < len(self.tokens) and self.tokens[end + 1].value == "=>"
        return False

    def arrow(self):
        tk = self.take()
        if tk.kind == "ident" and tk.value == "function":
            if self.peek().kind == "ident":
                self.take()
            params_end = match(self.tokens, self.pos)
            params = parse_params(self.tokens[self.pos + 1:params_end])
            body_end = match(self.tokens, params_end + 1)
            body = self.tokens[params_end + 2:body_end]
            self.pos = body_end + 1
            return Closure(params, body, False, self.scope, False)
        if tk.kind == "ident":
            params = [tk.value]
            self.take()  # =>
        else:
            end = match(self.tokens, self.pos - 1)
            params = parse_params(self.tokens[self.pos:end])
            self.pos = end + 2  # past ) and =>
        if self.is_punct("{"):
            end = match(self.tokens, self.pos)
            body = self.tokens[self.pos + 1:end]
            self.pos = end + 1
            return Closure(params, body, False, self.scope, True)
        start, depth = self.pos, 0
        while self.pos < len(self.tokens):
            tk = self.tokens[self.pos]
            if tk.kind == "punct" and tk.value in "([{":
                depth += 1
            elif tk.kind == "punct" and tk.value in ")]}":
                if depth == 0:
                    break
                depth -= 1
            elif tk.kind == "punct" and tk.value == "," and depth == 0:
                break
            self.pos += 1
        return Closure(params, self.tokens[start:self.pos], True, self.scope, True)

    def primary(self):
        tk = self.take()
        if tk.kind in ("num", "str"):
            return tk.value
        if tk.kind == "template":
            out = []
            for part in tk.value:
                if isinstance(part, str):
                    out.append(part)
                else:
                    out.append(js_string(_Expr(self.interp, tokenize(part[1]), self.scope).run()))
            return "".join(out)
        if tk.kind == "ident":
            if tk.value == "new":
                return self.constructor_call()
            if tk.value in ("await", "async", "class", "delete", "void"):
                raise Unsupported(tk.value)
            if tk.value == "this":
                return self.scope.lookup("this")
            return self.scope.lookup(tk.value)
        if tk.kind == "punct" and tk.value == "(":
            end = match(self.tokens, self.pos - 1)
            value = _Expr(self.interp, self.tokens[self.pos:end], self.scope).run()
            self.pos = end + 1
            return value
        if tk.kind == "punct" and tk.value == "[":
            end = match(self.tokens, self.pos - 1)
            items = self.arguments_with_spread(self.tokens[self.pos:end])
            self.pos = end + 1
            return items
        if tk.kind == "punct" and tk.value == "{":
            end = match(self.tokens, self.pos - 1)
            obj = self.object_literal(self.tokens[self.pos:end])
            self.pos = end + 1
            return obj
        raise Unsupported("unexpected %r" % (tk.value,))

    def constructor_call(self):
        """new KeyframeEffect(target, keyframes, options): the only constructor the tests read use."""
        name = self.take()
        if name.kind != "ident" or name.value != "KeyframeEffect" or not self.is_punct("("):
            raise Unsupported("constructor " + str(name.value))
        end = match(self.tokens, self.pos)
        args = self.arguments(self.tokens[self.pos + 1:end])
        self.pos = end + 1
        args += [UNDEFINED] * (3 - len(args))
        return self.interp.new_effect(args[0], args[1], args[2])

    def arguments_with_spread(self, tokens):
        if any(tk.kind == "punct" and tk.value == "..." for tk in tokens):
            raise Unsupported("spread")
        return self.arguments(tokens)

    def object_literal(self, tokens):
        obj, i = {}, 0
        while i < len(tokens):
            tk = tokens[i]
            if tk.kind == "punct" and tk.value == ",":
                i += 1
                continue
            if tk.kind == "punct" and tk.value == "[":
                end = match(tokens, i)
                key = js_string(_Expr(self.interp, tokens[i + 1:end], self.scope).run())
                i = end + 1
            elif tk.kind in ("ident", "str"):
                key = tk.value
                i += 1
            elif tk.kind == "num":
                key = js_string(tk.value)
                i += 1
            else:
                raise Unsupported("object member")
            if i < len(tokens) and tokens[i].kind == "punct" and tokens[i].value == ":":
                j, depth = i + 1, 0
                while j < len(tokens):
                    t2 = tokens[j]
                    if t2.kind == "punct" and t2.value in "([{":
                        depth += 1
                    elif t2.kind == "punct" and t2.value in ")]}":
                        depth -= 1
                    elif t2.kind == "punct" and t2.value == "," and depth == 0:
                        break
                    j += 1
                obj[key] = _Expr(self.interp, tokens[i + 1:j], self.scope).run()
                i = j
            elif i < len(tokens) and tokens[i].kind == "punct" and tokens[i].value == "(":
                # method shorthand: name(params) { body }
                params_end = match(tokens, i)
                body_end = match(tokens, params_end + 1)
                obj[key] = Closure(parse_params(tokens[i + 1:params_end]), tokens[params_end + 2:body_end], False, self.scope, False)
                i = body_end + 1
            else:
                obj[key] = self.scope.lookup(key)  # shorthand { composite }
        return obj


# ---------------------------------------------------------------------------------------------------------------------
# Cases

def json_timing(value):
    """A number in a timing, a time or a rate: JSON has no Infinity or NaN, so those are strings that margen_wpt reads back."""
    if isinstance(value, float):
        if value != value:
            return "NaN"
        if value in (math.inf, -math.inf):
            return "Infinity" if value > 0 else "-Infinity"
        return int(value) if value == int(value) else value
    return value


def json_value(value):
    """An expected value of a check: a number (a non-finite one as {"number": "Infinity"}), a string, true, false or null."""
    if isinstance(value, float) and (value != value or value in (math.inf, -math.inf)):
        return {"number": json_timing(value)}
    if isinstance(value, float):
        return int(value) if value == int(value) else value
    if isinstance(value, (str, bool)) or value is None:
        return value
    if value is UNDEFINED:
        return {"undefined": True}
    raise Unsupported("expected value %r" % (value,))


def _read(wpt, path):
    with open(os.path.join(wpt, path), encoding="utf-8", errors="replace") as f:
        return f.read()


def _run_script(interp, source):
    """Runs a script's top level statement by statement; a statement that cannot run is stepped over and counted."""
    tokens = tokenize(source)
    pos = 0
    while pos < len(tokens):
        try:
            pos = interp.run_statement(tokens, pos, interp.globals)
        except (Unsupported, Return):
            interp.skipped += 1
            pos = interp.statement_span(tokens, pos)


def _program_case(page, title, record):
    return {"id": "%s | %s" % (page, title), "area": "Animations and transitions", "kind": "program", "page": page,
            "steps": record.steps}


def animation_types_cases(wpt):
    """(cases, number of tests left out) of the tests under web-animations/animation-model/animation-types/ that run
    runAnimationTypeTest(list, type): the interpolation, addition and accumulation tests of every property."""
    directory = os.path.join(wpt, ANIMATION_TYPES_DIR)
    cases, skipped = [], 0
    if not os.path.isdir(directory):
        return cases, skipped
    interp = Interpreter()
    for name in ("property-list.js", "property-types.js"):
        _run_script(interp, _read(wpt, "%s/%s" % (ANIMATION_TYPES_DIR, name)))
    interp.skipped = 0
    types = interp.globals.vars.get("types")
    for page in sorted(f for f in os.listdir(directory) if f.endswith(".html")):
        text = _read(wpt, "%s/%s" % (ANIMATION_TYPES_DIR, page))
        m = re.search(r"runAnimationTypeTest\(\s*(\w+)\s*,\s*['\"](\w+)['\"]\s*\)", text)
        if not m or not isinstance(types, dict):
            continue
        properties = interp.globals.vars.get(m.group(1))
        test_type = m.group(2)
        if not isinstance(properties, dict):
            continue
        for property_name, entry in properties.items():
            if not isinstance(entry, dict):
                continue
            setup = entry.get("setup", UNDEFINED)
            for animation_type in entry.get("types") or []:
                options = UNDEFINED
                type_name = animation_type
                if isinstance(animation_type, dict):
                    type_name = animation_type.get("type")
                    options = animation_type.get("options", UNDEFINED)
                type_object = types.get(type_name) if isinstance(type_name, str) else None
                method = type_object.get(test_type) if isinstance(type_object, dict) else None
                if method is None:
                    skipped += 1
                    continue
                interp.tests, before = [], interp.skipped
                try:
                    interp.call(method, [property_name, setup, options], type_object)
                except Unsupported:
                    interp.skipped += 1
                skipped += interp.skipped - before
                for title, record in interp.tests:
                    cases.append(_program_case("%s/%s" % (ANIMATION_TYPES_DIR, page), title, record))
    return cases, skipped


_SCRIPT = re.compile(r"<script\b([^>]*)>(.*?)</script>", re.S | re.I)
_SRC = re.compile(r"""\bsrc\s*=\s*["']([^"']+)["']""", re.I)
# The testharness.js files themselves: the interpreter's natives stand in for them.
_HARNESS = ("/resources/testharness.js", "/resources/testharnessreport.js", "/resources/testdriver.js",
            "/resources/testdriver-vendor.js")
# The pages that are not tests of the engine's behavior this reader models: the animation-types tests are read from their
# data files, crash tests and the layout-dependent ones need more than the animation objects.
_SKIP_DIRS = ("animation-model/animation-types/", "crashtests/", "responsive/")


def page_script_cases(wpt, directory="web-animations"):
    """(cases, tests left out) of the test pages under directory whose scripts consist of test() calls that this
    interpreter can follow: the page's own scripts, and the local scripts it loads (data such as gEasingTests, helpers
    such as createDiv), are run; each test() that makes the engine do something and read something back is a case."""
    cases, skipped = [], 0
    root = os.path.join(wpt, directory)
    pages = []
    for dirpath, _, files in os.walk(root):
        for name in files:
            rel = os.path.relpath(os.path.join(dirpath, name), wpt).replace(os.sep, "/")
            if name.endswith(".html") and not any(d in rel + "/" and d in rel for d in _SKIP_DIRS) and "-ref" not in name:
                pages.append(rel)
    for page in sorted(pages):
        if any(page.startswith(directory + "/" + d) for d in _SKIP_DIRS):
            continue
        text = _read(wpt, page)
        interp = Interpreter()
        for match_ in _SCRIPT.finditer(text):
            attrs, body = match_.group(1), match_.group(2)
            src = _SRC.search(attrs)
            if src:
                target = src.group(1)
                if target in _HARNESS:
                    continue
                if target.startswith("/"):
                    path = target.lstrip("/")
                else:
                    path = os.path.normpath(os.path.join(os.path.dirname(page), target)).replace(os.sep, "/")
                if not os.path.exists(os.path.join(wpt, path)) or path.startswith("resources/"):
                    continue
                _run_script(interp, _read(wpt, path))
                interp.tests, interp.skipped = [], 0  # the data and helpers it defines run no tests
            elif body.strip():
                _run_script(interp, body)
        skipped += interp.skipped
        for title, record in interp.tests:
            cases.append(_program_case(page, title, record))
    return cases, skipped
