#!/usr/bin/env python3
"""Writes the web suite (web-cases.json) as a C, C++ or Rust program: usage: web_cases.py c|cpp|rust OUTPUT
                                                                       web_cases.py --validate

Python and JavaScript can look a member up by name while the program runs, so their runners interpret the suite. The
compiled languages cannot: here every case becomes a function that makes the calls as a program in that language would,
with the names and types of its public API. The types of the values come from margen-bindgen's description of the API
(crates/margen/webapi/api.json), and the C++ and Rust names from the published sources, by the C function each calls. So a
member that is missing or has another shape does not compile, which is as much a part of the test as the values.

The programs write one line per case (`ok ID` or `not ok ID message`) to the file that MARGEN_WEB_CONFORMANCE_REPORT names.
c/test/run.sh, cpp/test/run.sh and rust/test/run.sh build and run them, into their build folders.
"""

import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
WINDOW = {
    "getComputedStyle": {
        "c": "margen_window_get_computed_style", "name": "getComputedStyle", "kind": "operation", "static": False, "document": False, "status": True,
        "params": [{"name": "element", "type": {"kind": "interface", "name": "Element"}, "optional": False, "omittable": False, "default": None},
                   {"name": "pseudoElement", "type": {"kind": "string", "nullable": True}, "optional": True, "omittable": True, "default": None}],
        "returns": {"kind": "interface", "name": "CSSStyleDeclaration"},
    },
}


LEFT_OUT = object()


class SuiteError(Exception):
    """The case file says something the API does not have."""


class Api:
    def __init__(self):
        api = json.loads((ROOT / "crates/margen/webapi/api.json").read_text(encoding="utf-8"))
        self.interfaces = {interface["name"]: interface for interface in api["interfaces"]}

    def is_a(self, name, ancestor):
        while name:
            if name == ancestor:
                return True
            name = self.interfaces[name]["parent"]
        return False

    def function(self, interface, member, arguments, setter):
        """The function that a step calls: of the overloads, the one with room for the arguments and nothing required left."""
        functions = WINDOW.values() if interface == "Window" else self.interfaces.get(interface, {"functions": []})["functions"]
        for function in functions:
            if function["name"] != member or (function["kind"] == "setter") != setter:
                continue
            count = len(arguments) - bool(function["document"])
            params = function["params"]
            variadic = bool(params) and params[-1].get("variadic")
            if setter or (count <= len(params) or variadic) and all(p["optional"] or p.get("variadic") for p in params[max(count, 0):]):
                return function
        raise SuiteError(f"the API has no {interface}.{member} for {len(arguments)} arguments")


class Step:
    """A step of a case with everything known about it: the function, its arguments with their types, the result's type."""

    def __init__(self, api, step, types):
        interface, _, member = step["op"].rpartition(".")
        self.step = step
        self.on = step.get("on", "").lstrip("$")
        self.name = step.get("as", "").lstrip("$")
        self.throws = step.get("throws")
        self.expects = "is" in step
        self.expected = step.get("is")
        if self.on and self.on not in types:
            raise SuiteError(f"${self.on} is used before it is defined")
        self.on_type = types.get(self.on)
        arguments = step.get("args", [])
        if member == "downcast":
            self.kind = "downcast"
            self.target = arguments[0]
            self.root = api.interfaces[self.target]["root"]
            self.returns = {"kind": "interface", "name": self.target, "nullable": True}
            self.can_fail = False
        else:
            self.kind = "call"
            setter = "set" in step
            self.function = api.function(interface, member, arguments, setter)
            self.owner = interface
            if self.on and interface != "Window" and not api.is_a(self.on_type, interface):
                raise SuiteError(f"${self.on} is a {self.on_type}, which has no {step['op']}")
            self.arguments = self.pair(self.function, [step["set"]] if setter else arguments, types)
            self.returns = self.function["returns"]
            self.can_fail = self.function["status"]
        if self.throws and not self.can_fail:
            raise SuiteError(f"{step['op']} cannot fail")
        if self.name:
            if not self.returns or self.returns["kind"] != "interface":
                raise SuiteError(f"{step['op']} does not return an object")
            types[self.name] = self.returns["name"]

    @staticmethod
    def pair(function, values, types):
        """`[(value, type, omittable, default), ...]` for every parameter, with the document first where the function takes one.
        `value` is LEFT_OUT for a parameter that the case does not give; `omittable` says that the languages have a way to
        leave it out (`None`), and otherwise `default` is the IDL's default value."""
        for value in values:
            if isinstance(value, str) and value.startswith("$") and value[1:] not in types:
                raise SuiteError(f"{value} is used before it is defined")
        paired = []
        values = list(values)
        if function["document"]:
            paired.append((values.pop(0), {"kind": "interface", "name": "Document"}, False, None))
        for param in function["params"]:
            if param.get("variadic"):
                paired.append((values, param["type"], False, None))
                values = []
            else:
                paired.append((values.pop(0) if values else LEFT_OUT, param["type"], bool(param["omittable"]), param["default"]))
        return paired


def is_variable(value):
    return isinstance(value, str) and value.startswith("$")


def identifier(name):
    """`$cardRule` is `card_rule` in the generated programs; no clash with a keyword or with the program's own names."""
    return "v_" + re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", name.lstrip("$")).lower()


def default_of(default):
    """The value of an IDL default that is not null or a string."""
    return {"false": False, "true": True}.get(default) if default in ("false", "true") else json.loads(default)


def c_text(text):
    """A C or C++ string literal, with everything unusual as three octal digits, and its length in bytes."""
    data = text.encode("utf-8")
    out = "".join(chr(b) if 32 <= b < 127 and chr(b) not in '"\\?' else f"\\{b:03o}" for b in data)
    return f'"{out}"', len(data)


class Backend:
    """What the compiled languages share: a function per case, made of steps, inside a program (`TEMPLATE`)."""

    def __init__(self, api):
        self.api = api

    def program(self, suite):
        functions, table = [], []
        for index, case in enumerate(suite["cases"]):
            types = {"document": "Document", "window": "Window"}
            body = []
            for number, step in enumerate(case["steps"]):
                try:
                    body.append(self.step(number + 1, Step(self.api, step, types)))
                except SuiteError as error:
                    raise SuiteError(f"{case['id']}, step {number + 1}: {error}") from None
            functions.append(self.case(index, case, "\n".join(body), types))
            table.append(self.entry(index, case))
        fill = {"HTML": self.text(suite["window"]["html"]), "BASE_URL": self.text(suite["window"]["baseURL"]),
                "WIDTH": str(suite["window"]["width"]), "HEIGHT": str(suite["window"]["height"]),
                "CASES": "\n".join(functions), "TABLE": "\n".join(table)}
        return re.sub(r"@(\w+)@", lambda m: fill[m.group(1)], self.TEMPLATE)


def scan_methods(text, pattern, call):
    """`{C function: method name}` of a source file: `pattern` finds a method (its name and body), `call` the C functions."""
    found = {}
    for match in re.finditer(pattern, text, flags=re.S | re.M):
        for function in re.findall(call, match.group("body")):
            found.setdefault((match.group("owner"), function), match.group("name"))
    return found


# ---- C ----------------------------------------------------------------------------------------------------------------


class C(Backend):
    TEMPLATE = r"""/* Written by bindings/conformance/web_cases.py from web-cases.json. Do not edit. */
#include <margen/margen.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int32_t margen_testing_live_objects(void);
int32_t margen_testing_live_strings(void);
void margen_testing_enable(void);

/* A string of the suite: its bytes and their number, because a text may hold a NUL. */
#define TEXT(bytes, length) ((margen_str) { bytes, length })
#define NO_TEXT ((margen_str) { NULL, 0 })

static char message[512];

/* Ends the case: what it holds stays behind, which does not matter for a case that failed. */
#define FAIL(step, ...) \
    do { \
        int used = snprintf(message, sizeof message, "step %d: ", step); \
        snprintf(message + used, sizeof message - (size_t)used, __VA_ARGS__); \
        return false; \
    } while (0)

/* The name of the last error, such as "SyntaxError". */
static const char* last_error(void)
{
    static char name[64];
    margen_string error = margen_last_error_name();
    snprintf(name, sizeof name, "%.*s", (int)error.len, error.data ? error.data : "");
    margen_string_free(error);
    return name;
}

/* Whether the string is the expected one (null included); frees it. */
static bool is_text(margen_string actual, margen_str expected)
{
    bool same = !actual.data == !expected.data && actual.len == expected.len && (!actual.data || !memcmp(actual.data, expected.data, actual.len));
    margen_string_free(actual);
    return same;
}

@CASES@

typedef struct test_case {
    const char* id;
    bool leaves_something;
    bool (*run)(margen_window* v_window, margen_document* v_document);
} test_case;

static const test_case cases[] = {
@TABLE@
};

int main(void)
{
    if (!margen_init())
        return 2;
    margen_testing_enable();
    const char* path = getenv("MARGEN_WEB_CONFORMANCE_REPORT");
    FILE* report = fopen(path ? path : "web-conformance.txt", "w");
    if (!report)
        return 2;
    int failed = 0;
    size_t count = sizeof cases / sizeof cases[0];
    for (size_t i = 0; i < count; i++) {
        int32_t before = margen_testing_live_objects();
        margen_window_init init;
        margen_window_init_default(&init);
        const margen_engine engines[] = { MARGEN_ENGINE_STYLE };
        init.html = @HTML@;
        init.base_url = @BASE_URL@;
        init.width = @WIDTH@;
        init.height = @HEIGHT@;
        init.engines = engines;
        init.engine_count = 1;
        margen_window* window = NULL;
        if (margen_window_new(&init, &window) != MARGEN_OK)
            return 2;
        margen_document* document = margen_window_document(window);
        bool ok = cases[i].run(window, document);
        margen_document_release(document);
        margen_window_release(window);
        bool left = margen_testing_live_objects() != before || margen_testing_live_strings() != 0;
        if (ok && left != cases[i].leaves_something) {
            ok = false;
            snprintf(message, sizeof message, "%s", left ? "engine objects or strings leaked" : "it leaves nothing behind any more: remove leavesBehind from the case");
        }
        if (ok) {
            fprintf(report, "ok %s\n", cases[i].id);
        } else {
            failed++;
            fprintf(report, "not ok %s %s\n", cases[i].id, message);
            fprintf(stderr, "FAILED %s: %s\n", cases[i].id, message);
        }
    }
    fclose(report);
    printf("c: %zu cases of the web suite passed, %d failed\n", count - (size_t)failed, failed);
    return failed != 0;
}
"""

    def text(self, value):
        literal, length = c_text(value)
        return f"TEXT({literal}, {length})"

    def case(self, index, case, body, types):
        # A downcast gives the same reference under another type, not one of its own.
        borrowed = {"window", "document"} | {step["as"][1:] for step in case["steps"] if step["op"] == "downcast" and "as" in step}
        released = [f"    margen_{self.stem(types[name])}_release({identifier(name)});" for name in types if name not in borrowed]
        unused = "\n".join(f"    (void)v_{name};" for name in ("window", "document") if f"v_{name}" not in body)
        return "\n".join(filter(None, [f"/* {case['id']}: {case['summary']} */", f"static bool case_{index}(margen_window* v_window, margen_document* v_document)\n{{", unused, body, *released, "    return true;\n}\n"]))

    def entry(self, index, case):
        return f'    {{ "{case["id"]}", {"true" if "leavesBehind" in case else "false"}, case_{index} }},'

    def stem(self, interface):
        return "window" if interface == "Window" else self.api.interfaces[interface]["c"].removeprefix("margen_")

    def pointer(self, variable, interface):
        """A handle of an interface and its ancestors is the same pointer, so an upcast is a cast."""
        return f"(margen_{self.stem(interface)}*){identifier(variable)}"

    def argument(self, value, of, omittable, default, before):
        kind = of["kind"]
        if value is LEFT_OUT and not omittable:
            value = default_of(default)
        absent = value is None or value is LEFT_OUT
        if kind == "string":
            return "NO_TEXT" if absent else self.text(value)
        if kind == "bool" and omittable:
            return f"(margen_optional_bool) {{ {'false, false' if absent else 'true, ' + str(value).lower()} }}"
        if kind == "interface":
            return "NULL" if absent else self.pointer(value, of["name"])
        if absent:
            return "NULL"
        if kind == "bool":
            return "true" if value else "false"
        if kind in ("u16", "i32", "u32", "f32", "f64"):
            return str(value)
        if kind == "sequence":
            item = of["of"]
            if item["kind"] == "string":
                before.append(f"const margen_str items[] = {{ {', '.join(self.text(v) for v in value)} }};")
                return f"(margen_str_slice) {{ items, {len(value)} }}"
            union = f"margen_{item['name']}"
            entries = [f".tag = {union.upper()}_NODE, .value.node = {self.pointer(v, 'Node')}" if is_variable(v)
                       else f".tag = {union.upper()}_STRING, .value.string = {self.text(v)}" for v in value]
            before.append(f"const {union} items[] = {{ {', '.join(f'{{ {e} }}' for e in entries)} }};")
            return f"({union}_slice) {{ items, {len(value)} }}"
        raise SuiteError(f"the C program cannot pass {value!r} as {of}")

    def result_type(self, of):
        return {"string": "margen_string", "bool": "bool", "u16": "uint16_t", "u32": "uint32_t", "i32": "int32_t", "f32": "float", "f64": "double",
                "u64": "uint64_t"}.get(of["kind"]) or f"margen_{self.stem(of['name'])}*"

    def step(self, number, step):
        op = step.step["op"]
        before, after = [], []
        returns = step.returns
        name = identifier(step.name) if step.name else "result"
        if step.kind == "downcast":
            call = f"margen_{self.stem(step.target)}_downcast({self.pointer(step.on, step.root)})"
        else:
            arguments = [self.pointer(step.on, step.owner)] if step.on else []
            arguments += [self.argument(*argument, before) for argument in step.arguments]
            call = f"{step.function['c']}({', '.join(arguments + (['&' + name] if step.can_fail and returns else []))})"
        lines = []
        outside = []
        if returns and step.can_fail:
            (outside if step.name else before).append(f"{self.result_type(returns)} {name}{' = NULL' if returns['kind'] == 'interface' else ''};")
        elif returns and step.name:
            outside.append(f"{self.result_type(returns)} {name} = {call};")
        elif returns:
            before.append(f"{self.result_type(returns)} {name} = {call};")
        if step.throws:
            code = step.throws["code"]
            after += [f"margen_status status = {call};", f'if (status != {code}) FAIL({number}, "{op}: status %d, expected {code}", (int)status);',
                      f'if (strcmp(last_error(), "{step.throws["name"]}")) FAIL({number}, "{op}: another error than {step.throws["name"]}");']
        elif step.can_fail:
            after.append(f'if ({call} != MARGEN_OK) FAIL({number}, "{op}: %s", last_error());')
        if step.name:
            after.append(f'if (!{name}) FAIL({number}, "{op} gave null");')
        if step.expects:
            after.append(self.expect(number, op, name, returns, step.expected))
        if returns and returns["kind"] == "interface" and not step.name and not step.throws and step.kind != "downcast":
            after.append(f"margen_{self.stem(returns['name'])}_release({name});")
        lines += [f"    {line}" for line in outside]
        lines += ["    {", *(f"        {line}" for line in before + after), "    }"]
        return "\n".join(lines)

    def expect(self, number, op, name, returns, expected):
        kind = returns["kind"]
        if kind == "string":
            return f'if (!is_text({name}, {"NO_TEXT" if expected is None else self.text(expected)})) FAIL({number}, "{op}: another text than expected");'
        if kind == "interface":
            wanted = "NULL" if expected is None else f"(void*){identifier(expected)}"
            return f'if ((void*){name} != {wanted}) FAIL({number}, "{op}: another object than expected");'
        wanted = str(expected).lower() if isinstance(expected, bool) else str(expected)
        return f'if ({name} != {wanted}) FAIL({number}, "{op}: got %g, expected {wanted}", (double){name});'


# ---- C++ --------------------------------------------------------------------------------------------------------------


class Cpp(Backend):
    TEMPLATE = r"""// Written by bindings/conformance/web_cases.py from web-cases.json. Do not edit.
#include <margen/margen.hpp>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

extern "C" {
int32_t margen_testing_live_objects(void);
int32_t margen_testing_live_strings(void);
void margen_testing_enable(void);
}

using namespace std::string_view_literals;

// A step whose result is not the expected one.
template<typename Actual, typename Expected> void expect(int step, const char* op, const Actual& actual, const Expected& expected)
{
    if (actual == expected)
        return;
    std::ostringstream text;
    text << "step " << step << " " << op << ": another result than expected";
    throw std::runtime_error(text.str());
}

// The object a step must give.
template<typename T> T need(int step, const char* op, std::optional<T> found)
{
    if (!found)
        throw std::runtime_error("step " + std::to_string(step) + " " + op + " gave nothing");
    return *std::move(found);
}

// A step that must throw the web's error.
template<typename Call> void expect_error(int step, const char* op, int code, std::string_view name, Call call)
{
    try {
        call();
    } catch (const margen::DomException& error) {
        expect(step, op, error.code(), code);
        expect(step, op, std::string_view(error.name()), name);
        return;
    }
    throw std::runtime_error("step " + std::to_string(step) + " " + op + " did not throw");
}

@CASES@
struct TestCase {
    const char* id;
    bool leaves_something;
    void (*run)(const margen::Window& v_window, const margen::Document& v_document);
};

static const TestCase cases[] = {
@TABLE@
};

int main()
{
    margen_init();
    margen_testing_enable();
    const char* path = std::getenv("MARGEN_WEB_CONFORMANCE_REPORT");
    std::ofstream report(path ? path : "web-conformance.txt");
    int failed = 0;
    for (const TestCase& test : cases) {
        const int32_t before = margen_testing_live_objects();
        std::string message;
        try {
            margen::Window window({
                .html = std::string(@HTML@),
                .base_url = std::string(@BASE_URL@),
                .width = @WIDTH@,
                .height = @HEIGHT@,
                .engines = { margen::Engine::Style },
            });
            test.run(window, window.document());
        } catch (const std::exception& error) {
            message = error.what();
        }
        const bool left = margen_testing_live_objects() != before || margen_testing_live_strings() != 0;
        if (message.empty() && left != test.leaves_something)
            message = left ? "engine objects or strings leaked" : "it leaves nothing behind any more: remove leavesBehind from the case";
        if (message.empty()) {
            report << "ok " << test.id << '\n';
        } else {
            failed++;
            report << "not ok " << test.id << ' ' << message << '\n';
            std::cerr << "FAILED " << test.id << ": " << message << '\n';
        }
    }
    std::cout << "cpp: " << std::size(cases) - static_cast<size_t>(failed) << " cases of the web suite passed, " << failed << " failed\n";
    return failed != 0;
}
"""

    def __init__(self, api):
        super().__init__(api)
        text = (ROOT / "crates/margen/webapi/margen/web.hpp").read_text(encoding="utf-8")
        self.methods = scan_methods(text, r"^inline [^\n]*?\b(?P<owner>\w+)::(?P<name>\w+)\([^\n]*\n\{(?P<body>.*?)^\}", r"\b(margen_\w+)\(")

    def text(self, value):
        return f"{c_text(value)[0]}sv"

    def case(self, index, case, body, types):
        used = [name if f"v_{name}" in body else "" for name in ("window", "document")]
        parameters = ", ".join(f"const margen::{kind}&{' v_' + name if name else ''}" for kind, name in zip(("Window", "Document"), used))
        return f"// {case['id']}: {case['summary']}\nstatic void case_{index}({parameters})\n{{\n{body}\n}}\n"

    def entry(self, index, case):
        return f'    {{ "{case["id"]}", {"true" if "leavesBehind" in case else "false"}, case_{index} }},'

    def argument(self, value, of):
        kind = of["kind"]
        if kind == "string":
            return "std::nullopt" if value is None else self.text(value)
        if kind == "interface":
            if of.get("nullable"):
                return "nullptr" if value is None else f"&{identifier(value)}"
            return identifier(value)
        if kind == "bool":
            return "true" if value else "false"
        if kind in ("u16", "i32", "u32", "f32", "f64"):
            return str(value)
        if kind == "sequence":
            if of["of"]["kind"] == "string":
                return f"std::vector<std::string_view> {{ {', '.join(self.text(v) for v in value)} }}"
            items = [f"margen::NodeOrString(margen::Node({identifier(v)}))" if is_variable(v) else f"margen::NodeOrString(std::string({self.text(v)}))" for v in value]
            return f"std::vector<margen::NodeOrString> {{ {', '.join(items)} }}"
        raise SuiteError(f"the C++ program cannot pass {value!r} as {of}")

    def step(self, number, step):
        op = f'"{step.step["op"]}"'
        returns = step.returns
        if step.kind == "downcast":
            call = f"margen::{step.target}::downcast({identifier(step.on)})"
        else:
            # Arguments that may be left out are left out: C++ has an overload without them.
            arguments = [self.argument(value, of) for value, of, *_ in step.arguments if value is not LEFT_OUT]
            c = step.function["c"]
            method = "get_computed_style" if step.owner == "Window" else self.methods[(step.owner, c)]
            call = f"{identifier(step.on) + '.' if step.on else f'margen::{step.owner}::'}{method}({', '.join(arguments)})"
        if step.throws:
            return f'    expect_error({number}, {op}, {step.throws["code"]}, "{step.throws["name"]}"sv, [&] {{ static_cast<void>({call}); }});'
        nullable = bool(returns and returns.get("nullable"))
        if step.name:
            value = f"need({number}, {op}, {call})" if nullable else call
            line = f"    const auto {identifier(step.name)} = {value};"
            return line + (f"\n    static_cast<void>({identifier(step.name)});")
        if not step.expects:
            return f"    {'static_cast<void>(' + call + ')' if returns else call};"
        expected = step.expected
        if returns["kind"] == "interface":
            if expected is None:
                return f"    expect({number}, {op}, {call}.has_value(), false);"
            value = f"need({number}, {op}, {call})" if nullable else call
            return f"    expect({number}, {op}, static_cast<const void*>({value}.as_raw()), static_cast<const void*>({identifier(expected)}.as_raw()));"
        if expected is None:
            return f"    expect({number}, {op}, {call}.has_value(), false);"
        if returns["kind"] == "string":
            value = f"need({number}, {op}, {call})" if nullable else call
            return f"    expect({number}, {op}, {value}, {self.text(expected)});"
        wanted = {True: "true", False: "false"}[expected] if isinstance(expected, bool) else f"static_cast<decltype({call})>({expected})"
        return f"    expect({number}, {op}, {call}, {wanted});"


# ---- Rust -------------------------------------------------------------------------------------------------------------


class Rust(Backend):
    TEMPLATE = r"""// Written by bindings/conformance/web_cases.py from web-cases.json. Do not edit.
#![allow(unused_imports)] // the traits are imported as a whole

use margen::cssom::*;
use margen::dom::*;
use margen::html::*;
use margen::svg::*;
use margen::{DomException, Engine, Window, WindowInit};
use std::fmt::Write as _;

extern "C" {
    fn margen_testing_enable();
    fn margen_testing_live_objects() -> i32;
    fn margen_testing_live_strings() -> i32;
}

type Outcome = Result<(), String>;

/// The result of a step that must succeed.
fn ok<T>(step: usize, op: &str, result: Result<T, DomException>) -> Result<T, String> {
    result.map_err(|error| format!("step {step} {op}: {error}"))
}

/// The object a step must give.
fn need<T>(step: usize, op: &str, found: Option<T>) -> Result<T, String> {
    found.ok_or_else(|| format!("step {step} {op} gave nothing"))
}

/// A step's result must be the expected one.
fn expect<T: PartialEq + std::fmt::Debug>(step: usize, op: &str, actual: T, expected: T) -> Outcome {
    if actual == expected {
        return Ok(());
    }
    Err(format!("step {step} {op}: got {actual:?}, expected {expected:?}"))
}

/// A step that must fail with the web's error.
fn expect_error<T>(step: usize, op: &str, result: Result<T, DomException>, code: i32, name: &str) -> Outcome {
    match result {
        Ok(_) => Err(format!("step {step} {op} did not fail")),
        Err(error) => expect(step, op, (error.code as i32, error.name.to_string()), (code, name.to_string())),
    }
}

@CASES@
type Run = fn(&Window, &Document) -> Outcome;
const CASES: &[(&str, bool, Run)] = &[
@TABLE@
];

fn run(leaves_something: bool, case: Run) -> Outcome {
    let before = unsafe { margen_testing_live_objects() };
    {
        let window = Window::new(WindowInit {
            html: Some(@HTML@.into()),
            base_url: Some(@BASE_URL@.into()),
            width: @WIDTH@,
            height: @HEIGHT@,
            engines: vec![Engine::Style],
            ..Default::default()
        })
        .map_err(|error| error.to_string())?;
        case(&window, &window.document())?;
    }
    let left = unsafe { margen_testing_live_objects() != before || margen_testing_live_strings() != 0 };
    match (left, leaves_something) {
        (true, false) => Err("engine objects or strings leaked".into()),
        (false, true) => Err("it leaves nothing behind any more: remove leavesBehind from the case".into()),
        _ => Ok(()),
    }
}

fn main() {
    margen::init();
    unsafe { margen_testing_enable() };
    let mut report = String::new();
    let mut failed = 0;
    for (id, leaves_something, case) in CASES {
        match run(*leaves_something, *case) {
            Ok(()) => writeln!(report, "ok {id}").unwrap(),
            Err(message) => {
                failed += 1;
                writeln!(report, "not ok {id} {message}").unwrap();
                eprintln!("FAILED {id}: {message}");
            }
        }
    }
    let path = std::env::var("MARGEN_WEB_CONFORMANCE_REPORT").unwrap_or_else(|_| "web-conformance.txt".into());
    std::fs::write(path, report).expect("the report can be written");
    println!("rust: {} cases of the web suite passed, {failed} failed", CASES.len() - failed);
    std::process::exit(i32::from(failed != 0));
}
"""

    def __init__(self, api):
        super().__init__(api)
        text = "\n".join(path.read_text(encoding="utf-8") for path in sorted(ROOT.glob("crates/*/webapi/rust/*.rs")))
        self.types = {name.lower(): name for name in re.findall(r"^pub struct (\w+)", text, flags=re.M)}
        self.methods = {}
        for block in re.finditer(r"^impl (?:\w+ for )?(\w+) \{\n(.*?)^\}", text, flags=re.S | re.M):
            for method in re.finditer(r"^    (?:pub )?fn (\w+)(?:<.*?>)?\((.*?)^    \}", block.group(2), flags=re.S | re.M):
                signature = method.group(2).split("{\n")[0]
                for function in re.findall(r"\bffi::(margen_\w+)\(", method.group(2)):
                    self.methods.setdefault((block.group(1).lower(), function), (method.group(1), "-> Result<" in signature))

    def text(self, value):
        return '"' + "".join(c if 32 <= ord(c) < 127 and c not in '"\\' else f"\\u{{{ord(c):x}}}" for c in value) + '"'

    def case(self, index, case, body, types):
        window, document = (f"v_{name}" if f"v_{name}" in body else f"_{name}" for name in ("window", "document"))
        return f"/// {case['id']}: {case['summary']}\nfn case_{index}({window}: &Window, {document}: &Document) -> Outcome {{\n{body}\n    Ok(())\n}}\n"

    def entry(self, index, case):
        return f'    ("{case["id"]}", {"true" if "leavesBehind" in case else "false"}, case_{index}),'

    def argument(self, value, of, omittable, default):
        kind = of["kind"]
        optional = omittable or of.get("nullable")
        if value is LEFT_OUT:
            value = None if optional else default_of(default)
        if value is None:
            return "None"
        if kind == "string":
            return f"Some({self.text(value)})" if optional else self.text(value)
        if kind == "interface":
            # A child class's reference is one of its parent's by dereferencing, which needs the type written out.
            reference = f"{{ let object: &{self.types[of['name'].lower()]} = &{identifier(value)}; object }}"
            return f"Some({reference})" if optional else reference
        if kind == "bool":
            return f"Some({str(value).lower()})" if optional else str(value).lower()
        if kind in ("f32", "f64"):
            return str(float(value))
        if kind in ("u16", "i32", "u32"):
            return str(value)
        if kind == "sequence":
            if of["of"]["kind"] == "string":
                return f"&[{', '.join(self.text(v) for v in value)}]"
            items = [f"NodeOrString::Node({{ let node: &Node = &{identifier(v)}; node.clone() }})" if is_variable(v) else f"NodeOrString::String({self.text(v)}.into())" for v in value]
            return f"&[{', '.join(items)}]"
        raise SuiteError(f"the Rust program cannot pass {value!r} as {of}")

    def step(self, number, step):
        op = f'"{step.step["op"]}"'
        returns = step.returns
        nullable = bool(returns and returns.get("nullable"))
        if step.kind == "downcast":
            call, fails = f"{self.types[step.target.lower()]}::downcast(&{identifier(step.on)})", False
        else:
            arguments = [self.argument(*argument) for argument in step.arguments]
            if step.owner == "Window":
                method, fails = "get_computed_style", True
            else:
                method, fails = self.methods[(step.owner.lower(), step.function["c"])]
            owner = f"{identifier(step.on)}." if step.on else f"{self.types.get(step.owner.lower(), 'Css')}::"
            call = f"{owner}{method}({', '.join(arguments)})"
        if step.throws:
            return f'    expect_error({number}, {op}, {call}, {step.throws["code"]}, "{step.throws["name"]}")?;'
        value = f"ok({number}, {op}, {call})?" if fails else call
        if step.name:
            found = f"need({number}, {op}, {value})?" if nullable else value
            return f"    let {identifier(step.name)} = {found};\n    let _ = &{identifier(step.name)};"   # may be unused
        if not step.expects:
            return f"    {value};" if not returns else f"    let _ = {value};"
        expected = step.expected
        if returns["kind"] == "interface":
            if expected is None:
                return f"    expect({number}, {op}, {value}.is_none(), true)?;"
            found = f"need({number}, {op}, {value})?" if nullable else value
            return f"    expect({number}, {op}, {found}.as_raw() as usize, {identifier(expected)}.as_raw() as usize)?;"
        if returns["kind"] == "string":
            wanted = "None" if expected is None else f"Some({self.text(expected)}.to_string())" if nullable else f"{self.text(expected)}.to_string()"
            return f"    expect({number}, {op}, {value}, {wanted})?;"
        wanted = float(expected) if returns["kind"] in ("f32", "f64") else str(expected).lower()
        return f"    expect({number}, {op}, {value}, {wanted})?;"


def load():
    return json.loads((HERE / "web-cases.json").read_text(encoding="utf-8"))


def validate(suite):
    """The problems of the case file: what the generators would refuse, and what every case must have."""
    problems, seen = [], set()
    for case in suite["cases"]:
        identity = case.get("id", "?")
        if not re.fullmatch(r"[a-z]+\.[a-z0-9-]+", identity) or identity.split(".")[0] != case.get("area"):
            problems.append(f"{identity}: the id must be area.lower-case-words")
        if identity in seen:
            problems.append(f"{identity}: duplicate id")
        seen.add(identity)
        if not case.get("summary") or not case.get("steps"):
            problems.append(f"{identity}: a case needs a summary and steps")
    api = Api()
    for backend in (C, Cpp, Rust):
        try:
            backend(api).program(suite)
        except SuiteError as error:
            problems.append(str(error))
            break
    return problems


def main(argv):
    backends = {"c": C, "cpp": Cpp, "rust": Rust}
    if argv == ["--validate"]:
        problems = validate(load())
        for problem in problems:
            print(f"web suite: {problem}", file=sys.stderr)
        return 1 if problems else 0
    if len(argv) != 2 or argv[0] not in backends:
        print(__doc__)
        return 2
    Path(argv[1]).write_text(backends[argv[0]](Api()).program(load()), encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
