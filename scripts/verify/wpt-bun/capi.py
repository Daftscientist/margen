# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""A model of Margen's web API, read from the C headers that margen-bindgen generates from the WebIDL.

The headers are regular: every function is preceded by a comment that names its WebIDL interface and member
(`/* Node.Node appendChild(Node node);`), every interface has a "reference counting and casts" block whose `_as_`
functions list its ancestors, and every dictionary, union, slice and array is a plain C struct. This module turns them
into one description that the WPT-under-Bun runner (gen.py: the C thunks and the JavaScript layer) and the binding
replayers (Python, Rust, C, C++) are all generated from, so the runner and the replayers cannot disagree on a call.

Each C type becomes a *kind*, a short string the generators switch on:

  handle:I      a borrowed handle of interface I (C name, `margen_node`)       out-handle:I   `margen_node** result`
  bool i8 u8 i16 u16 i32 u32 i64 u64 f32 f64   numbers and booleans               out:<number>   `bool* result` ...
  str           `margen_str` (in)            string   `margen_string` (returned)   out-string     `margen_string*`
  opt:<number>  `margen_optional_<number>` by value                              out-opt:<n>    through a pointer
  enum:E        a WebIDL enumeration (an int32 in C)                              out-enum:E
  slice:X       `margen_<x>_slice` / `margen_str_slice` (in): X is a kind
  array:X       `margen_<x>_array` / `margen_string_array` (out, owned)           out-array:X
  union:U       a union by value      union-ptr:U  a nullable union by pointer    out-union:U    `margen_<u>_result*`
  dict:D        `const margen_<d>*`, NULL for all defaults (slice:dict:D: the structs themselves, one after the other)
  record:R      a dictionary the engine returns, `margen_<r>_result`: owned       out-record:R   through a pointer
  callback:C    a callback function struct by value (`margen_mutation_callback`)
  fn:F          a function pointer (callback interfaces' `_new`)      user-data   `void*`     free-fn   `margen_free_fn`
"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))

# The headers of the groups libmargen compiles, in dependency order, and the group each one is.
HEADERS = [
    ("dom", "crates/domtree/webapi/margen/dom.h"),
    ("html", "crates/markdom/webapi/margen/html.h"),
    ("svg", "crates/svgdom/webapi/margen/svg.h"),
    ("cssom", "crates/cssstyle/webapi/margen/cssom.h"),
    ("cssom_view", "crates/boxlayout/webapi/margen/cssom_view.h"),
    ("web_animations", "crates/animtimeline/webapi/margen/web_animations.h"),
]
COMMON = "crates/domtree/webapi/margen/common.h"

NUMBERS = {"bool": "bool", "int8_t": "i8", "uint8_t": "u8", "int16_t": "i16", "uint16_t": "u16", "int32_t": "i32",
           "uint32_t": "u32", "int64_t": "i64", "uint64_t": "u64", "float": "f32", "double": "f64", "size_t": "u64"}


# The returned dictionaries that can be null: the struct is all zeros then, and so is this string in it, which no other has
# (docs/BINDINGS.md, section 5).
NULL_MARKS = {"margen_svg_path_segment_result": "type"}


class Model:
    def __init__(self):
        self.functions = {}       # C name -> Function
        self.order = []           # C names in header order
        self.interfaces = {}      # C name (margen_node) -> Interface
        self.dicts = {}           # C name -> [Field]
        self.records = {}         # C name -> [Field] (a returned dictionary, margen_<r>_result)
        self.unions = {}          # C name -> [Field] (the members, in tag order)
        self.enums = {}           # C name -> [(C constant, WebIDL string)]
        self.slices = {}          # C name -> element C type
        self.arrays = {}          # C name -> element C type
        self.callbacks = {}       # struct C name -> function pointer type C name
        self.fnptrs = {}          # function pointer type C name -> (return C type, [param C types])
        self.constants = {}       # IDL interface -> {constant name: value}


class Interface:
    def __init__(self, c, group):
        self.c = c
        self.idl = None
        self.group = group
        self.ancestors = []       # C names, nearest first
        self.downcast = None      # C name of the downcast function, None for roots without one

    @property
    def parent(self):
        return self.ancestors[0] if self.ancestors else None

    @property
    def root(self):
        return self.ancestors[-1] if self.ancestors else self.c


class Field:
    def __init__(self, ctype, name, kind, note=""):
        self.ctype, self.name, self.kind = ctype, name, kind
        self.note = note          # the comment after a dictionary member ("required", "default: null"), or ""

    def __repr__(self):
        return "%s %s" % (self.kind, self.name)


class Param(Field):
    def __init__(self, ctype, name, kind, note):
        Field.__init__(self, ctype, name, kind, note)   # the note is like "optional, default: false"
        self.optional = "optional" in note


class Function:
    def __init__(self, name, ret, params, idl, group):
        self.name, self.ret, self.params, self.idl, self.group = name, ret, params, idl, group
        self.iface = None         # IDL interface name the comment names
        self.member = None        # WebIDL member name (camelCase)
        self.kind = "other"       # getter setter operation constructor static release retain release_later downcast
        self.self_iface = None    # C interface of `self`, for members
        self.returns_status = ret == "margen_status"

    @property
    def is_member(self):
        """Whether it is called on an object (`self`)."""
        return self.kind in ("getter", "setter", "operation")

    @property
    def nullable_list(self):
        """Whether the result is a list that may be null: it is when the C array has no address."""
        return self.kind == "getter" and bool(re.search(r"attribute [^;]*>\? \w+;", self.idl))

    @property
    def document_first(self):
        """Whether the first parameter is the document the call runs in, which is no argument of the WebIDL member: of a
        constructor, a static member, or a member that needs it before `self` (Event.timeStamp)."""
        return bool(self.params) and self.params[0].name == "document" and (
            self.kind in ("constructor", "static")
            or (self.is_member and len(self.params) > 1 and self.params[1].name == "self"))

    @property
    def self_index(self):
        """The position of `self` among the parameters of a member."""
        return 1 if self.document_first else 0

    @property
    def inputs(self):
        """The parameters a caller fills: everything except self, the leading document (the runner and replayers pass the
        window's document) and the out parameters."""
        out = []
        for i, p in enumerate(self.params):
            if self.is_member and i == self.self_index:
                continue
            if i == 0 and self.document_first:
                continue
            if p.kind.startswith("out"):
                continue
            out.append(p)
        return out

    @property
    def result(self):
        """The kind of the call's value: the out parameter's, the return value's, or None."""
        for p in self.params:
            if p.kind.startswith("out"):
                return p.kind
        if self.returns_status or self.ret == "void":
            return None
        return self.kind_of_return

    def __repr__(self):
        return "<%s %s.%s %s>" % (self.kind, self.iface, self.member, self.name)


def _strip_comments(text):
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def classify(model, ctype, out=False):
    """The kind of a C type (see the module comment)."""
    t = ctype.replace("struct ", "").replace("const ", "").strip()
    stars = t.count("*")
    base = t.replace("*", "").strip()
    if base in ("margen_status",):
        return "status"
    if base == "void" and stars == 1:
        return "user-data"
    if base == "margen_free_fn":
        return "free-fn"
    if base in model.fnptrs:
        return "fn:" + base
    if base in model.callbacks and stars == 0:
        return "callback:" + base
    inner = None
    if base in NUMBERS:
        inner = NUMBERS[base]
    elif base == "margen_engine":
        inner = "i32"
    elif base == "margen_str":
        inner = "str"
    elif base == "margen_string":
        inner = "string"
    elif base.startswith("margen_optional_") and base not in model.dicts:   # not OptionalEffectTiming
        rest = base[len("margen_optional_"):]
        inner = ("opt:" + rest) if rest in NUMBERS.values() else ("opt-enum:margen_" + rest)
    elif base in model.enums:
        inner = "enum:" + base
    elif base == "margen_str_slice":
        inner = "slice:str"
    elif base == "margen_string_array":
        inner = "array:string"
    elif base in model.slices:
        inner = "slice:" + element_kind(model, model.slices[base])
    elif base in model.arrays:
        inner = "array:" + element_kind(model, model.arrays[base])
    elif base.endswith("_result") and base in model.unions:
        inner = "union-result:" + base
    elif base in model.unions:
        inner = ("union-ptr:" if stars == 1 else "union:") + base
        if stars == 1:
            return inner
    elif base in model.records:
        inner = "record:" + base
    elif base in model.dicts:
        return "dict:" + base
    elif base in model.interfaces or base.startswith("margen_"):
        # An interface handle (some interfaces of other groups are only forward-declared here).
        if stars == 1:
            return "handle:" + base
        if stars == 2:
            return "out-handle:" + base
    if inner is None:
        raise ValueError("unknown C type %r" % ctype)
    if stars == 0:
        return inner
    if stars == 1 and out:
        return "out-" + inner if not inner.startswith("union-result") else "out-" + inner
    if stars == 1:
        return "out-" + inner
    raise ValueError("unexpected pointer type %r" % ctype)


def element_kind(model, ctype):
    t = re.sub(r"\bconst\b|\s+", "", ctype)   # `margen_node* const*` and `margen_node**` are both a sequence of handles
    if t.endswith("**"):
        return "handle:" + t.split("*")[0].strip()
    if t.endswith("*"):
        base = t[:-1].strip()
        if base == "margen_str":
            return "str"
        if base == "margen_string":
            return "string"
        if base in NUMBERS:
            return NUMBERS[base]
        for kind, structs in (("union:", model.unions), ("record:", model.records), ("dict:", model.dicts)):
            if base in structs:
                return kind + base
        return "handle:" + base
    raise ValueError("unknown element type %r" % ctype)


def _read_types(model, text, group):
    for m in re.finditer(r"typedef enum (margen_\w+) \{(.*?)\} \1;", text, re.S):
        values = re.findall(r"(MARGEN_\w+) = -?\d+,? /\* \"(.*?)\" \*/", m.group(2))
        if not m.group(1).endswith("_tag"):
            model.enums[m.group(1)] = values
    for m in re.finditer(r"^MARGEN_SEQUENCE\((\w+), (\w+)\);", text, re.M):
        model.slices["margen_%s_slice" % m.group(1)] = "const %s*" % m.group(2)
        model.arrays["margen_%s_array" % m.group(1)] = "%s*" % m.group(2)
    for m in re.finditer(r"typedef struct (margen_\w+_slice) \{ (.*?) items; size_t len; \}", text):
        model.slices[m.group(1)] = m.group(2)
    for m in re.finditer(r"typedef struct (margen_\w+_array) \{ (.*?) items; size_t len; \}", text):
        model.arrays[m.group(1)] = m.group(2)
    for m in re.finditer(r"typedef (\w+) \(\*(margen_\w+_fn)\)\((.*?)\);", text):
        model.fnptrs[m.group(2)] = (m.group(1), [p.strip() for p in m.group(3).split(",")])
    for m in re.finditer(r"typedef struct (margen_\w+) \{\s*(margen_\w+_fn) invoke;", text):
        model.callbacks[m.group(1)] = m.group(2)
    for m in re.finditer(r"MARGEN_API void (margen_\w+)_release\((margen_\w+)\* self\);", text):
        if m.group(1) == m.group(2) and m.group(1) not in model.interfaces:
            model.interfaces[m.group(1)] = Interface(m.group(1), group)
    for m in re.finditer(r"MARGEN_INLINE (margen_\w+)\* (margen_\w+)_as_(\w+)\((margen_\w+)\* self\)", text):
        iface = model.interfaces.get(m.group(4))
        if iface is not None:
            iface.ancestors.append(m.group(1))
    for m in re.finditer(r"MARGEN_API (margen_\w+)\* (margen_\w+)_downcast\(", text):
        if m.group(1) in model.interfaces:
            model.interfaces[m.group(1)].downcast = m.group(2) + "_downcast"
    for m in re.finditer(r"#define MARGEN_\w+ \(\((\w+)\)(-?[\w.]+)\) /\* (\w+)\.(\w+) \*/", text):
        model.constants.setdefault(m.group(3), {})[m.group(4)] = m.group(2)


def _read_structs(model, text):
    """Dictionaries (`struct_size` first), unions (`tag` first) and returned dictionaries (neither); their fields' kinds are
    read after all types."""
    for m in re.finditer(r"^struct (margen_\w+) \{\n(.*?)^\};", text, re.S | re.M):
        name, body = m.group(1), _strip_comments(m.group(2))
        if "struct_size;" in body:
            fields = re.findall(r"^\s+([^/*\n].*?)\s*\b(\w+);(?:[ \t]*/\*[ \t]*(.*?)[ \t]*\*/)?", m.group(2), re.M)
            model.dicts[name] = [field for field in fields if field[1] != "struct_size"]
        elif "_tag tag;" in body:
            inner = re.search(r"union \{(.*?)\} value;", body, re.S).group(1)
            model.unions[name] = re.findall(r"^\s+(.+?)\s*\b(\w+);", inner, re.M)
        elif name.endswith("_result"):
            model.records[name] = re.findall(r"^\s+(.+?)\s*\b(\w+);", body, re.M)


def _read_functions(model, text, group):
    for m in re.finditer(r"(?:/\*((?:(?!\*/).)*?)\*/\s*)?MARGEN_API\s+([^;(]+?)\s*\b(margen_\w+)\(([^;]*?)\);", text, re.S):
        comment, ret, name, params = m.group(1) or "", m.group(2).strip(), m.group(3), m.group(4)
        idl = comment.strip().split("\n")[0].strip()
        plist = []
        if params.strip() not in ("", "void"):
            for raw in _split_params(params):
                note = " ".join(re.findall(r"/\*\s*(.*?)\s*\*/", raw))
                clean = _strip_comments(raw).strip()
                ctype, pname = clean.rsplit(" ", 1) if not clean.endswith("*") else (clean, "")
                while pname.startswith("*"):
                    ctype, pname = ctype + "*", pname[1:]
                plist.append(Param(ctype.strip(), pname, None, note))
        fn = Function(name, ret, plist, idl, group)
        model.functions[name] = fn
        model.order.append(name)


def _split_params(params):
    """Splits a parameter list at its commas, leaving the commas inside comments (`/* optional, default: 0 */`)."""
    out, cur, i = [], "", 0
    while i < len(params):
        if params.startswith("/*", i):
            end = params.index("*/", i) + 2
            cur, i = cur + params[i:end], end
            continue
        if params[i] == ",":
            out.append(cur)
            cur = ""
        else:
            cur += params[i]
        i += 1
    out.append(cur)
    return out


IDL_MEMBER = re.compile(r"^(\w+)\.(.*)$")


def _describe(model, fn):
    """Fills fn.kind, fn.iface, fn.member and the parameter kinds."""
    for p in fn.params:
        p.kind = classify(model, p.ctype)
    fn.kind_of_return = None if fn.ret in ("void", "margen_status") else classify(model, fn.ret)
    n = fn.name
    for suffix, kind in (("_release_later", "release_later"), ("_release", "release"), ("_retain", "retain"),
                         ("_downcast", "downcast")):
        if n.endswith(suffix) and n[:-len(suffix)] in model.interfaces:
            fn.kind, fn.self_iface = kind, n[:-len(suffix)]
            return
    m = IDL_MEMBER.match(fn.idl)
    if not m:
        return
    fn.iface, decl = m.group(1), m.group(2)
    attr = re.match(r"(?:readonly )?attribute .*?(\w+);\s*\((getter|setter)\)", decl)
    if attr:
        fn.member, fn.kind = attr.group(1), attr.group(2)
    elif decl.startswith("constructor("):
        fn.member, fn.kind = "constructor", "constructor"
    elif decl.startswith("static "):
        sm = re.match(r"static (?:readonly )?(?:attribute )?.*?(\w+)\s*(\(|;)", decl)
        fn.member, fn.kind = sm.group(1), "static"
    elif decl.startswith("stringifier"):
        fn.member, fn.kind = "toString", "operation"
    else:
        om = re.match(r"(?:\[[^\]]*\]\s*)?.*?(\w+)\((.*)\);", decl)
        if om:
            fn.member, fn.kind = om.group(1), "operation"
    if fn.is_member and len(fn.params) > fn.self_index and fn.params[fn.self_index].name == "self":
        fn.self_iface = fn.params[fn.self_index].kind.split(":", 1)[1]
        iface = model.interfaces.get(fn.self_iface)
        if iface is not None and iface.idl is None:
            iface.idl = fn.iface


def load(root=ROOT):
    model = Model()
    texts = []
    for group, path in [("common", COMMON)] + HEADERS:
        with open(os.path.join(root, path), encoding="utf-8") as f:
            texts.append((group, f.read()))
    for group, text in texts:
        _read_types(model, text, group)
        _read_structs(model, text)
    for name, fields in list(model.dicts.items()):
        model.dicts[name] = [Field(t, n, classify(model, t), note) for t, n, note in fields]
    for structs in (model.unions, model.records):
        for name, members in list(structs.items()):
            structs[name] = [Field(t, n, classify(model, t)) for t, n in members]
    for group, text in texts:
        if group != "common":
            _read_functions(model, text, group)
    for name in model.order:
        _describe(model, model.functions[name])
    # Interfaces with no member of their own get their WebIDL name from the C name's section heading.
    for group, text in texts:
        for m in re.finditer(r"/\* (\w+): reference counting and casts", text):
            c = "margen_" + snake(m.group(1))
            for iface in model.interfaces.values():
                if iface.idl is None and _loose(iface.c) == _loose(c):
                    iface.idl = m.group(1)
    return model


def snake(name):
    s = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name)
    s = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", s)
    return s.lower()


def _loose(c):
    return c.replace("_", "")


def summary(model):
    kinds = {}
    for fn in model.functions.values():
        kinds[fn.kind] = kinds.get(fn.kind, 0) + 1
    return "%d functions (%s), %d interfaces, %d dictionaries, %d unions, %d enumerations" % (
        len(model.functions), ", ".join("%s %d" % kv for kv in sorted(kinds.items())), len(model.interfaces),
        len(model.dicts), len(model.unions), len(model.enums))


if __name__ == "__main__":
    m = load()
    print(summary(m))
    missing = [i.c for i in m.interfaces.values() if i.idl is None]
    print("interfaces without a WebIDL name:", missing)
