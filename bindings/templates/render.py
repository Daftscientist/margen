#!/usr/bin/env python3
"""Reference renderer for the language-binding templates.

    render.py [--check] [--spec FILE] [LANGUAGE ...]

Reads an interface description (the "binding spec", see README.md in this directory) and fills the templates of each
language, writing the generated source file into that language's package. With --check it writes nothing and fails
when a generated file on disk differs from what the templates produce: that is how the tests make sure the checked-in
generated files are never edited by hand.

The generator (margen-bindgen) is expected to produce the same spec from WebIDL and to use these templates; this
script is the reference for what the templates mean. It needs only Python 3.9 or newer, no packages.

Template syntax, a small subset of Mustache:

    {{path}}             the value at a dotted path, written as is (no escaping); an unknown path is an error
    {{#path}} ... {{/path}}   repeat for each item of a list; render once for an object; render when a value is true
    {{^path}} ... {{/path}}   render when the value is missing, false, empty or null
    {{#path==text}} ... {{/path==text}}   render when the value at the path equals the text (compared as a string)
    {{> name}}           include the partial template <language>/name.partial.tmpl, rendered with the current context;
                              on a line of its own, every line of it is indented like the tag
    {{! comment }}       nothing
    {{.}}                the current item of a list of plain values
    {{(}} and {{)}}       a literal { and }, for output languages where a brace sits next to a tag

Inside a list, {{#@first}} and {{#@last}} are true for the first and last item (use {{^@last}}, {{/@last}} for commas).
A line that holds only a section tag or a comment is removed with its line break, so templates stay readable.
A name that is not found in the current object is looked up in the enclosing ones, up to the whole spec.
"""

import argparse
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BINDINGS = HERE.parent

# One entry per output file: (language, output key, path of the generated file relative to bindings/).
OUTPUTS = [
    ("python", "module", "python/src/margen/dom.py"),
    ("node", "module", "js/lib/dom.js"),
    ("node", "addon", "js/addon/dom_addon.c"),
    ("bun", "ffi", "js/lib/backends/dom_ffi.js"),
    ("go", "module", "go/margen/dom.go"),
    ("go", "bridge", "go/margen/dom_bridge.c"),
    ("go", "bridgeh", "go/margen/dom_bridge.h"),
    ("csharp", "module", "csharp/src/Margen/Dom.cs"),
    ("swift", "module", "swift/Sources/Margen/Dom.swift"),
]

PARTS = ("file", "dictionary", "union", "interface", "epilogue")

TAG = re.compile(r"\{\{(.*?)\}\}", re.S)


class TemplateError(Exception):
    pass


# ---------------------------------------------------------------------------------------------------------------------
# Parsing
# ---------------------------------------------------------------------------------------------------------------------

def parse(text, name):
    """Returns a tree: a list of ('text', s), ('var', path), ('sec', path, inverted, children)."""
    tokens = []
    pos = 0
    for m in TAG.finditer(text):
        if m.start() > pos:
            tokens.append(["text", text[pos:m.start()]])
        tokens.append(["tag", m.group(1).strip()])
        pos = m.end()
    if pos < len(text):
        tokens.append(["text", text[pos:]])

    # Standalone tags (alone on their line) swallow the whole line.
    for i, tok in enumerate(tokens):
        if tok[0] != "tag" or not (tok[1][0] in "#^/!>"):
            continue
        before = tokens[i - 1][1] if i > 0 and tokens[i - 1][0] == "text" else None
        after = tokens[i + 1][1] if i + 1 < len(tokens) and tokens[i + 1][0] == "text" else None
        line_start = (before is None and i == 0) or (before is not None and re.search(r"(^|\n)[ \t]*$", before))
        line_end = (after is None and i + 1 == len(tokens)) or (after is not None and re.match(r"[ \t]*(\r?\n|$)", after))
        if line_start and line_end:
            if tok[1][0] == ">" and before is not None:
                # Remember the indentation: it is applied to every line of the partial.
                tok.append(re.search(r"[ \t]*$", before).group(0))
            if before is not None:
                tokens[i - 1][1] = re.sub(r"[ \t]*$", "", before)
            if after is not None:
                tokens[i + 1][1] = re.sub(r"^[ \t]*\r?\n?", "", after)

    root = []
    stack = [(None, root)]
    for kind, value, *extra in tokens:
        children = stack[-1][1]
        if kind == "text":
            if value:
                children.append(("text", value))
        elif value[0] == "!":
            continue
        elif value in ("(", ")"):
            children.append(("text", "{" if value == "(" else "}"))   # a literal brace next to a tag
        elif value[0] == ">":
            children.append(("partial", value[1:].strip(), extra[0] if extra else "", bool(extra)))
        elif value[0] in "#^":
            node = ("sec", value[1:].strip(), value[0] == "^", [])
            children.append(node)
            stack.append((node, node[3]))
        elif value[0] == "/":
            if stack[-1][0] is None or stack[-1][0][1] != value[1:].strip():
                raise TemplateError(f"{name}: unexpected {{{{{value}}}}}")
            stack.pop()
        else:
            children.append(("var", value))
    if len(stack) != 1:
        raise TemplateError(f"{name}: unclosed section {{{{#{stack[-1][0][1]}}}}}")
    return root


# ---------------------------------------------------------------------------------------------------------------------
# Rendering
# ---------------------------------------------------------------------------------------------------------------------

_MISSING = object()


def lookup(path, stack):
    """Finds a dotted path. The innermost object that can answer the whole path wins, so inside a list of members
    `name.idl` still reaches the name of the interface around them when the member's own `name` has no `idl`."""
    if path == ".":
        return stack[-1]
    head, *rest = path.split(".")
    for ctx in reversed(stack):
        if not (isinstance(ctx, dict) and head in ctx):
            continue
        value = ctx[head]
        for part in rest:
            if isinstance(value, dict) and part in value:
                value = value[part]
            else:
                break
        else:
            return value
    return _MISSING


def truthy(value):
    return value is not _MISSING and value is not None and value is not False and value != [] and value != "" and value != {}


def as_text(value):
    if isinstance(value, bool):
        return "true" if value else "false"
    return str(value)


def render_nodes(nodes, stack, name, folder):
    out = []
    for node in nodes:
        if node[0] == "text":
            out.append(node[1])
        elif node[0] == "partial":
            partial = folder / f"{node[1]}.partial.tmpl"
            if not partial.exists():
                raise TemplateError(f"{name}: no partial {partial.name}")
            text = render_template(partial, stack)
            indent = node[2]
            if not node[3] and text.endswith("\n"):
                text = text[:-1]   # used inside a line: the file's final line break is not part of the text
            if indent:
                text = "".join((indent + line if line.strip() else line) for line in text.splitlines(keepends=True))
            out.append(text)
        elif node[0] == "var":
            value = lookup(node[1], stack)
            if value is _MISSING or isinstance(value, (dict, list)):
                raise TemplateError(f"{name}: {{{{{node[1]}}}}} is not a value in the spec")
            out.append(as_text(value))
        else:
            _, path, inverted, children = node
            if "==" in path:
                left, right = (s.strip() for s in path.split("==", 1))
                value = lookup(left, stack)
                shown = value is not _MISSING and value is not None and as_text(value) == right
            else:
                value = lookup(path, stack)
                shown = truthy(value)
            if inverted:
                if not shown:
                    out.append(render_nodes(children, stack, name, folder))
            elif shown:
                if isinstance(value, list):
                    for i, item in enumerate(value):
                        flags = {"@first": i == 0, "@last": i == len(value) - 1}
                        out.append(render_nodes(children, stack + [flags, item], name, folder))
                elif isinstance(value, dict):
                    out.append(render_nodes(children, stack + [value], name, folder))
                else:
                    out.append(render_nodes(children, stack, name, folder))
    return "".join(out)


def render_template(path, context_stack):
    text = path.read_text(encoding="utf-8")
    return render_nodes(parse(text, path.name), context_stack, path.name, path.parent)


def render_output(language, key, spec):
    """Renders one generated file: the prologue, then every dictionary, union and interface, then the epilogue."""
    folder = HERE / language
    pieces = {}
    for part in PARTS:
        template = folder / f"{key}.{part}.tmpl"
        if template.exists():
            pieces[part] = template
    out = []
    if "file" in pieces:
        out.append(render_template(pieces["file"], [spec]))
    for part, items in (("dictionary", "dictionaries"), ("union", "unions"), ("interface", "interfaces")):
        if part in pieces:
            for item in spec.get(items, []):
                out.append(render_template(pieces[part], [spec, item]))
    if "epilogue" in pieces:
        out.append(render_template(pieces["epilogue"], [spec]))
    return "".join(out)


# What the templates can express. The generator must stay inside these sets; anything else is reported with the place
# it was found, instead of silently producing code that does not call the C function correctly.
PARAMETER_KINDS = {"string", "nullable_string", "str_slice", "bool", "u32", "handle", "nullable_handle", "dict", "union"}
RETURN_KINDS = {"string", "nullable_string", "bool", "u32", "handle", "nullable_handle"}
DICTIONARY_FIELD_KINDS = {"bool"}
UNION_MEMBER_KINDS = {"bool", "dict"}
CALLBACK_PARAMETER_KINDS = {"handle"}


def validate(spec):
    """Returns a list of problems with a binding spec: kinds the templates do not know, missing fields."""
    problems = []

    def kinds(where, type_, allowed):
        if type_ is None:
            return
        kind = type_.get("kind")
        if kind not in allowed:
            problems.append(f"{where}: type kind {kind!r} is not supported here (supported: {', '.join(sorted(allowed))})")

    for key in ("group", "header", "abi_version", "dictionaries", "unions", "interfaces"):
        if key not in spec:
            problems.append(f"the spec has no {key!r}")
    for dictionary in spec.get("dictionaries", []):
        for field in dictionary["fields"]:
            kinds(f"dictionary {dictionary['name']['idl']}.{field['name']['camel']}", field["type"], DICTIONARY_FIELD_KINDS)
    for union in spec.get("unions", []):
        for member in union["members"]:
            kinds(f"union {union['name']['idl']}.{member['name']['camel']}", member["type"], UNION_MEMBER_KINDS)
    for interface in spec.get("interfaces", []):
        name = interface["name"]["idl"]
        if interface.get("constructor"):
            for param in interface["constructor"]["params"]:
                kinds(f"{name} constructor, parameter {param['name']['camel']}", param["type"], PARAMETER_KINDS)
        if interface.get("callback"):
            for param in interface["callback"]["params"]:
                kinds(f"{name} callback, parameter {param['name']['camel']}", param["type"], CALLBACK_PARAMETER_KINDS)
        for member in interface["members"]:
            where = f"{name}.{member['name']['camel']}"
            for param in member["params"]:
                kinds(f"{where}, parameter {param['name']['camel']}", param["type"], PARAMETER_KINDS)
            kinds(f"{where}, return value", member["returns"], RETURN_KINDS)
    return problems


def pair_accessors(spec):
    """Adds what the templates need beyond the spec. A getter gets `setter` (the setter member with the same name, or
    absent), and that setter gets `paired: true`; templates for languages that have no properties ignore both. Every
    member gets `has_variadic`, whether one of its parameters is variadic, because a variadic parameter cannot be handed
    on to another variadic parameter in some languages (Swift's `async` variants skip such members)."""
    for interface in spec.get("interfaces", []):
        setters = {m["name"]["snake"]: m for m in interface["members"] if m["kind"] == "setter"}
        for member in interface["members"]:
            member.setdefault("setter", None)
            member.setdefault("paired", False)
            member["has_variadic"] = any(param.get("variadic") for param in member["params"])
        for member in interface["members"]:
            if member["kind"] == "getter" and member["name"]["snake"] in setters:
                member["setter"] = setters[member["name"]["snake"]]
                setters[member["name"]["snake"]]["paired"] = True


def tidy(text):
    """Removes the blank line a template leaves before a closing brace line (the end of a class or a function)."""
    return re.sub(r"\n\n([ \t]*)\}", r"\n\1}", text)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--spec", default=str(HERE / "sample-dom.json"), help="the binding spec (default: the sample)")
    parser.add_argument("--check", action="store_true", help="write nothing; fail if a file on disk is out of date")
    parser.add_argument("--out", help="write under this directory instead of bindings/ (the layout below it is the same)")
    parser.add_argument("languages", nargs="*", help="python node bun go csharp swift (default: all)")
    args = parser.parse_args(argv)

    spec = json.loads(Path(args.spec).read_text(encoding="utf-8"))
    pair_accessors(spec)
    problems = validate(spec)
    if problems:
        print("the binding spec cannot be rendered:\n  " + "\n  ".join(problems), file=sys.stderr)
        return 2
    wanted = set(args.languages) or {lang for lang, _, _ in OUTPUTS}
    root = Path(args.out) if args.out else BINDINGS
    stale = []
    for language, key, relative in OUTPUTS:
        if language not in wanted:
            continue
        text = tidy(render_output(language, key, spec))
        target = root / relative
        if args.check:
            if not target.exists() or target.read_text(encoding="utf-8") != text:
                stale.append(relative)
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8")
        print(f"wrote {relative}")
    if stale:
        print("out of date (run bindings/templates/render.py): " + ", ".join(stale), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
