#!/usr/bin/env python3
"""Checks that every language has every member of the web API: usage: check.py [--list LANGUAGE] [--rust|--cpp|... FILE]

margen-bindgen describes the API in crates/margen/webapi/api.json: every interface with its members and constants, every
dictionary with its fields, every enumeration with its values, every callback. For each of those, this script looks into
the source of the five supported languages (C, C++, Rust, Python and JavaScript on Bun) and asks whether a program can
reach it there:

  - C: the function is declared in the crate headers;
  - C++, Rust, Python, JavaScript: the class of that interface has a public member that calls that C function. For Python
    and JavaScript, whose names BINDINGS.md fixes, the member must have the name the documentation promises (`query_selector`,
    `querySelector`), and the type stubs (web.pyi, web.d.ts) must declare it too.

It reads the published sources rather than the generator's plan, so a back end that drops a member is found. A member that a
language does not have must be in reasons.json with the reason; an entry there that is no longer true fails as well.
Needs no library and no compiler. The CI job "Generated files are current" runs it through templates/test_parity.py.
"""

import argparse
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
BINDINGS = HERE.parent
ROOT = BINDINGS.parent
API = ROOT / "crates/margen/webapi/api.json"
REASONS = HERE / "reasons.json"

LANGUAGES = ("c", "cpp", "rust", "python", "bun")
C_NAME = re.compile(r"\bmargen_\w+")


def snake(name):
    """The Python name of a web name: `querySelector` is `query_selector`, `innerHTML` is `inner_html`, `is2D` is `is_2d`,
    `getBBox` is `get_bbox`."""
    name = name.replace("BBox", "Bbox")
    name = re.sub(r"([A-Za-z])([0-9]+[A-Z])", r"\1_\2", name)
    name = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", name)
    name = re.sub(r"([a-z])([A-Z])", r"\1_\2", name).lower()
    return name


PYTHON_KEYWORDS = {"is", "as", "for", "in", "from", "class", "default", "import", "global", "not", "with", "pass", "del", "async"}


def python_name(name):
    if name == "toString":
        return "__str__"   # str(range)
    name = snake(name)
    return f"{name}_" if name in PYTHON_KEYWORDS - {"default"} else name


# ---- What the API has ------------------------------------------------------------------------------------------------


def wanted():
    """Every item a language must have: `key -> description`, where the key is what reasons.json names."""
    api = json.loads(API.read_text(encoding="utf-8"))
    items = {}
    for interface in api["interfaces"]:
        name = interface["name"]
        for function in interface["functions"]:
            # An attribute has two functions, and each overload of an operation has its own.
            items[f"{name}.{function['name']} ({function['c']})"] = {"what": "function", "interface": name, **function}
        for constant in interface["constants"]:
            constant = constant if isinstance(constant, dict) else {"name": constant[0]}
            items[f"{name}.{constant['name']}"] = {"what": "constant", "interface": name, "name": constant["name"]}
    for dictionary in api["dictionaries"]:
        if not dictionary["input"]:
            continue
        items[dictionary["name"]] = {"what": "dictionary", "name": dictionary["name"], "c": dictionary["c"]}
        for field in dictionary["fields"]:
            items[f"{dictionary['name']}.{field['name']}"] = {"what": "field", "interface": dictionary["name"], "of": dictionary["c"], **field}
    for enum in api["enums"]:
        for value in enum["values"]:
            items[f"{enum['name']} {value!r}"] = {"what": "value", "interface": enum["name"], "of": enum["c"], "name": value}
    for callback in api["callbacks"]:
        items[callback["name"]] = {"what": "callback", "name": callback["name"], "c": callback["c"]}
    return items


# ---- What each language has: a function from an item to whether it is there --------------------------------------------


def read(paths):
    return "\n".join(path.read_text(encoding="utf-8") for path in paths)


def crate_files(pattern):
    found = sorted(ROOT.glob(pattern))
    if not found:
        raise SystemExit(f"parity check: nothing matches {pattern}")
    return found


def blocks(text, start):
    """The indented (or braced) body of every top-level line that `start` matches: `{first group: text}`, joined when a name
    has several bodies (Rust's `impl` blocks)."""
    found = defaultdict(list)
    name = None
    for line in text.splitlines():
        if line and not line[0].isspace():
            match = start.match(line)
            if match:
                name = next(g for g in match.groups() if g)
                found[name].append(line)
                continue
            if line[0] not in "})" and not re.match(r"(?:public|protected|private):", line):   # C++'s are not indented
                name = None
        if name:
            found[name].append(line)
    return {name: "\n".join(lines) for name, lines in found.items()}


def constant_of(c, value):
    return (c + "_" + re.sub(r"\W", "_", value)).upper()


def in_c():
    text = read(crate_files("crates/*/webapi/margen/*.h"))
    declared = set(re.findall(r"\b(margen_\w+)\(", re.sub(r"/\*.*?\*/", "", text, flags=re.S)))
    structs = {m.group(1): set(re.findall(r"\b(\w+);", m.group(2))) for m in re.finditer(r"^struct (\w+) \{(.*?)^\};", text, flags=re.S | re.M)}
    names = set(re.findall(r"\bMARGEN_\w+|\bmargen_\w+", text))

    def has(item):
        if item["what"] == "function":
            return item["c"] in declared
        if item["what"] == "constant":
            return any(n.endswith("_" + item["name"]) and snake(item["interface"]).replace("_", "") in n.lower().replace("_", "") for n in names)
        if item["what"] == "field":
            return item["c"] in structs.get(item["of"], ())
        if item["what"] == "value":
            return constant_of(item["of"], item["name"]) in names
        return item["c"] in names

    return has


def in_cpp():
    text = (ROOT / "crates/margen/webapi/margen/web.hpp").read_text(encoding="utf-8")
    calls = defaultdict(set)
    for match in re.finditer(r"^inline [^\n]*?\b(\w+)::(\w+)\([^\n]*\n\{(.*?)^\}", text, flags=re.S | re.M):
        calls[match.group(1)].update(C_NAME.findall(match.group(3)))
    classes = blocks(text, re.compile(r"(?:class|struct|enum class) (\w+)\b[^;]*$"))
    for name, body in classes.items():
        calls[name].update(C_NAME.findall(body))

    def has(item):
        body = classes.get(item.get("interface", item["name"]), "")
        if item["what"] == "function":
            return item["c"] in calls[item["interface"]]
        if item["what"] == "constant":
            return re.search(rf"\bconstexpr \w+ {item['name']} =", body) is not None
        if item["what"] == "field":
            return re.search(rf" {item['c']}_?\b(?: \{{\}}| = )", body) is not None
        if item["what"] == "value":
            return constant_of(item["of"], item["name"]) in body
        return bool(body) or f"using {item['name']} =" in text

    return has


def in_rust():
    text = read(crate_files("crates/*/webapi/rust/*.rs"))
    # The members that a higher crate adds to a lower crate's type are in a trait: `impl DocumentHtml for Document`. Those of
    # the standard library (`impl Drop for Document`) call only `_retain` and `_release`, which are not members.
    found = blocks(text, re.compile(r"(?:impl|pub struct|pub enum) (?:\w+ for )?(\w+)\b"))
    by_name = defaultdict(str)
    for name, body in found.items():
        by_name[name.lower()] += body + "\n"
    calls = {name: set(re.findall(r"\bffi::(margen_\w+)\(", body)) for name, body in by_name.items()}

    def has(item):
        name = item.get("interface", item["name"]).lower()
        body = by_name.get(name, "")
        if item["what"] == "function":
            return item["c"] in calls.get(name, ())
        if item["what"] == "constant":
            return f"pub const {item['name']}:" in body
        if item["what"] == "field":
            return re.search(rf"\bpub (?:r#)?{item['c'].rstrip('_')}_?:", body) is not None
        if item["what"] == "value":
            return f'"{item["name"]}"' in body
        if item["what"] == "callback":
            return item["c"] in text and "Fn" in text
        return bool(body)

    return has


def members(body, start):
    """The members of a class: `{name: text of all its definitions}`."""
    found = defaultdict(str)
    name = None
    for line in body.splitlines():
        match = start.match(line)
        if match:
            name = next(g for g in match.groups() if g)
        if name:
            found[name] += line + "\n"
    return found


def typed_language(source, types, class_start, member_start, type_start, type_member_start, name_of, constructor):
    """Python or JavaScript: the member of the documented name calls the function, and the type file declares it."""
    code = {name: members(body, member_start) for name, body in blocks(source, class_start).items()}
    declared_types = {name: members(body, type_member_start) for name, body in blocks(types, type_start).items()}

    def has(item):
        owner = item.get("interface", item["name"])
        name = name_of(item["name"])
        if item["what"] == "function":
            if item["kind"] == "constructor":
                name, typed = constructor
            else:
                typed = name
            return bool(re.search(rf"\b{item['c']}\b", code.get(owner, {}).get(name, ""))) and typed in declared_types.get(owner, {})
        if item["what"] == "constant":
            return item["name"] in declared_types.get(owner, {}) and re.search(rf"\b{item['name']}\b", source) is not None
        if item["what"] == "field":
            return name in declared_types.get(owner, {}) and re.search(rf"\b{name}\b", source) is not None
        if item["what"] == "value":
            return re.search(rf"^(?:export type )?{owner} = [^\n]*[\"']{re.escape(item['name'])}[\"']", types, flags=re.M) is not None and f'"{item["name"]}"' in source
        return re.search(rf"\b{item['name']}\b", types) is not None and re.search(rf"\b{item['name']}\b", source) is not None

    return has


def in_python():
    package = BINDINGS / "python/src/margen"
    definition = re.compile(r"    (?:async )?def (\w+)\(|    (\w+)\s*[:=]")
    return typed_language(
        (package / "web.py").read_text(encoding="utf-8"), (package / "web.pyi").read_text(encoding="utf-8"),
        re.compile(r"class (\w+)\b"), definition, re.compile(r"class (\w+)\b"), definition, python_name, ("__new__", "__init__"))


def in_bun():
    package = BINDINGS / "js/lib"
    code = re.compile(r"  (?:static )?(?:get |set )?(\w+)\([^)]*\) \{")
    types = re.compile(r"  (?:static |readonly |get |set )*(\w+)\??(?:<[^>]*>)?[(:]")
    return typed_language(
        (package / "bun/web.js").read_text(encoding="utf-8"), (package / "web.d.ts").read_text(encoding="utf-8"),
        re.compile(r"class (\w+)\b"), code, re.compile(r"export (?:abstract )?(?:class|interface) (\w+)\b"), types,
        lambda name: name, ("constructor", "constructor"))


# ---- The comparison ---------------------------------------------------------------------------------------------------


def compare(items, has, reasons):
    """Returns `(missing without a reason, recorded reasons that are not true any more)`."""
    missing = {key for key, item in items.items() if not has(item)}
    return sorted(missing - set(reasons)), sorted(set(reasons) - missing)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--list", choices=LANGUAGES, help="also print every item this language does not have, with the reason")
    args = parser.parse_args()
    items = wanted()
    reasons = json.loads(REASONS.read_text(encoding="utf-8"))
    readers = {"c": in_c, "cpp": in_cpp, "rust": in_rust, "python": in_python, "bun": in_bun}
    kinds = defaultdict(int)
    for item in items.values():
        kinds[item["what"]] += 1
    print("the web API: " + ", ".join(f"{count} {kind}s" if kind != "dictionary" else f"{count} dictionaries" for kind, count in kinds.items()))
    failed = False
    for language in LANGUAGES:
        recorded = reasons.get(language, {})
        unexplained, untrue = compare(items, readers[language](), recorded)
        have = len(items) - len(unexplained) - (len(recorded) - len(untrue))
        print(f"{language}: {have} of {len(items)}, {len(recorded)} left out with a reason")
        if args.list == language:
            for key, reason in recorded.items():
                print(f"  {key}: {reason}")
        for key in unexplained:
            print(f"  MISSING {key}")
        for key in untrue:
            print(f"  NOT TRUE any more: {key} is there (or not in the API); take it out of reasons.json")
        failed = failed or bool(unexplained or untrue)
    if failed:
        print("parity check: a language lacks a member without a reason: make margen-bindgen write it, or record why not in bindings/parity/reasons.json")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
