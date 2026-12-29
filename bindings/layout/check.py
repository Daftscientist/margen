#!/usr/bin/env python3
"""Fails when a binding's struct layout differs from the C header's.

Python (ctypes) and Bun (bun:ffi) declare the C structs themselves: margen-bindgen writes those of the dictionaries, unions
and callbacks (`python/src/margen/_web_abi.py`, `js/lib/bun/abi.js`), and the strings, lists and `margen_window_init` are
written by hand. A struct that is smaller than the engine's makes the engine's `margen_*_default` write past the buffer
(memory corruption that shows only under another allocator), so every one of them is compared with what a C compiler says:

  - the C reference: this script writes a C program that prints `sizeof` and `offsetof` of every member, and compiles it
    against the real headers (crates/*/webapi/margen, crates/margen/include); the test double's headers
    (bindings/testdouble/include) must agree for the structs they declare;
  - Python: `ctypes.sizeof` and the field offsets;
  - Bun: `js/test/layout.js`, which computes the offsets with the backend's own code.

The list of structs is margen-bindgen's description of the API (crates/margen/webapi/api.json), so a new one is compared
without anyone adding it here. Usage: check.py [--languages python,js] [--require-bun]
"""

import argparse
import ctypes
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
BINDINGS = HERE.parent
ROOT = BINDINGS.parent

REAL_INCLUDES = [ROOT / "crates" / part for part in (
    "margen/include", "domtree/webapi", "markdom/webapi", "svgdom/webapi", "cssstyle/webapi", "boxlayout/webapi", "animtimeline/webapi",
    "loader/include", "internal/margen-abi/include")]
DOUBLE_INCLUDES = [BINDINGS / "testdouble" / "include"]

API = ROOT / "crates" / "margen" / "webapi" / "api.json"
WINDOW_INIT = ["struct_size", "html", "content_type", "base_url", "width", "height", "device_pixel_ratio", "media_type",
               "color_scheme", "engines", "engine_count", "load_hook", "load_cors", "load_csp", "load_limits"]


def wanted():
    """`{c_name: {"members": [names], "python": (module, class)}}` for every struct to compare."""
    api = json.loads(API.read_text(encoding="utf-8"))
    out = {}
    for d in api["dictionaries"]:
        members = ["struct_size"]
        for field in d["fields"]:
            members += [field["flag"]] if field["flag"] else []
            members.append(field["c"])
        if d["input"]:
            out[d["c"]] = {"members": members, "python": ("_web_abi", None)}
        if d["output"]:
            out[d["c"] + "_result"] = {"members": [field["c"] for field in d["fields"]], "python": ("_web_abi", None)}
    for u in api["unions"]:
        for name, used in ((u["c"], u["input"]), (u["c"] + "_result", u["output"])):
            if used:
                out[name] = {"members": ["tag", "value"], "python": ("_web_abi", None)}
    for c in api["callbacks"]:
        out[c["c"]] = {"members": ["invoke", "user_data", "free_user_data"], "python": ("_web_abi", None)}
    for c, cls, members in (
        ("margen_str", "Str", ["data", "len"]), ("margen_string", "OwnedString", ["data", "len"]),
        ("margen_str_slice", "Slice", ["items", "len"]), ("margen_node_or_string_slice", "Slice", ["items", "len"]),
        ("margen_string_array", "Array", ["items", "len"]), ("margen_element_array", "Array", ["items", "len"]),
        ("margen_optional_u32", "OptionalU32", ["has_value", "value"]),
        ("margen_optional_bool", "OptionalBool", ["has_value", "value"]),
        ("margen_optional_f64", "OptionalF64", ["has_value", "value"]),
    ):
        out[c] = {"members": members, "python": ("_runtime", cls)}
    out["margen_window_init"] = {"members": WINDOW_INIT, "python": ("window", "_WindowInitC")}
    return out


def c_reference(structs, includes, headers):
    """Compiles and runs a program printing the layout of every struct with the compiler of these headers."""
    lines = ["#include <stddef.h>", "#include <stdio.h>", *(f"#include <{h}>" for h in headers), "int main(void) {"]
    for name, info in structs.items():
        lines.append(f'  printf("{name} %zu", sizeof({name}));')
        for member in info["members"]:
            lines.append(f'  printf(" {member}=%zu", offsetof({name}, {member}));')
        lines.append('  printf("\\n");')
    lines += ["  return 0;", "}"]
    with tempfile.TemporaryDirectory() as tmp:
        source, binary = Path(tmp) / "layout.c", Path(tmp) / "layout"
        source.write_text("\n".join(lines) + "\n", encoding="utf-8")
        cc = os.environ.get("CC", "cc")
        command = [cc, "-std=c11", "-Wall", "-Werror", *(f"-I{i}" for i in includes), str(source), "-o", str(binary)]
        subprocess.run(command, check=True)
        output = subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout
    result = {}
    for line in output.splitlines():
        name, size, *members = line.split()
        result[name] = {"size": int(size), "offsets": {m.split("=")[0]: int(m.split("=")[1]) for m in members}}
    return result


def python_layouts(structs):
    sys.path.insert(0, str(BINDINGS / "python" / "src"))
    import importlib
    result = {}
    for name, info in structs.items():
        module, cls = info["python"]
        module = importlib.import_module(f"margen.{module}")
        c = getattr(module, cls) if cls else module.STRUCTS.get(name)
        if c is None:
            result[name] = {"size": 0, "offsets": {}, "error": "is not declared"}
            continue
        offsets = {m: getattr(c, m).offset for m in info["members"] if hasattr(c, m)}
        result[name] = {"size": ctypes.sizeof(c), "offsets": offsets}
        declared = [f[0] for f in c._fields_]
        if declared != info["members"]:
            result[name]["error"] = f"declares members {declared}, the header has {info['members']}"
    return result


def js_layouts(structs, require_bun):
    runtime = shutil.which("bun") or shutil.which("node")
    if require_bun and not shutil.which("bun"):
        raise SystemExit("layout check: bun is not installed, but --require-bun was given")
    if not runtime:
        return None
    out = subprocess.run([runtime, str(BINDINGS / "js" / "test" / "layout.js")], check=True, capture_output=True,
                         text=True).stdout
    raw = json.loads(out)
    return {name: raw[name] for name in structs if name in raw}, os.path.basename(runtime)


GENERATED = {name for name, info in wanted().items() if info["python"][0] == "_web_abi"}


def compare(label, reference, actual, problems):
    for name, expected in reference.items():
        if name not in actual and label.startswith("js"):
            if name in GENERATED:
                problems.append(f"{label}: {name} is not declared")
            continue   # a struct Bun does not declare (strings and lists are passed as two words)
        got = actual.get(name)
        if got is None:
            problems.append(f"{label}: no layout for {name}")
            continue
        if got.get("error"):
            problems.append(f"{label}: {name} {got['error']}")
        if got["size"] != expected["size"]:
            problems.append(f"{label}: {name} is {got['size']} bytes, the header's is {expected['size']}")
        for member, offset in expected["offsets"].items():
            if got["offsets"].get(member) != offset:
                problems.append(f"{label}: {name}.{member} is at offset {got['offsets'].get(member)}, the header's is {offset}")


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--languages", default="python,js", help="comma-separated: python, js (Bun's layout code)")
    parser.add_argument("--require-bun", action="store_true", help="fail if bun is not installed (js runs under node otherwise)")
    args = parser.parse_args(argv)
    languages = set(args.languages.split(","))
    structs = wanted()
    problems = []

    web = json.loads(API.read_text(encoding="utf-8"))["headers"]
    real = c_reference(structs, [str(p) for p in REAL_INCLUDES], [*web, "margen/window.h"])
    declared = "".join(p.read_text(encoding="utf-8") for p in DOUBLE_INCLUDES[0].rglob("*.h"))
    shared = {name: info for name, info in structs.items() if re.search(rf"}} {name};|struct {name} {{", declared)}
    double = c_reference(shared, [str(p) for p in DOUBLE_INCLUDES], ["margen/dom.h", "margen/window.h"])
    compare("test double header", {name: real[name] for name in shared}, double, problems)
    checked = ["the test double's headers"]
    if "python" in languages:
        compare("python", real, python_layouts(structs), problems)
        checked.append("python")
    if "js" in languages:
        try:
            found = js_layouts(structs, args.require_bun)
        except subprocess.CalledProcessError as error:
            problems.append(f"js: js/test/layout.js failed: {error.stderr.strip().splitlines()[-1:]}")
            found = None
        if found is None:
            print("layout check: neither bun nor node is installed: the JavaScript layouts were not checked", file=sys.stderr)
        else:
            layouts, runtime = found
            compare(f"js ({runtime})", real, layouts, problems)
            checked.append(f"js on {runtime}")
    for problem in problems:
        print("LAYOUT MISMATCH " + problem, file=sys.stderr)
    if problems:
        return 1
    print(f"layout check: {len(structs)} structs match the C headers in {', '.join(checked)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
