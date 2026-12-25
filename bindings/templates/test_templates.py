#!/usr/bin/env python3
"""Tests of the binding templates and their renderer. Run: python3 -m unittest test_templates   (in this directory)

They check that
  - the checked-in generated files are exactly what the templates produce (nobody edited them by hand);
  - the CSS property names of Python and JavaScript are exactly the engine's (css_properties.py);
  - every C function the templates and the hand-written runtime layers call is declared by the C headers, so a template
    cannot name a function that does not exist;
  - the renderer refuses a spec that uses something the templates cannot handle, instead of writing broken code.
"""

import copy
import json
import re
import subprocess
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
BINDINGS = HERE.parent
sys.path.insert(0, str(HERE))
import css_properties  # noqa: E402
import render  # noqa: E402
import subset  # noqa: E402

# Python and Bun bind the engine's whole API, so the names their runtime layers use are looked up in its headers too.
HEADERS = sorted((BINDINGS / "testdouble" / "include" / "margen").glob("*.h")) + sorted(BINDINGS.parent.glob("crates/*/webapi/margen/*.h"))
NAME = re.compile(r"\bmargen_[a-z0-9_]+\b")
# Names the runtime layers define themselves (margen_js_check, margen_arena_free, ...): not part of the C ABI.
# The Go bridge also defines <c>_go_set_<field> helpers for union members.
OWN = re.compile(r"^margen_(js|go|py|arena|thread)(_|$)|.*_go_set_")

# Hand-written runtime sources that call the C ABI (the generated files are found through render.OUTPUTS).
RUNTIME_SOURCES = [
    "python/src/margen/_runtime.py",
    "js/addon/node_runtime.c",
    "js/lib/bun/library.js",
    "js/lib/bun/runtime.js",
    "js/lib/bun/window.js",
    "js/addon/addon.c",
    "go/margen/runtime.go",
    "go/margen/runtime_bridge.c",
    "csharp/src/Margen/Native.cs",
    "csharp/src/Margen/Runtime.cs",
    "swift/Sources/Margen/Runtime.swift",
]


def declared_names():
    names = set()
    # Bun has the whole API: its runtime also calls what only the real window.h declares.
    for header in [*HEADERS, BINDINGS.parent / "crates/margen/include/margen/window.h"]:
        names.update(NAME.findall(header.read_text()))
    return names


def literal_names(text):
    """C names written out in full: a name next to a template tag is only a prefix and is skipped."""
    found = set()
    for m in NAME.finditer(text):
        before = text[max(0, m.start() - 2):m.start()]
        after = text[m.end():m.end() + 2]
        if before == "}}" or after == "{{" or (m.group(0).endswith("_") and after.startswith("{")):
            continue
        found.add(m.group(0))
    return found


class RenderedFiles(unittest.TestCase):
    def test_generated_files_match_the_templates(self):
        result = subprocess.run([sys.executable, str(HERE / "render.py"), "--check"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_the_css_properties_match_the_engines_list(self):
        result = subprocess.run([sys.executable, str(HERE / "css_properties.py"), "--check"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_the_older_names_of_a_property_are_offered_too(self):
        names, fixed = css_properties.properties(), css_properties.not_animatable()
        for older, name in (("font-stretch", "font-width"), ("word-wrap", "overflow-wrap"), ("-webkit-transform", "transform")):
            self.assertIn(older, names)
            self.assertEqual(older in fixed, name in fixed, older)


class CNames(unittest.TestCase):
    def test_generated_code_calls_only_declared_functions(self):
        declared = declared_names()
        for language, key, path in render.OUTPUTS:
            text = (BINDINGS / path).read_text()
            unknown = {n for n in literal_names(text) - declared if not OWN.match(n)}
            self.assertFalse(unknown, f"{path} uses C names the headers do not declare: {sorted(unknown)}")

    def test_runtime_layers_call_only_declared_functions(self):
        declared = declared_names()
        for path in RUNTIME_SOURCES:
            text = (BINDINGS / path).read_text()
            unknown = {n for n in literal_names(text) - declared if not OWN.match(n)}
            self.assertFalse(unknown, f"{path} uses C names the headers do not declare: {sorted(unknown)}")

    def test_templates_call_only_declared_functions(self):
        declared = declared_names()
        for template in sorted(HERE.glob("*/*.tmpl")):
            unknown = {n for n in literal_names(template.read_text()) - declared if not OWN.match(n)}
            self.assertFalse(unknown, f"{template.relative_to(HERE)} uses C names the headers do not declare: {sorted(unknown)}")


class WrappersOutliveTheirCalls(unittest.TestCase):
    """A native call gets the raw handle, so nothing else need refer to the wrapper. Go and C# release from another thread
    as soon as they find a wrapper unused, so every one must be kept alive until its call has returned."""

    # language: (generated file, a native call, the handles it passes and their wrappers, the statement that keeps one)
    CASES = {
        "csharp": ("csharp/src/Margen/Dom.cs", r"Native\.margen_\w+\(", r"\b(?:(\w+)\??\.)?Handle\b", "GC.KeepAlive({})"),
        "go": ("go/margen/dom.go", r"C\.margen_\w+\(", r"\b(self)\.obj\.ptr|handleOf\w+\((\w+)\)", "runtime.KeepAlive({})"),
    }

    def test_each_call_is_followed_by_a_keep_alive_for_each_wrapper(self):
        for language, (path, call, handle, keep) in self.CASES.items():
            lines = (BINDINGS / path).read_text().splitlines()
            calls = 0
            for number, line in enumerate(lines):
                match = re.search(call, line)
                if not match or "extern" in line:
                    continue
                wrappers = {next((g for g in found.groups() if g), "this") for found in re.finditer(handle, line[match.end():])}
                if not wrappers:
                    continue
                calls += 1
                rest = []
                for following in lines[number + 1:]:
                    if following.strip().startswith(("return", "}")):
                        break
                    rest.append(following)
                for wrapper in wrappers:
                    self.assertIn(keep.format(wrapper), "\n".join(rest), f"{path}:{number + 1}: {line.strip()}")
            self.assertGreater(calls, 10, f"{language}: the check found too few calls to mean anything")


class Subset(unittest.TestCase):
    def test_every_web_function_of_the_test_double_is_bound(self):
        """The subset is worked out, so a kind the templates stop supporting would drop members silently."""
        spec = render.binding_spec()
        bound = {m["c_name"] for i in spec["interfaces"] for m in i["members"]}
        bound |= {i["constructor"]["c_name"] for i in spec["interfaces"] if i["constructor"]}
        api = json.loads(subset.API.read_text(encoding="utf-8"))
        double = set(re.findall(r"^MARGEN_API [^(]*?(margen_\w+)\(", subset.DOUBLE_HEADER.read_text(encoding="utf-8"), re.M))
        wanted = {f["c"] for i in api["interfaces"] for f in i["functions"]} & double
        self.assertEqual(wanted - bound, set())
        self.assertGreater(len(bound), 15)


class SpecChecks(unittest.TestCase):
    def setUp(self):
        self.spec = render.binding_spec()

    def test_the_spec_is_accepted(self):
        self.assertEqual(render.validate(self.spec), [])

    def test_an_unsupported_parameter_type_is_refused(self):
        spec = copy.deepcopy(self.spec)
        for interface in spec["interfaces"]:
            for member in interface["members"]:
                if member["params"]:
                    member["params"][0]["type"] = {"kind": "f64_sequence"}
                    problems = render.validate(spec)
                    self.assertTrue(any("f64_sequence" in p for p in problems), problems)
                    return
        self.fail("the spec has no member with a parameter")

    def test_a_missing_key_is_refused(self):
        spec = copy.deepcopy(self.spec)
        del spec["unions"]
        self.assertTrue(any("unions" in p for p in render.validate(spec)))

    def test_every_output_has_its_file_and_interface_templates(self):
        for language, key, path in render.OUTPUTS:
            for part in ("file", "interface"):
                self.assertTrue((HERE / language / f"{key}.{part}.tmpl").exists(), f"{language}/{key}.{part}.tmpl is missing")


if __name__ == "__main__":
    unittest.main()
