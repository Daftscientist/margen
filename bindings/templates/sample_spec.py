#!/usr/bin/env python3
"""Writes sample-dom.json, the example "binding spec" used by the tests.

The real spec comes from margen-bindgen, which reads WebIDL. This script writes the same shape by hand for the few
interfaces that the test double (bindings/testdouble) implements, so that the templates can be rendered and the
generated code run in the language tests. Reading it is also the shortest way to see what the generator has to produce:
every field below is documented in README.md in this directory.

    sample_spec.py            write sample-dom.json next to this file
    sample_spec.py --check    fail if the file on disk differs
"""

import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cheader  # noqa: E402

HERE = Path(__file__).resolve().parent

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


def names(snake):
    words = snake.split("_")
    camel = words[0] + "".join(w.capitalize() for w in words[1:])
    pascal = "".join(w.capitalize() for w in words)
    local = camel + "_" if camel in RESERVED else camel
    # Python's own spelling for a member called `type` is `type_`, as in the Rust wrappers (docs/BINDINGS.md, section 16).
    py = snake + "_" if snake in {"type", "from", "import", "class", "global", "is", "in", "pass"} else snake
    return {"snake": snake, "py": py, "camel": camel, "pascal": pascal, "local": local}


def type_names(pascal):
    """Names of an interface, dictionary or union: `idl` is the name as the web platform spells it (DOMTokenList), which
    the packages use for class names; the other spellings are for members and files."""
    out = names(to_snake(pascal))
    out["idl"] = pascal
    return out


# ---- Types ----------------------------------------------------------------------------------------------------------

def t_bool():
    return {"kind": "bool"}


def t_u32():
    return {"kind": "u32"}


def t_string():
    return {"kind": "string"}


def t_nullable_string():
    return {"kind": "nullable_string"}


def t_str_slice():
    return {"kind": "str_slice"}


def t_handle(interface, nullable=False):
    snake = to_snake(interface)
    return {"kind": "nullable_handle" if nullable else "handle", "interface": interface, "c": f"margen_{snake}"}


def t_dict(interface):
    snake = to_snake(interface)
    return {"kind": "dict", "interface": interface, "snake": snake, "c": f"margen_{snake}",
            "c_default": f"margen_{snake}_default"}


def t_union(interface):
    snake = to_snake(interface)
    return {"kind": "union", "interface": interface, "snake": snake, "c": f"margen_{snake}"}


def to_snake(pascal):
    """Words split at case changes, acronyms kept together: DOMTokenList is dom_token_list (docs/BINDINGS.md, section 16)."""
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])", "_", pascal).lower()


# ---- Dictionaries and unions, from the C header ---------------------------------------------------------------------

# Members of a dictionary's C struct that the bindings do not let a caller set. They stay in the layout, so the struct
# has the size the engine expects, and keep the default the library writes.
UNBOUND = {("EventInit", "trusted"), ("AddEventListenerOptions", "webkit_trusted_only")}


def layout_entry(member):
    kind = member["kind"]
    return {"name": names(member["c_field"]), "c_field": member["c_field"], "kind": kind,
            "py": cheader.PYTHON_TYPES[kind], "cs": cheader.CSHARP_TYPES[kind]}


def dictionary(header_text, pascal, idl):
    snake = to_snake(pascal)
    members = cheader.parse_struct(header_text, f"margen_{snake}")
    if not members or members[0]["c_field"] != "struct_size":
        raise ValueError(f"{pascal}: a dictionary's C struct starts with struct_size")
    fields = []
    for index, member in enumerate(members):
        field = member["c_field"]
        if member["kind"] != "bool" or field.startswith("has_") or (pascal, field) in UNBOUND:
            continue
        flagged = members[index - 1]["c_field"] == f"has_{field}"
        match = re.search(r"default: (true|false)", member["comment"])
        if not flagged and not match:
            raise ValueError(f"{pascal}.{field}: no `default:` comment in the header and no has_{field} flag")
        fields.append({"name": names(field), "c_field": field, "type": t_bool(),
                       "default": None if flagged else match.group(1) == "true",
                       "has_flag": f"has_{field}" if flagged else None,
                       "has_flag_name": names(f"has_{field}") if flagged else None})
    return {"name": type_names(pascal), "c": f"margen_{snake}", "c_default": f"margen_{snake}_default", "idl": idl,
            "layout": [layout_entry(m) for m in members], "fields": fields}


def value_layout(header_text, pascal):
    """Every member of the union inside a tagged union's C struct, which the C union is as large as."""
    members = cheader.parse_struct(header_text, f"margen_{to_snake(pascal)}")
    if [m["c_field"] for m in members] != ["tag", "value"] or members[1]["kind"] != "union":
        raise ValueError(f"{pascal}: expected a tag and a value union")
    return [layout_entry(m) for m in members[1]["members"]]


# ---- Members --------------------------------------------------------------------------------------------------------

def param(snake, type_, optional=False, variadic=False):
    return {"name": names(snake), "type": type_, "optional": optional, "variadic": variadic}


def getter(interface_c, snake, returns, idl):
    return {"kind": "getter", "name": names(snake), "c_name": f"{interface_c}_{snake}", "params": [],
            "returns": returns, "idl": idl}


def setter(interface_c, snake, type_, idl):
    return {"kind": "setter", "name": names(snake), "c_name": f"{interface_c}_set_{snake}",
            "params": [param("value", type_)], "returns": None, "idl": idl}


def operation(interface_c, snake, params, returns, idl):
    return {"kind": "operation", "name": names(snake), "c_name": f"{interface_c}_{snake}", "params": params,
            "returns": returns, "idl": idl}


def interface(pascal, parent=None, root=None, members=(), constructor=None, callback=None):
    snake = to_snake(pascal)
    c = f"margen_{snake}"
    root = root or pascal
    root_c = f"margen_{to_snake(root)}"
    return {
        "name": type_names(pascal),
        "c": c,
        "parent": {"name": type_names(parent), "c": f"margen_{to_snake(parent)}"} if parent else None,
        "is_root": parent is None,
        "root": {"name": type_names(root), "c": root_c},
        # Every handle of one object holds the same address, so the root's retain and release work for all of them.
        "retain_fn": f"{root_c}_retain",
        "release_fn": f"{root_c}_release",
        "own_retain_fn": f"{c}_retain",
        "downcast_fn": None if parent is None else f"{c}_downcast",
        "constructor": constructor,
        "callback": callback,
        "members": list(members),
    }


def build():
    et = "margen_event_target"
    node = "margen_node"
    element = "margen_element"
    document = "margen_document"
    event = "margen_event"
    token_list = "margen_dom_token_list"

    event_target = interface("EventTarget", members=[
        operation(et, "add_event_listener", [
            param("type", t_string()),
            param("listener", t_handle("EventListener", nullable=True)),
            param("options", t_union("AddEventListenerOptionsOrBool"), optional=True),
        ], None, "undefined addEventListener(DOMString type, EventListener? listener, "
                 "optional (AddEventListenerOptions or boolean) options = false)"),
        operation(et, "dispatch_event", [param("event", t_handle("Event"))], t_bool(),
                  "boolean dispatchEvent(Event event)"),
    ])

    node_i = interface("Node", parent="EventTarget", root="EventTarget", members=[
        getter(node, "node_name", t_string(), "readonly attribute DOMString nodeName"),
        getter(node, "first_child", t_handle("Node", nullable=True), "readonly attribute Node? firstChild"),
        operation(node, "append_child", [param("node", t_handle("Node"))], t_handle("Node"),
                  "[CEReactions] Node appendChild(Node node)"),
        operation(node, "has_child_nodes", [], t_bool(), "boolean hasChildNodes()"),
    ])

    element_i = interface("Element", parent="Node", root="EventTarget", members=[
        getter(element, "tag_name", t_string(), "readonly attribute DOMString tagName"),
        getter(element, "id", t_string(), "[CEReactions, Reflect] attribute DOMString id"),
        setter(element, "id", t_string(), "[CEReactions, Reflect] attribute DOMString id"),
        operation(element, "get_attribute", [param("qualified_name", t_string())], t_nullable_string(),
                  "DOMString? getAttribute(DOMString qualifiedName)"),
        operation(element, "set_attribute", [param("qualified_name", t_string()), param("value", t_string())], None,
                  "[CEReactions] undefined setAttribute(DOMString qualifiedName, DOMString value)"),
        getter(element, "class_list", t_handle("DOMTokenList"),
               "[SameObject, PutForwards=value] readonly attribute DOMTokenList classList"),
    ])
    # The IDL names the parameter qualifiedName but the C header calls it name; the name only matters to humans.

    # The constructor's C function takes the document it runs in first, as every constructor marked
    # [CallWith=CurrentDocument] does (docs/BINDINGS.md, section 13). The engine refuses null; the test double makes a
    # new document from nothing for it, so that a language without a Window can still start a test.
    document_i = interface("Document", parent="Node", root="EventTarget", constructor={
        "c_name": f"{document}_new",
        "params": [param("document", t_handle("Document", nullable=True))],
        "idl": "[CallWith=CurrentDocument] constructor()",
    }, members=[
        operation(document, "create_element", [
            param("local_name", t_string()),
            param("options", t_union("StringOrElementCreationOptions"), optional=True),
        ], t_handle("Element"),
                  "[CEReactions] Element createElement(DOMString localName, "
                  "optional (DOMString or ElementCreationOptions) options = {})"),
    ])

    event_i = interface("Event", constructor={
        "c_name": f"{event}_new",
        "params": [
            param("type", t_string()),
            param("event_init_dict", t_dict("EventInit"), optional=True),
        ],
        "idl": "constructor(DOMString type, optional EventInit eventInitDict = {})",
    }, members=[
        getter(event, "type", t_string(), "readonly attribute DOMString type"),
        getter(event, "bubbles", t_bool(), "readonly attribute boolean bubbles"),
        getter(event, "current_target", t_handle("EventTarget", nullable=True),
               "readonly attribute EventTarget? currentTarget"),
    ])

    listener_i = interface("EventListener", callback={
        "c_new": "margen_event_listener_new",
        "fn_type": "margen_event_listener_handle_event_fn",
        "operation": names("handle_event"),
        "params": [param("event", t_handle("Event"))],
        "idl": "callback interface EventListener { undefined handleEvent(Event event); }",
    })

    token_list_i = interface("DOMTokenList", members=[
        getter(token_list, "length", t_u32(), "readonly attribute unsigned long length"),
        getter(token_list, "value", t_string(), "[CEReactions] stringifier attribute DOMString value"),
        operation(token_list, "add", [param("tokens", t_str_slice(), variadic=True)], None,
                  "[CEReactions] undefined add(DOMString... tokens)"),
    ])

    # The members, their order and their types come from the C header the engine exports (cheader.py), never from a
    # list kept here: `layout` is every member of the C struct, `fields` the booleans the bindings let a caller set.
    header = cheader.find_header("dom.h").read_text(encoding="utf-8")
    dictionaries = [
        dictionary(header, "EventInit",
                   "dictionary EventInit { boolean bubbles = false; boolean cancelable = false; boolean composed = false; }"),
        dictionary(header, "AddEventListenerOptions",
                   "dictionary AddEventListenerOptions : EventListenerOptions "
                   "{ boolean passive; boolean once = false; } (capture is inherited)"),
        # ElementCreationOptions has no member the engine reads (WebKit leaves out `is` and `customElementRegistry`), so
        # the struct is only its size, as in the engine's header.
        dictionary(header, "ElementCreationOptions", "dictionary ElementCreationOptions { } (WebKit's has no member the engine reads)"),
    ]

    unions = [{
        "name": type_names("AddEventListenerOptionsOrBool"),
        "c": "margen_add_event_listener_options_or_bool",
        "idl": "(AddEventListenerOptions or boolean)",
        "value_layout": value_layout(header, "AddEventListenerOptionsOrBool"),
        "members": [
            {"name": names("add_event_listener_options"), "c_field": "add_event_listener_options", "c_name": names("add_event_listener_options"),
             "tag_const": "MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_ADD_EVENT_LISTENER_OPTIONS", "tag_value": 0,
             "type": t_dict("AddEventListenerOptions")},
            {"name": names("bool"), "c_field": "bool_value", "c_name": names("bool_value"),
             "tag_const": "MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_BOOL", "tag_value": 1, "type": t_bool()},
        ],
    }]

    # Only the dictionary form of createElement's options is in the sample: the templates have no string union member yet.
    # The tag values are the engine's.
    unions.append({
        "name": type_names("StringOrElementCreationOptions"),
        "c": "margen_string_or_element_creation_options",
        "idl": "(DOMString or ElementCreationOptions)",
        "value_layout": value_layout(header, "StringOrElementCreationOptions"),
        "members": [
            {"name": names("element_creation_options"), "c_field": "element_creation_options", "c_name": names("element_creation_options"),
             "tag_const": "MARGEN_STRING_OR_ELEMENT_CREATION_OPTIONS_ELEMENT_CREATION_OPTIONS", "tag_value": 1,
             "type": t_dict("ElementCreationOptions")},
        ],
    })

    return {
        "group": "dom",
        "header": "margen/dom.h",
        "abi_version": 1,
        "dictionaries": dictionaries,
        "unions": unions,
        # Parents come before their children.
        "interfaces": [event_target, node_i, element_i, document_i, event_i, listener_i, token_list_i],
    }


def main(argv):
    text = json.dumps(build(), indent=1, sort_keys=False) + "\n"
    target = HERE / "sample-dom.json"
    if "--check" in argv:
        if not target.exists() or target.read_text(encoding="utf-8") != text:
            print("sample-dom.json is out of date (run bindings/templates/sample_spec.py)", file=sys.stderr)
            return 1
        return 0
    target.write_text(text, encoding="utf-8")
    print(f"wrote {target.relative_to(HERE.parent.parent)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
