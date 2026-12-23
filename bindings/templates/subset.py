"""The part of the web API that the Node, Go, C# and Swift packages bind, in the shape the templates read.

Python and Bun (like Rust, C and C++) have the whole API: margen-bindgen writes them. These four languages are not
supported yet (docs/STUBS.md), and their templates know only some kinds of values. What they bind is worked out here from
margen-bindgen's description of the API (crates/margen/webapi/api.json), with no list of members: a member is in when

  - the C test double (bindings/testdouble), which their tests run against, has its function, and
  - every parameter and the result are of a kind the templates can write (render.py's PARAMETER_KINDS and RETURN_KINDS).

README.md in this directory documents every field of the result.
"""

import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
API = HERE.parents[1] / "crates" / "margen" / "webapi" / "api.json"
DOUBLE_HEADER = HERE.parent / "testdouble" / "include" / "margen" / "dom.h"

# Words that are reserved in at least one of the target languages, as lower camel case. A parameter called one of these
# gets a trailing underscore in `name.local`, so that one template works for every language.
RESERVED = {
    "type", "default", "in", "is", "as", "object", "string", "event", "params", "var", "func", "interface", "class",
    "struct", "enum", "new", "delegate", "base", "this", "self", "init", "return", "range", "map", "chan", "go",
    "select", "switch", "case", "package", "import", "from", "lambda", "global", "del", "pass", "with", "yield",
    "operator", "checked", "fixed", "lock", "ref", "out", "internal", "protected", "public", "private", "static",
    "const", "continue", "break", "for", "if", "else", "while", "do", "try", "catch", "finally", "throw", "null",
    "true", "false", "void", "int", "bool", "double", "float", "long", "short", "char", "byte", "uint", "ulong",
    "let", "where", "protocol", "extension", "subscript", "typealias", "defer", "guard", "repeat", "some", "any",
    "arguments", "eval", "function", "delete", "export", "typeof", "super", "async", "await"
}

# Members of a dictionary's C struct that the bindings do not let a caller set: engine extensions, not the web's. They stay
# in the layout, so the struct has the size the engine expects, and keep the default the library writes.
ENGINE_ONLY = {"trusted", "webkit_trusted_only"}

# What each kind of struct member is in C#, whose generated code declares the structs itself.
CSHARP_TYPES = {"size": "nuint", "bool": "byte", "u32": "uint", "i32": "int", "ptr": "void*", "str": "MargenStr"}
STRUCT_KINDS = {"bool": "bool", "u32": "u32", "enum": "i32", "interface": "ptr", "dictionary": "ptr", "string": "str"}


def to_snake(name):
    """Words split at case changes, acronyms kept together: DOMTokenList is dom_token_list (docs/BINDINGS.md, section 16)."""
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])", "_", name).lower()


def names(name):
    snake = to_snake(name)
    words = snake.split("_")
    camel = words[0] + "".join(w.capitalize() for w in words[1:])
    return {"snake": snake, "camel": camel, "pascal": "".join(w.capitalize() for w in words),
            "local": camel + "_" if camel in RESERVED else camel}


def type_names(name):
    """Names of an interface, dictionary or union: `idl` is the name as the web platform spells it (DOMTokenList), which
    the packages use for class names; the other spellings are for members and files."""
    return {**names(name), "idl": name}


class Subset:
    def __init__(self, api, functions, structs):
        self.api = api
        self.functions = functions
        self.interfaces = {i["name"]: i for i in api["interfaces"] if f"{i['c']}_release" in functions}
        self.dictionaries = {d["name"]: d for d in api["dictionaries"] if d["c"] in structs}
        self.unions = {u["name"]: u for u in api["unions"] if u["c"] in structs}

    def type(self, described, result=False):
        """The templates' form of a type, or None when they have none for it."""
        if described is None:
            return None
        kind, nullable = described["kind"], described.get("nullable", False)
        prefix = "nullable_" if nullable else ""
        if kind == "string":
            return {"kind": prefix + "string"}
        if kind in ("interface", "callback_interface") and described["name"] in self.interfaces:
            return {"kind": prefix + "handle", "interface": described["name"], "c": self.interfaces[described["name"]]["c"]}
        if nullable or (result and kind not in ("bool", "u32")):
            return {"kind": prefix + kind}
        if kind == "dictionary" and described["name"] in self.dictionaries:
            d = self.dictionaries[described["name"]]
            return {"kind": "dict", "interface": d["name"], "snake": to_snake(d["name"]), "c": d["c"], "c_default": d["default_fn"]}
        if kind == "union" and described["name"] in self.unions:
            u = self.unions[described["name"]]
            return {"kind": "union", "interface": names(u["name"])["pascal"], "snake": u["name"], "c": u["c"]}
        if kind == "sequence" and described["of"]["kind"] == "string":
            return {"kind": "str_slice"}
        return {"kind": kind}

    def param(self, p):
        return {"name": names(p["name"]), "type": self.type(p["type"]), "optional": p["optional"], "variadic": p["variadic"]}

    def member(self, f):
        return {"kind": f["kind"], "name": names(f["name"]), "c_name": f["c"], "params": [self.param(p) for p in f["params"]],
                "returns": self.type(f["returns"], result=True), "idl": f["idl"]}

    def interface(self, i, supported):
        root = next(r for r in self.api["interfaces"] if r["name"] == i["root"])
        functions = [f for f in i["functions"] if f["c"] in self.functions]
        constructor = None
        members = []
        for f in functions:
            member = self.member(f)
            if not supported(member):
                continue
            if f["kind"] == "constructor":
                # The engine refuses a null document; the test double makes a new document from nothing for it, so that a
                # language without a Window can still start a test.
                document = {"name": names("document"), "optional": False, "variadic": False,
                            "type": {"kind": "nullable_handle", "interface": "Document", "c": "margen_document"}}
                constructor = {"c_name": f["c"], "params": ([document] if f["document"] else []) + member["params"], "idl": f["idl"]}
            elif not f["static"]:
                members.append(member)
        callback = None
        if i["kind"] == "callback":
            operation = i["operations"][0]
            callback = {
                "c_new": f"{i['c']}_new",
                "fn_type": f"{i['c']}_{to_snake(operation['name'])}_fn",
                "operation": names(operation["name"]),
                "params": [self.param({**p, "optional": False, "variadic": False}) for p in operation["params"]],
                "idl": f"callback interface {i['name']}",
            }
        return {
            "name": type_names(i["name"]),
            "c": i["c"],
            "parent": {"name": type_names(i["parent"]), "c": self.interfaces[i["parent"]]["c"]} if i["parent"] else None,
            "is_root": i["parent"] is None,
            "root": {"name": type_names(root["name"]), "c": root["c"]},
            # Every handle of one object holds the same address, so the root's retain and release work for all of them.
            "retain_fn": f"{root['c']}_retain",
            "release_fn": f"{root['c']}_release",
            "own_retain_fn": f"{i['c']}_retain",
            "downcast_fn": i["downcast"],
            "constructor": constructor,
            "callback": callback,
            "members": members,
        }

    def dictionary(self, d):
        layout = [layout_entry("struct_size", "size")]
        fields = []
        for f in d["fields"]:
            if f["flag"]:
                layout.append(layout_entry(f["flag"], "bool"))
            layout.append(layout_entry(f["c"], STRUCT_KINDS[f["type"]["kind"]]))
            if f["type"] != {"kind": "bool"} or f["c"] in ENGINE_ONLY:
                continue
            fields.append({"name": names(f["name"]), "c_field": f["c"], "type": {"kind": "bool"},
                           "default": None if f["flag"] else f["default"] == "true", "has_flag": f["flag"],
                           "has_flag_name": names(f["flag"]) if f["flag"] else None})
        return {"name": type_names(d["name"]), "c": d["c"], "c_default": d["default_fn"], "idl": f"dictionary {d['name']}",
                "layout": layout, "fields": fields}

    def union(self, u, supported_kinds):
        members = []
        for m in u["members"]:
            type_ = self.type(m["type"])
            if type_["kind"] in supported_kinds:
                name = m["type"].get("name", m["type"]["kind"])
                members.append({"name": names(name), "c_field": m["field"], "c_name": names(m["field"]),
                                "tag_const": m["tag_c"], "tag_value": m["tag"], "type": type_})
        return {"name": {**names(u["name"]), "idl": names(u["name"])["pascal"]}, "c": u["c"], "idl": u["idl"],
                "value_layout": [layout_entry(m["field"], STRUCT_KINDS[m["type"]["kind"]]) for m in u["members"]], "members": members}


def layout_entry(c_field, kind):
    return {"name": names(c_field), "c_field": c_field, "kind": kind, "cs": CSHARP_TYPES[kind]}


def build(parameter_kinds, return_kinds, union_member_kinds):
    """The binding spec: see README.md."""
    header = DOUBLE_HEADER.read_text(encoding="utf-8")
    functions = set(re.findall(r"^MARGEN_API [^(]*?(margen_\w+)\(", header, re.M))
    structs = set(re.findall(r"^struct (margen_\w+) \{", header, re.M)) | set(re.findall(r"^\} (margen_\w+);", header, re.M))
    subset = Subset(json.loads(API.read_text(encoding="utf-8")), functions, structs)

    def supported(member):
        return all(p["type"]["kind"] in parameter_kinds for p in member["params"]) and (
            member["returns"] is None or member["returns"]["kind"] in return_kinds)

    return {
        "group": "dom",
        "header": "margen/dom.h",
        "abi_version": 1,
        "dictionaries": [subset.dictionary(d) for d in subset.dictionaries.values()],
        "unions": [subset.union(u, union_member_kinds) for u in subset.unions.values()],
        # Parents come before their children.
        "interfaces": [subset.interface(i, supported) for i in subset.interfaces.values()],
    }
