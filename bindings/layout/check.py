#!/usr/bin/env python3
"""Fails when a binding's struct layout differs from the C header's.

Python (ctypes) and Bun (bun:ffi) declare the C structs of dictionaries and unions themselves, from the generated code
(`python/src/margen/dom.py`, `js/lib/backends/dom_ffi.js`) and, for `margen_window_init`, by hand. A struct that is
smaller than the engine's makes the engine's `margen_*_default` write past the buffer (memory corruption that shows
only under another allocator), so every one of them is compared with what a C compiler says:

  - the C reference: this script writes a C program that prints `sizeof` and `offsetof` of every member, and compiles it
    against the real headers (crates/*/webapi/margen, crates/margen/include) and against the test double's
    (bindings/testdouble/include), which must agree with them;
  - Python: `ctypes.sizeof` and the field offsets of the generated `_<Name>C` classes;
  - Bun: `js/test/layout.js`, which loads the generated `dom_ffi.js` with the backend's own layout code.

The struct list is the binding spec's (`templates/sample-dom.json`, written from the header by `templates/sample_spec.py`),
plus margen_window_init and the string structs (Python only: Bun passes strings as two words). Usage: check.py [--languages python,js] [--require-bun]
"""

import argparse
import ctypes
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
BINDINGS = HERE.parent
ROOT = BINDINGS.parent

REAL_INCLUDES = [ROOT / "crates" / part for part in (
    "margen/include", "domtree/webapi", "markdom/webapi", "cssstyle/webapi", "boxlayout/webapi",
    "internal/margen-abi/include")]
DOUBLE_INCLUDES = [BINDINGS / "testdouble" / "include"]

# Structs that are not in the spec. The Python class that declares each, and the members of the C struct to compare.
WINDOW_INIT = ["struct_size", "html", "content_type", "base_url", "width", "height", "device_pixel_ratio", "media_type",
               "color_scheme", "engines", "engine_count"]


def wanted():
    """`{c_name: {"members": [names], "python": (module, class), "js": key}}` for every struct to compare."""
    spec = json.loads((BINDINGS / "templates" / "sample-dom.json").read_text(encoding="utf-8"))
    out = {}
    for d in spec["dictionaries"]:
        out[d["c"]] = {"members": [m["c_field"] for m in d["layout"]], "python": ("dom", f"_{d['name']['idl']}C"),
                       "js": d["c"]}
    for u in spec["unions"]:
        out[u["c"]] = {"members": ["tag", "value"], "python": ("dom", f"_{u['name']['idl']}C"), "js": u["name"]["idl"]}
    for c, cls, members in (("margen_str", "Str", ["data", "len"]), ("margen_string", "OwnedString", ["data", "len"]),
                            ("margen_str_slice", "StrSlice", ["items", "len"])):
        out[c] = {"members": members, "python": ("_runtime", cls), "js": None}
    out["margen_window_init"] = {"members": WINDOW_INIT, "python": ("window", "_WindowInitC"), "js": "margen_window_init",
                                 "header": "margen/window.h"}
    return out


def c_reference(structs, includes):
    """Compiles and runs a program printing the layout of every struct with the compiler of these headers."""
    lines = ["#include <stddef.h>", "#include <stdio.h>", "#include <margen/dom.h>", "#include <margen/window.h>",
             "int main(void) {"]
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
        c = getattr(importlib.import_module(f"margen.{module}"), cls)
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
    return {name: raw.get(info["js"]) for name, info in structs.items() if info["js"]}, os.path.basename(runtime)


def compare(label, reference, actual, problems):
    for name, expected in reference.items():
        if name not in actual and label.startswith("js"):
            continue   # a struct Bun does not declare (strings are passed as two words)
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

    real = c_reference(structs, [str(p) for p in REAL_INCLUDES])
    double = c_reference(structs, [str(p) for p in DOUBLE_INCLUDES])
    compare("test double header", real, double, problems)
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
