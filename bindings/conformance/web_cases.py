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
    "matchMedia": {
        "c": "margen_window_match_media", "name": "matchMedia", "kind": "operation", "static": False, "document": False, "status": True,
        "params": [{"name": "query", "type": {"kind": "string"}, "optional": False, "omittable": False, "default": None}],
        "returns": {"kind": "interface", "name": "MediaQueryList"},
    },
    "resizeTo": {
        "c": "margen_window_resize_to", "name": "resizeTo", "kind": "operation", "static": False, "document": False, "status": True,
        "params": [{"name": name, "type": {"kind": "u32"}, "optional": False, "omittable": False, "default": None} for name in ("width", "height")],
        "returns": None,
    },
    "runTasks": {
        "c": "margen_window_run_tasks", "name": "runTasks", "kind": "operation", "static": False, "document": False, "status": True,
        "params": [], "returns": {"kind": "bool"},
    },
}


LEFT_OUT = object()


class SuiteError(Exception):
    """The case file says something the API does not have."""


class Api:
    def __init__(self):
        api = json.loads((ROOT / "crates/margen/webapi/api.json").read_text(encoding="utf-8"))
        self.interfaces = {interface["name"]: interface for interface in api["interfaces"]}
        self.unions = api["unions"]
        self.dictionaries = {dictionary["name"]: dictionary for dictionary in api["dictionaries"]}

    def union_field(self, union, interface):
        """The member of a union that holds an object of this interface."""
        members = next(u for u in self.unions if u["name"] == union)["members"]
        for member in members:
            if member["type"]["kind"] == "interface" and self.is_a(interface, member["type"]["name"]):
                return member
        raise SuiteError(f"{union} holds no {interface}")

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
            if function["name"] != ("constructor" if member == "new" else member) or (function["kind"] == "setter") != setter:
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
        self.api = api
        self.types = types   # of the variables so far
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
        self.returns, self.can_fail = None, False
        if step["op"] == "log":
            self.kind = "log"
        elif member == "downcast":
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


def fields_of(api, value, of):
    """The members that `{"dict": {...}}` gives of a dictionary, as `(field, value)` in the order of the API."""
    fields = {field["name"]: field for field in api.dictionaries[of["name"]]["fields"]}
    unknown = set(value["dict"]) - set(fields)
    if unknown:
        raise SuiteError(f"{of['name']} has no {', '.join(sorted(unknown))}")
    return [(field, value["dict"][name]) for name, field in fields.items() if name in value["dict"]]


def callback_of(value):
    """`(name, runs tasks, fails, writes the event's path)` of `{"callback": name, "runsTasks": true}`: README.md says what each does."""
    unknown = set(value) - {"callback", "runsTasks", "fails", "path"}
    if unknown:
        raise SuiteError(f"a callback has no {', '.join(sorted(unknown))}")
    return value["callback"], value.get("runsTasks", False), value.get("fails", False), value.get("path", False)


def identifier(name):
    """`$cardRule` is `card_rule` in the generated programs; no clash with a keyword or with the program's own names."""
    return "v_" + re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", name.lstrip("$")).lower()


def snake(name):
    """`getComputedStyle` is `get_computed_style` in Rust and C++."""
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", name).lower()


def numeral(value, of):
    """A number as the three languages write it: `10.0` for a float or a double. A date is its milliseconds since 1970."""
    if isinstance(value, dict):
        value = value["date"]
    return repr(float(value)) if of["kind"] in ("f32", "f64") else str(value)


NUMBERS = ("i16", "u16", "i32", "u32", "f32", "f64")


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

static char message[8192];

/* What the callbacks wrote since the last "log" step: a line each. */
static char logged[4096];

static void write_log(const char* text)
{
    size_t used = strlen(logged);
    snprintf(logged + used, sizeof logged - used, "%s", text);
}

/* A callback of the suite writes its name and what it was called with. One that runs tasks asks the window to, which must
   fail, and writes the error's name. One that fails writes what the other languages write when the exception is reported: a
   C function has no way to fail. */
typedef struct suite_callback {
    const char* name;
    margen_window* runs_tasks_of;
    bool fails;
    bool writes_path;
} suite_callback;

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

/* Whether the strings are the expected ones. The caller frees them. */
static bool are_texts(margen_string_array actual, const margen_str* expected, size_t count)
{
    if (actual.len != count)
        return false;
    for (size_t i = 0; i < count; i++) {
        if (actual.items[i].len != expected[i].len || memcmp(actual.items[i].data, expected[i].data, expected[i].len))
            return false;
    }
    return true;
}

/* Writes a string and frees it. */
static void write_text(margen_string text)
{
    char line[256];
    snprintf(line, sizeof line, " %.*s", (int)text.len, text.data ? text.data : "");
    margen_string_free(text);
    write_log(line);
}

static void end_line(const suite_callback* callback)
{
    if (callback->runs_tasks_of) {
        bool ran;
        write_log(margen_window_run_tasks(callback->runs_tasks_of, &ran) == MARGEN_OK ? " ran" : " ");
        write_log(last_error());
    }
    write_log("\n");
    if (callback->fails) {
        write_log("reported ");
        write_log(callback->name);
        write_log("\n");
    }
}

static void heard_event(void* data, margen_event* event)
{
    const suite_callback* callback = data;
    write_log(callback->name);
    write_text(margen_event_type(event));
    margen_event_target_array path = { NULL, 0 };
    if (callback->writes_path && margen_event_composed_path(event, &path) == MARGEN_OK) {
        for (size_t i = 0; i < path.len; i++) {
            margen_node* node = margen_node_downcast(path.items[i]);
            if (node)
                write_text(margen_node_node_name(node));
            else
                write_log(" window");
        }
        margen_event_target_array_free(path);
    }
    end_line(callback);
}

static void saw_mutations(void* data, margen_mutation_record_slice records, margen_mutation_observer* observer)
{
    (void)observer;
    const suite_callback* callback = data;
    write_log(callback->name);
    for (size_t i = 0; i < records.len; i++)
        write_text(margen_mutation_record_type(records.items[i]));
    end_line(callback);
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
        logged[0] = 0;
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

    def callback(self, value, before):
        """The user data of a callback. It is in static memory, because the engine may hold the callback longer than the block."""
        name, runs, fails, path = callback_of(value)
        before.append("static suite_callback callback;")
        before.append(f'callback = (suite_callback) {{ {c_text(name)[0]}, {"v_window" if runs else "NULL"}, {"true" if fails else "false"}, {"true" if path else "false"} }};')
        return "&callback"

    def dictionary(self, value, of, before):
        dictionary = self.api.dictionaries[of["name"]]
        before.append(f"{dictionary['c']} init;")
        before.append(f"{dictionary['default_fn']}(&init);")
        for field, given in fields_of(self.api, value, of):
            before.append(f"init.{field['c']} = {self.argument(given, field['type'], False, None, before)};")
            if field["flag"]:
                before.append(f"init.{field['flag']} = true;")
        return "&init"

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
        if kind == "callback":
            return f"({'margen_mutation_callback'}) {{ saw_mutations, {self.callback(value, before)}, NULL }}"
        if kind == "f64" and of.get("nullable"):
            return f"(margen_optional_f64) {{ {'false, 0' if absent else 'true, ' + numeral(value, of)} }}"
        if kind == "sequence" and of["of"]["kind"] == "interface":
            handle = f"margen_{self.stem(of['of']['name'])}"
            if absent:
                return f"({handle}_slice) {{ NULL, 0 }}"
            before.append(f"{handle}* items[] = {{ {', '.join(self.pointer(v, of['of']['name']) for v in value) or 'NULL'} }};")
            return f"({handle}_slice) {{ items, {len(value)} }}"
        if absent:
            return "NULL"
        if kind == "callback_interface":
            before.append(f"margen_event_listener* listener = margen_event_listener_new(heard_event, {self.callback(value, before)}, NULL);")
            return "listener"
        if kind == "dictionary":
            return self.dictionary(value, of, before)
        if kind == "bool":
            return "true" if value else "false"
        if kind in NUMBERS:
            return numeral(value, of)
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
        if of["kind"] == "union":
            return f"margen_{of['name']}_result"
        if of["kind"] == "sequence":
            return "margen_string_array" if of["of"]["kind"] == "string" else f"margen_{self.stem(of['of']['name'])}_array"
        if of["kind"] == "f64" and of.get("nullable"):
            return "margen_optional_f64"
        return {"i16": "int16_t", "string": "margen_string", "bool": "bool", "u16": "uint16_t", "u32": "uint32_t", "i32": "int32_t", "f32": "float", "f64": "double",
                "u64": "uint64_t"}.get(of["kind"]) or f"margen_{self.stem(of['name'])}*"

    def step(self, number, step):
        op = step.step["op"]
        before, after = [], []
        returns = step.returns
        if step.kind == "log":
            lines = c_text("".join(f"{line}\n" for line in step.expected))[0]
            return (f'    if (strcmp(logged, {lines})) FAIL({number}, "the callbacks wrote \\"%s\\"", logged);\n    logged[0] = 0;')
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
            after.append(self.expect(number, op, name, returns, step.expected, step.types))
        if returns and returns["kind"] == "interface" and not step.name and not step.throws and step.kind != "downcast":
            after.append(f"margen_{self.stem(returns['name'])}_release({name});")
        if returns and returns["kind"] in ("sequence", "union") and not step.throws:
            result = self.result_type(returns)
            after.append(f"{result}_free({name});" if returns["kind"] == "sequence" else f"{result}_clear(&{name});")
        if any(line.startswith("margen_event_listener* listener") for line in before):
            after.append("margen_event_listener_release(listener);")
        lines += [f"    {line}" for line in outside]
        lines += ["    {", *(f"        {line}" for line in before + after), "    }"]
        return "\n".join(lines)

    def expect(self, number, op, name, returns, expected, types):
        kind = returns["kind"]
        if kind == "string":
            return f'if (!is_text({name}, {"NO_TEXT" if expected is None else self.text(expected)})) FAIL({number}, "{op}: another text than expected");'
        if kind == "interface":
            wanted = "NULL" if expected is None else f"(void*){identifier(expected)}"
            return f'if ((void*){name} != {wanted}) FAIL({number}, "{op}: another object than expected");'
        fail = f'FAIL({number}, "{op}: another result than expected");'
        if kind == "sequence":
            if expected is None:
                return f"if ({name}.items) {fail}"
            count = len(expected)
            if returns["of"]["kind"] == "string":
                texts = ", ".join(self.text(text) for text in expected) or "NO_TEXT"
                return f"const margen_str wanted[] = {{ {texts} }};\n        if (!are_texts({name}, wanted, {count})) {fail}"
            differs = "".join(f" || (void*){name}.items[{i}] != (void*){identifier(v)}" for i, v in enumerate(expected))
            return f"if (!{name}.items || {name}.len != {count}{differs}) {fail}" if returns.get("nullable") else f"if ({name}.len != {count}{differs}) {fail}"
        if kind == "union":
            tag = f"margen_{returns['name']}".upper()
            if expected is None:
                return f"if ({name}.tag != {tag}_NONE) {fail}"
            field = self.api.union_field(returns["name"], types[expected.lstrip("$")])
            return f"if ({name}.tag != {field['tag_c']} || (void*){name}.value.{field['field']} != (void*){identifier(expected)}) {fail}"
        if kind == "f64" and returns.get("nullable"):
            return f"if ({name}.has_value) {fail}" if expected is None else f"if (!{name}.has_value || {name}.value != {numeral(expected, returns)}) {fail}"
        wanted = str(expected).lower() if isinstance(expected, bool) else numeral(expected, returns)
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

// What the callbacks wrote since the last "log" step: a callback writes its name and what it was called with. One that runs
// tasks asks the window to, which must fail, and writes the error's name. One that fails throws its name, and what is reported
// is written too.
static std::vector<std::string> logged;

struct Suite {
    std::string name;
    const margen::Window* runs_tasks_of = nullptr;
    bool fails = false;
    bool writes_path = false;
};

static void write_report(std::exception_ptr error)
{
    try {
        std::rethrow_exception(error);
    } catch (const std::exception& reported) {
        logged.push_back(std::string("reported ") + reported.what());
    }
}

static void finish(const Suite& callback, std::string line)
{
    if (callback.runs_tasks_of) {
        try {
            callback.runs_tasks_of->run_tasks();
            line += " ran";
        } catch (const margen::DomException& error) {
            line += " " + std::string(error.name());
        }
    }
    logged.push_back(line);
    if (callback.fails)
        throw std::runtime_error(callback.name);
}

static margen::EventListener listener(Suite callback)
{
    return margen::EventListener::create([=](const margen::Event& event) {
        std::string line = callback.name + " " + event.type();
        if (callback.writes_path) {
            for (const auto& target : event.composed_path()) {
                auto node = margen::Node::downcast(target);
                line += " " + (node ? node->node_name() : "window");
            }
        }
        finish(callback, line);
    });
}

static margen::MutationCallback mutation_callback(Suite callback)
{
    return [=](std::span<const margen::MutationRecord> records, const margen::MutationObserver&) {
        std::string line = callback.name;
        for (const auto& record : records)
            line += " " + record.type();
        finish(callback, line);
    };
}

static void expect_log(int step, std::vector<std::string> expected)
{
    if (logged != expected) {
        std::string lines;
        for (const auto& line : logged)
            lines += line + "; ";
        throw std::runtime_error("step " + std::to_string(step) + " the callbacks wrote " + lines);
    }
    logged.clear();
}

// The objects of a step's result, in their order. Two handles are the same object when their pointers are the same.
template<typename T> void expect_objects(int step, const char* op, const std::vector<T>& actual, std::vector<const void*> expected)
{
    std::vector<const void*> pointers;
    for (const auto& object : actual)
        pointers.push_back(object.as_raw());
    expect(step, op, pointers, expected);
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
    margen::set_callback_error_handler(write_report);
    const char* path = std::getenv("MARGEN_WEB_CONFORMANCE_REPORT");
    std::ofstream report(path ? path : "web-conformance.txt");
    int failed = 0;
    for (const TestCase& test : cases) {
        const int32_t before = margen_testing_live_objects();
        std::string message;
        logged.clear();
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

    def member(self, value, of):
        """The value of a dictionary's member, which owns its strings."""
        return f"std::string({self.text(value)})" if of["kind"] == "string" and value is not None else self.argument(value, of)

    def argument(self, value, of, omittable=False):
        kind = of["kind"]
        if kind in ("callback", "callback_interface"):
            name, runs, fails, path = callback_of(value)
            suite = f'{{ {json.dumps(name)}, {"&v_window" if runs else "nullptr"}, {"true" if fails else "false"}, {"true" if path else "false"} }}'
            return f"mutation_callback({suite})" if kind == "callback" else f"&static_cast<const margen::EventListener&>(listener({suite}))"
        if kind == "dictionary":
            fields = ", ".join(f".{field['c']} = {self.member(given, field['type'])}" for field, given in fields_of(self.api, value, of))
            return f"margen::{of['name']} {{ {fields} }}"
        if kind == "string":
            return "std::nullopt" if value is None else self.text(value)
        if kind == "interface":
            if omittable or of.get("nullable"):
                return "nullptr" if value is None else f"&{identifier(value)}"
            return identifier(value)
        if kind == "bool":
            return "true" if value else "false"
        if kind in NUMBERS:
            return "std::nullopt" if value is None else numeral(value, of)
        if kind == "sequence":
            if value is None:
                return "std::nullopt"
            if of["of"]["kind"] == "interface":
                return f"std::vector<margen::{of['of']['name']}> {{ {', '.join(identifier(v) for v in value)} }}"
            if of["of"]["kind"] == "string":
                return f"std::vector<std::string_view> {{ {', '.join(self.text(v) for v in value)} }}"
            items = [f"margen::NodeOrString(margen::Node({identifier(v)}))" if is_variable(v) else f"margen::NodeOrString(std::string({self.text(v)}))" for v in value]
            return f"std::vector<margen::NodeOrString> {{ {', '.join(items)} }}"
        raise SuiteError(f"the C++ program cannot pass {value!r} as {of}")

    def step(self, number, step):
        op = f'"{step.step["op"]}"'
        returns = step.returns
        if step.kind == "log":
            return f"    expect_log({number}, {{ {', '.join(json.dumps(line) for line in step.expected)} }});"
        if step.kind == "downcast":
            call = f"margen::{step.target}::downcast({identifier(step.on)})"
        else:
            # Arguments that may be left out are left out: C++ has an overload without them.
            arguments = [self.argument(value, of, omittable) for value, of, omittable, _ in step.arguments if value is not LEFT_OUT]
            c = step.function["c"]
            method = snake(step.function["name"]) if step.owner == "Window" else self.methods[(step.owner, c)]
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
        if returns["kind"] == "sequence":
            value = f"need({number}, {op}, {call})" if nullable else call
            if returns["of"]["kind"] == "string":
                return f"    expect({number}, {op}, {value}, std::vector<std::string> {{ {', '.join(f'std::string({self.text(text)})' for text in expected)} }});"
            return f"    expect_objects({number}, {op}, {value}, {{ {', '.join(f'{identifier(v)}.as_raw()' for v in expected)} }});"
        if returns["kind"] == "union":
            member = self.api.union_field(returns["name"], step.types[expected.lstrip("$")])["type"]["name"]
            return f"    expect_objects({number}, {op}, std::vector {{ std::get<margen::{member}>(need({number}, {op}, {call})) }}, {{ {identifier(expected)}.as_raw() }});"
        if returns["kind"] == "f64":
            value = f"need({number}, {op}, {call})" if nullable else call
            return f"    expect({number}, {op}, {value}, {numeral(expected, returns)});"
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
use std::sync::Mutex;

extern "C" {
    fn margen_testing_enable();
    fn margen_testing_live_objects() -> i32;
    fn margen_testing_live_strings() -> i32;
}

type Outcome = Result<(), String>;

/// What the callbacks wrote since the last "log" step.
static LOGGED: Mutex<Vec<String>> = Mutex::new(Vec::new());

/// The case's window, for the callbacks: one that owned it would keep it, because the window's document owns the callback.
static WINDOW: Mutex<Option<Window>> = Mutex::new(None);

/// A callback of the suite writes its name and what it was called with. One that runs tasks asks the window to, which must
/// fail, and writes the error's name. One that fails writes what the other languages write when the exception is reported: a
/// panic in a callback ends the program, so a Rust callback handles its errors itself.
#[derive(Clone, Copy)]
struct Suite {
    name: &'static str,
    runs_tasks: bool,
    fails: bool,
    writes_path: bool,
}

fn finish(callback: Suite, mut line: String) {
    let window = if callback.runs_tasks { WINDOW.lock().unwrap().clone() } else { None };
    if let Some(window) = window {
        line += &window.run_tasks().map_or_else(|error| format!(" {}", error.name), |_| " ran".into());
    }
    let mut logged = LOGGED.lock().unwrap();
    logged.push(line);
    if callback.fails {
        logged.push(format!("reported {}", callback.name));
    }
}

fn listener(callback: Suite) -> EventListener {
    EventListener::new(move |event| {
        let mut line = format!("{} {}", callback.name, event.type_());
        for target in if callback.writes_path { event.composed_path().unwrap() } else { Vec::new() } {
            line += &Node::downcast(&target).map_or(" window".into(), |node| format!(" {}", node.node_name()));
        }
        finish(callback, line)
    })
}

fn mutation_callback(callback: Suite) -> impl Fn(&[MutationRecord], &MutationObserver) + Send + 'static {
    move |records, _| {
        let types: String = records.iter().map(|record| format!(" {}", record.type_())).collect();
        finish(callback, format!("{}{types}", callback.name));
    }
}

fn expect_log(step: usize, expected: &[&str]) -> Outcome {
    let logged = std::mem::take(&mut *LOGGED.lock().unwrap());
    if logged == expected {
        return Ok(());
    }
    Err(format!("step {step}: the callbacks wrote {logged:?}, expected {expected:?}"))
}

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
    LOGGED.lock().unwrap().clear();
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
        *WINDOW.lock().unwrap() = Some(window.clone());
        let outcome = case(&window, &window.document());
        *WINDOW.lock().unwrap() = None;
        outcome?;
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

    def member(self, field, value):
        """The value of a dictionary's member, which owns its strings and handles."""
        kind = field["type"]["kind"]
        given = f"{self.text(value)}.into()" if kind == "string" else f"{identifier(value)}.clone().into()" if kind == "interface" else numeral(value, field["type"]) if kind in NUMBERS else str(value).lower()
        return f"Some({given})" if field["default"] is None and not field["required"] else given

    def argument(self, value, of, omittable, default):
        kind = of["kind"]
        optional = omittable or of.get("nullable")
        if value is LEFT_OUT:
            value = None if optional else default_of(default)
        if value is None:
            return "None"
        if kind in ("callback", "callback_interface"):
            name, runs, fails, path = callback_of(value)
            suite = f"Suite {{ name: {self.text(name)}, runs_tasks: {str(runs).lower()}, fails: {str(fails).lower()}, writes_path: {str(path).lower()} }}"
            return f"mutation_callback({suite})" if kind == "callback" else f"Some(&listener({suite}))"
        if kind == "dictionary":
            fields = "".join(f"{field['c']}: {self.member(field, given)}, " for field, given in fields_of(self.api, value, of))
            given = f"&{of['name']} {{ {fields}..Default::default() }}"
            return f"Some({given})" if optional else given
        if kind == "string":
            return f"Some({self.text(value)})" if optional else self.text(value)
        if kind == "interface":
            # A child class's reference is one of its parent's by dereferencing, which needs the type written out.
            reference = f"{{ let object: &{self.types[of['name'].lower()]} = &{identifier(value)}; object }}"
            return f"Some({reference})" if optional else reference
        if kind == "bool":
            return f"Some({str(value).lower()})" if optional else str(value).lower()
        if kind in NUMBERS:
            return f"Some({numeral(value, of)})" if optional else numeral(value, of)
        if kind == "sequence":
            if of["of"]["kind"] == "interface":
                items = ", ".join(f"&{identifier(v)} as &{self.types[of['of']['name'].lower()]}" for v in value)
                return f"Some(&[{items}])" if optional else f"&[{items}]"
            if of["of"]["kind"] == "string":
                return f"&[{', '.join(self.text(v) for v in value)}]"
            items = [f"NodeOrString::Node({{ let node: &Node = &{identifier(v)}; node.clone() }})" if is_variable(v) else f"NodeOrString::String({self.text(v)}.into())" for v in value]
            return f"&[{', '.join(items)}]"
        raise SuiteError(f"the Rust program cannot pass {value!r} as {of}")

    def step(self, number, step):
        op = f'"{step.step["op"]}"'
        returns = step.returns
        nullable = bool(returns and returns.get("nullable"))
        if step.kind == "log":
            return f"    expect_log({number}, &[{', '.join(self.text(line) for line in step.expected)}])?;"
        if step.kind == "downcast":
            call, fails = f"{self.types[step.target.lower()]}::downcast(&{identifier(step.on)})", False
        else:
            arguments = [self.argument(*argument) for argument in step.arguments]
            if step.owner == "Window":
                method, fails = snake(step.function["name"]), True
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
        found = f"need({number}, {op}, {value})?" if nullable and expected is not None else value
        if returns["kind"] == "sequence" and expected is not None:
            if returns["of"]["kind"] == "string":
                return f"    expect({number}, {op}, {found}, vec![{', '.join(f'{self.text(text)}.to_string()' for text in expected)}])?;"
            objects = ", ".join(f"{identifier(v)}.as_raw() as usize" for v in expected)
            return f"    expect({number}, {op}, {found}.iter().map(|object| object.as_raw() as usize).collect(), Vec::<usize>::from([{objects}]))?;"
        if returns["kind"] == "union" and expected is not None:
            union = "".join(word.capitalize() for word in returns["name"].split("_"))
            member = self.types[self.api.union_field(returns["name"], step.types[expected.lstrip("$")])["type"]["name"].lower()]
            return (f"    match {found} {{\n        {union}::{member}(object) => expect({number}, {op}, object.as_raw() as usize, {identifier(expected)}.as_raw() as usize)?,\n"
                    f'        _ => return Err("step {number} {step.step["op"]}: another kind of object".into()),\n    }}')
        if expected is None:
            return f"    expect({number}, {op}, {value}.is_none(), true)?;"
        wanted = str(expected).lower() if isinstance(expected, bool) else numeral(expected, returns)
        return f"    expect({number}, {op}, {found}, {wanted})?;"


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
