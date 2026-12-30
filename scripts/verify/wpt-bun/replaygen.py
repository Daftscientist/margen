#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Writes the call tables of the trace replayers for C, C++ and Rust (docs/TESTING.md, "One test suite, five
languages").

A replayer receives the steps of a trace one at a time from replay.py, as JSON: the C function the step called and its
arguments, in the C function's parameter order (the object it is called on first, then the document of a constructor,
then the inputs). Each language's call table has one entry per web API function, which converts those arguments to the
language's own types and makes the call through the language's public API:

  C     the C function itself (margen/margen.h);
  C++   the method of the C++ layer (margen/web.hpp) whose body calls that C function: `element.set_attribute(n, v)`;
  Rust  the method of the margen crate whose body calls it: `element.set_attribute(n, v)?`.

The C++ and Rust methods are found by reading the generated sources of those layers, so each table follows the API as
it is. A function whose argument or result types a table cannot convert gets an entry that answers "not translated",
with the reason; replay.py counts those.

Usage: replaygen.py OUT_DIR       writes OUT_DIR/c_calls.c, OUT_DIR/cpp_calls.inc, OUT_DIR/rust_calls.rs
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capi  # noqa: E402

ROOT = capi.ROOT
NUM_C = {"bool": "bool", "i8": "int8_t", "u8": "uint8_t", "i16": "int16_t", "u16": "uint16_t", "i32": "int32_t",
         "u32": "uint32_t", "i64": "int64_t", "u64": "uint64_t", "f32": "float", "f64": "double"}
# Functions the replayers handle themselves: callbacks need a function of the replayer's language.
SPECIAL = {"margen_event_listener_new", "margen_node_filter_new", "margen_mutation_observer_new"}


def replayed_functions(model):
    for name in model.order:
        fn = model.functions[name]
        if fn.kind in ("getter", "setter", "operation", "constructor", "static") and name not in SPECIAL:
            yield fn


def c_params(fn):
    """The parameters replay.py sends, in order: everything except out parameters, `self` before the document."""
    params = [p for p in fn.params if not p.kind.startswith("out")]
    if fn.is_member and fn.document_first:
        params[0], params[1] = params[1], params[0]
    return params


# ---------------------------------------------------------------------------------------------------------------------
# C
# ---------------------------------------------------------------------------------------------------------------------

def c_slice_type(model, elem):
    if elem == "str":
        return "margen_str_slice"
    if elem in NUM_C:
        return "margen_%s_slice" % elem
    for name, ctype in model.slices.items():
        if capi.element_kind(model, ctype) == elem:
            return name
    raise ValueError(elem)


def c_in(model, kind, v):
    """A C expression converting JSON value `v` (a `const json*`) to the C argument of `kind`."""
    k, _, arg = kind.partition(":")
    if k == "handle":
        return "(%s*)rp_obj(%s)" % (arg, v)
    if k in ("f32", "f64"):
        return "(%s)rp_num(%s)" % (NUM_C[k], v)
    if k == "bool":
        return "rp_bool(%s)" % v
    if k in NUM_C:
        return "(%s)rp_int(%s)" % (NUM_C[k], v)
    if k == "enum":
        return "(%s)rp_int(%s)" % (arg, v)
    if k == "str":
        return "rp_str(%s)" % v
    if k == "opt":
        conv = "rp_bool(%s)" % v if arg == "bool" else "(%s)rp_num(%s)" % (NUM_C[arg], v) if arg in ("f32", "f64") \
            else "(%s)rp_int(%s)" % (NUM_C[arg], v)
        return "(rp_null(%s) ? (margen_optional_%s){ false, 0 } : (margen_optional_%s){ true, %s })" % (
            v, arg, arg, conv)
    if k == "opt-enum":
        short = arg[len("margen_"):]
        return "(rp_null(%s) ? (margen_optional_%s){ false, (margen_%s)0 } : (margen_optional_%s){ true, (margen_%s)rp_int(%s) })" % (
            v, short, short, short, short, v)
    if k == "slice":
        return "rp_slice_%s(%s)" % (re.sub(r"\W", "_", arg), v)
    if k == "union":
        return "rp_union_%s(%s)" % (arg, v)
    if k == "union-ptr":
        return "rp_union_ptr_%s(%s)" % (arg, v)
    if k == "dict":
        return "rp_dict_%s(%s)" % (arg, v)
    raise ValueError(kind)


def c_out_type(model, kind):
    k, _, arg = kind.partition(":")
    if k == "handle":
        return arg + "*"
    if k == "string":
        return "margen_string"
    if k in NUM_C:
        return NUM_C[k]
    if k == "enum":
        return arg
    if k == "opt":
        return "margen_optional_" + arg
    if k == "opt-enum":
        return "margen_optional_" + arg[len("margen_"):]
    if k == "array":
        if arg == "string":
            return "margen_string_array"
        if arg in NUM_C:
            return "margen_%s_array" % arg
        return [n for n, t in model.arrays.items() if capi.element_kind(model, t) == arg][0]
    if k in ("union-result", "record"):
        return arg
    raise ValueError(kind)


def c_put_part(model, kind, var, depth=0):
    """C statements writing C value `var` of `kind` to the answer, when it is part of a larger one: nothing is freed."""
    k, _, arg = kind.partition(":")
    if k == "handle":
        return ["rp_put_obj(%s_retain(%s));" % (arg, var)]
    if k == "string":
        return ["rp_put_string(%s, false);" % var]
    if k == "array":
        i = "ijk"[depth]
        return (["rp_put_raw(\"[\");", "for (size_t %s = 0; %s < %s.len; %s++) {" % (i, i, var, i),
                 "    if (%s) rp_put_raw(\",\");" % i]
                + ["    " + line for line in c_put_part(model, arg, "%s.items[%s]" % (var, i), depth + 1)]
                + ["}", "rp_put_raw(\"]\");"])
    if k == "record":
        lines = []
        for n, f in enumerate(model.records[arg]):
            lines.append("rp_put_raw(\"%s\\\"%s\\\":\");" % ("," if n else "{", f.name))
            lines += c_put_part(model, f.kind, "%s.%s" % (var, f.name), depth)
        lines.append("rp_put_raw(\"}\");")
        if arg in capi.NULL_MARKS:
            return ["if (!%s.%s.data) rp_put_raw(\"null\"); else {" % (var, capi.NULL_MARKS[arg])] + ["    " + line for line in lines] + ["}"]
        return lines
    if k == "union-result":
        lines = ["if ((int64_t)%s.tag < 0) rp_put_raw(\"null\"); else {" % var,
                 "rp_put_raw(\"{\\\"u\\\":\"); rp_put_int((int64_t)%s.tag); rp_put_raw(\",\\\"v\\\":\");" % var,
                 "switch ((int64_t)%s.tag) {" % var]
        for i, f in enumerate(model.unions[arg]):
            lines.append("case %d: %s break;" % (i, " ".join(c_put_part(model, f.kind, "%s.value.%s" % (var, f.name), depth))))
        return lines + ["}", "rp_put_raw(\"}\");", "}"]
    return c_put(model, kind, var)


def c_put(model, kind, var):
    """C statements writing C value `var` of `kind` to the answer (and freeing what the caller owns)."""
    k, _, arg = kind.partition(":")
    if k == "handle":
        return ["rp_put_obj(%s);" % var]
    if k == "string":
        return ["rp_put_string(%s, true);" % var]
    if k in ("f32", "f64"):
        return ["rp_put_num((double)%s);" % var]
    if k == "bool":
        return ["rp_put_bool(%s);" % var]
    if k in NUM_C or k == "enum":
        return ["rp_put_int((int64_t)%s);" % var]
    if k in ("opt", "opt-enum"):
        if arg in ("f32", "f64"):
            put = "rp_put_num((double)%s.value)" % var
        elif arg == "bool":
            put = "rp_put_bool(%s.value)" % var
        else:
            put = "rp_put_int((int64_t)%s.value)" % var
        return ["if (%s.has_value) %s; else rp_put_raw(\"null\");" % (var, put)]
    if k == "array":
        return c_put_part(model, kind, var) + ["%s_free(%s);" % (c_out_type(model, kind), var)]
    if k in ("union-result", "record"):
        return c_put_part(model, kind, var) + ["%s_clear(&%s);" % (arg, var)]
    raise ValueError(kind)


def c_union_and_dict_builders(model):
    out = []
    for name in sorted(model.dicts):
        out.append("static const %s* rp_dict_%s(const json* v);" % (name, name))
    for name in sorted(n for n in model.unions if not n.endswith("_result")):
        out.append("static %s rp_union_%s(const json* v);" % (name, name))
        out.append("static const %s* rp_union_ptr_%s(const json* v) {" % (name, name))
        out.append("    if (rp_null(v)) return NULL;")
        out.append("    %s* u = (%s*)rp_scratch(sizeof(%s)); *u = rp_union_%s(v); return u;" % (name, name, name, name))
        out.append("}")
    slice_elems = set()
    for fn in replayed_functions(model):
        for p in c_params(fn):
            if p.kind.startswith("slice:"):
                slice_elems.add(p.kind.split(":", 1)[1])
    for name, fields in model.dicts.items():
        for f in fields:
            if f.kind.startswith("slice:"):
                slice_elems.add(f.kind.split(":", 1)[1])
    for name, members in model.unions.items():
        for f in members:
            if f.kind.startswith("slice:"):
                slice_elems.add(f.kind.split(":", 1)[1])
    for elem in sorted(slice_elems):
        st = c_slice_type(model, elem)
        fname = re.sub(r"\W", "_", elem)
        if elem == "str":
            ct = "margen_str"
        elif elem in NUM_C:
            ct = NUM_C[elem]
        elif elem.startswith("handle:"):
            ct = elem.split(":", 1)[1] + "*"
        elif elem.startswith(("union:", "dict:")):
            ct = elem.split(":", 1)[1]
        else:
            raise ValueError(elem)
        out.append("static %s rp_slice_%s(const json* v) {" % (st, fname))
        out.append("    %s s; memset(&s, 0, sizeof s);" % st)
        out.append("    if (rp_null(v)) return s;")
        out.append("    %s* items = (%s*)rp_scratch((v->length + 1) * sizeof(%s));" % (ct, ct, ct))
        out.append("    for (size_t i = 0; i < v->length; i++) items[i] = %s%s;" % (
            "*" if elem.startswith("dict:") else "", c_in(model, elem, "&v->items[i]")))
        out.append("    memcpy(&s, &(struct { const void* p; size_t n; }){ items, v->length }, sizeof s);")
        out.append("    return s;")
        out.append("}")
    for name, members in sorted(model.unions.items()):
        if name.endswith("_result"):
            continue
        out.append("static %s rp_union_%s(const json* v) {" % (name, name))
        out.append("    %s u; memset(&u, 0, sizeof u);" % name)
        out.append("    int64_t tag = rp_int(rp_key(v, \"u\")); const json* x = rp_key(v, \"v\");")
        out.append("    u.tag = (%s_tag)tag;" % name)
        out.append("    switch (tag) {")
        for i, f in enumerate(members):
            if f.kind.startswith("dict:"):
                expr = "rp_dict_%s(x)" % f.kind.split(":", 1)[1]
            else:
                expr = c_in(model, f.kind, "x")
            out.append("    case %d: u.value.%s = %s; break;" % (i, f.name, expr))
        out.append("    }")
        out.append("    return u;")
        out.append("}")
    for name, fields in sorted(model.dicts.items()):
        names = [f.name for f in fields]
        out.append("static const %s* rp_dict_%s(const json* v) {" % (name, name))
        out.append("    if (rp_null(v)) return NULL;")
        out.append("    %s* d = (%s*)rp_scratch(sizeof(%s)); %s_default(d);" % (name, name, name, name))
        out.append("    const json* x; (void)x;")
        for f in fields:
            if f.name.startswith("has_") and f.name[4:] in names:
                continue
            if f.kind.startswith("dict:"):
                expr = "rp_dict_%s(x)" % f.kind.split(":", 1)[1]
            else:
                expr = c_in(model, f.kind, "x")
            line = "    if ((x = rp_key(v, \"%s\")) != NULL) { d->%s = %s;" % (f.name, f.name, expr)
            if "has_" + f.name in names:
                line += " d->has_%s = true;" % f.name
            out.append(line + " }")
        out.append("    return d;")
        out.append("}")
    # Inline, so that the builders no call uses are not reported as unused.
    return [line.replace("static ", "static inline ", 1) if line.startswith("static ") else line for line in out]


def c_call(model, fn):
    out = ["static void rpc_%s(const json* a) {" % fn.name[len("margen_"):]]
    params = c_params(fn)
    out.append("    if (a->length != %d) { rp_not_translated(\"argument count\"); return; }" % len(params))
    args, decls, post = [], [], []
    for p in fn.params:
        if p.kind.startswith("out-"):
            inner = p.kind[len("out-"):]
            ct = c_out_type(model, inner)
            decls.append("%s out_%s; memset(&out_%s, 0, sizeof out_%s);" % (ct, p.name, p.name, p.name))
            post += c_put(model, inner, "out_" + p.name)
            args.append("&out_" + p.name)
            continue
        args.append(c_in(model, p.kind, "&a->items[%d]" % params.index(p)))
    out += ["    " + d for d in decls]
    call = "%s(%s)" % (fn.name, ", ".join(args))
    if fn.returns_status:
        out.append("    margen_status s = %s;" % call)
        out.append("    if (s != 0) { rp_error(); return; }")
    elif fn.ret == "void":
        out.append("    %s;" % call)
    else:
        out.append("    %s v = %s;" % (c_out_type(model, fn.kind_of_return), call))
        post = c_put(model, fn.kind_of_return, "v")
        if fn.nullable_list:
            post = ["if (!v.items) rp_put_raw(\"null\"); else {"] + post + ["}"]
    if not post:
        post = ["rp_put_raw(\"null\");"]
    out += ["    " + line for line in post]
    out.append("}")
    return out


def write_c(model, path):
    out = ["/* Generated by scripts/verify/wpt-bun/replaygen.py from Margen's C headers. Do not edit. */"]
    out += c_union_and_dict_builders(model)
    names = []
    for fn in replayed_functions(model):
        out += c_call(model, fn)
        names.append(fn.name)
    names.sort()
    out.append("static const rp_entry rp_calls[] = {")
    out += ["    { \"%s\", rpc_%s }," % (n, n[len("margen_"):]) for n in names]
    out.append("};")
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")
    return len(names)


# ---------------------------------------------------------------------------------------------------------------------
# Reading the C++ and Rust layers: which method calls which C function
# ---------------------------------------------------------------------------------------------------------------------

class Method:
    def __init__(self, owner, name, params, ret, static, cfn):
        self.owner, self.name, self.params, self.ret, self.static, self.cfn = owner, name, params, ret, static, cfn


def split_top(text):
    out, depth, cur = [], 0, ""
    for ch in text:
        if ch in "(<[{":
            depth += 1
        elif ch in ")>]}":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def first_c_call(body, model):
    for m in re.finditer(r"\b(margen_[a-z0-9_]+)\(", body):
        name = m.group(1)
        fn = model.functions.get(name)
        if fn and fn.kind in ("getter", "setter", "operation", "constructor", "static") or name in SPECIAL:
            return name
    return None


def read_cpp(model):
    text = open(os.path.join(ROOT, "crates/margen/webapi/margen/web.hpp")).read()
    methods = {}
    pat = re.compile(r"^inline ([^\n(]*?)\b(\w+)::(\w+)\(([^)]*)\)( const)?\n\{\n(.*?)\n\}\n", re.M | re.S)
    for m in pat.finditer(text):
        ret, owner, name, params, const, body = m.groups()
        cfn = first_c_call(body, model)
        if not cfn:
            continue
        plist = []
        for p in split_top(params):
            pm = re.match(r"(.*?)(\w+)$", p.strip())
            plist.append((pm.group(1).strip(), pm.group(2)))
        static = not const
        meth = Method(owner, name, plist, ret.strip(), static, cfn)
        # Of the overloads that call one C function, the one taking every argument.
        prev = methods.get(cfn)
        if prev is None or len(plist) > len(prev.params) or (
                len(plist) == len(prev.params) and "initializer_list" in " ".join(t for t, _ in prev.params)):
            methods[cfn] = meth
    structs, variants, enums = {}, {}, set()
    for m in re.finditer(r"^struct (\w+) \{\n(.*?)\n\};", text, re.M | re.S):
        fields = []
        for line in m.group(2).split("\n"):
            fm = re.match(r"\s+(.+?) (\w+)(?: = .*| ?\{\})?;\s*(?://.*)?$", line)
            # A member function has a "(" before any initializer; a field may have one in it (`= static_cast<...>(...)`).
            if fm and "(" not in line.split(" = ", 1)[0]:
                fields.append((fm.group(1), fm.group(2)))
        structs[m.group(1)] = fields
    for m in re.finditer(r"^struct (\w+) : std::variant<(.*)> \{", text, re.M):
        variants[m.group(1)] = split_top(m.group(2))
    for m in re.finditer(r"^enum class (\w+)", text, re.M):
        enums.add(m.group(1))
    classes = dict(re.findall(r"^class (\w+)[^\n]*\{\npublic:\n    using c_type = (margen_\w+);", text, re.M))
    return methods, structs, variants, enums, classes


# The generated Rust layer: each file and its module in the margen crate.
RUST_MODULES = [("crates/domtree/webapi/rust/dom.rs", "dom"), ("crates/markdom/webapi/rust/html.rs", "html"),
                ("crates/svgdom/webapi/rust/svg.rs", "svg"),
                ("crates/cssstyle/webapi/rust/cssom.rs", "cssom"),
                ("crates/boxlayout/webapi/rust/cssom_view.rs", "cssom_view"),
                ("crates/animtimeline/webapi/rust/web_animations.rs", "web_animations")]


def read_rust(model):
    methods = {}
    traits = set()
    structs, variants, enums = {}, {}, set()
    for rel, module in RUST_MODULES:
        text = open(os.path.join(ROOT, rel)).read()
        owner = None
        lines = text.split("\n")
        i = 0
        while i < len(lines):
            line = lines[i]
            im = re.match(r"^impl (\w+) \{", line) or re.match(r"^impl (?:\w+) for (\w+) \{", line)
            tm = re.match(r"^impl (\w+) for \w+ \{", line)
            if tm and tm.group(1)[0].isupper() and tm.group(1) not in ("PartialEq", "Eq", "Default", "Clone", "Drop", "Handle", "Deref"):
                traits.add("%s::%s" % (module, tm.group(1)))
            if im:
                owner = im.group(1)
            elif re.match(r"^(impl|pub struct|pub enum|mod|pub mod|\}$)", line) and not line.startswith("impl " + str(owner)):
                if line == "}":
                    owner = None
            fm = re.match(r"^    (?:pub )?fn (\w+)\((.*)\)(?: -> (.+?))? \{$", line)
            if owner and fm:
                body = []
                j = i + 1
                while j < len(lines) and lines[j] != "    }":
                    body.append(lines[j])
                    j += 1
                cfn = first_c_call("\n".join(body), model)
                if cfn and fm.group(1) not in ("from_owned", "from_borrowed", "downcast", "to_c", "from_c"):
                    params = []
                    static = True
                    for p in split_top(fm.group(2)):
                        if p in ("&self", "self"):
                            static = False
                            continue
                        pn, pt = p.split(":", 1)
                        params.append((pt.strip(), pn.strip()))
                    meth = Method("%s::%s" % (module, owner), fm.group(1), params, (fm.group(3) or "()").strip(),
                                  static, cfn)
                    prev = methods.get(cfn)
                    if prev is None or len(params) > len(prev.params):
                        methods[cfn] = meth
                i = j
            i += 1
        for m in re.finditer(r"^pub struct (\w+) \{\n(.*?)\n\}", text, re.M | re.S):
            fields = re.findall(r"^    pub (\w+): (.+),$", m.group(2), re.M)
            structs[m.group(1)] = ("%s::%s" % (module, m.group(1)), [(t, n) for n, t in fields])
        for m in re.finditer(r"^pub enum (\w+) \{\n(.*?)\n\}", text, re.M | re.S):
            vs = re.findall(r"^    (\w+)(?:\((.+)\))?,$", m.group(2), re.M)
            if any(t for _, t in vs):
                variants[m.group(1)] = ("%s::%s" % (module, m.group(1)), vs)
            else:
                enums.add(m.group(1))
                structs.pop(m.group(1), None)
    classes = {}   # Rust type name -> C interface name
    for rel, module in RUST_MODULES:
        text = open(os.path.join(ROOT, rel)).read()
        for name, c in re.findall(r"^pub struct (\w+)\(core::ptr::NonNull<ffi::(margen_\w+)>\)", text, re.M):
            classes[name] = c
    qualified = {}
    for rel, module in RUST_MODULES:
        text = open(os.path.join(ROOT, rel)).read()
        for name in re.findall(r"^pub (?:struct|enum) (\w+)", text, re.M):
            qualified.setdefault(name, "%s::%s" % (module, name))
    model.rust_traits = sorted(traits)
    return methods, structs, variants, enums, classes, qualified


# ---------------------------------------------------------------------------------------------------------------------
# C++
# ---------------------------------------------------------------------------------------------------------------------

class Untranslatable(Exception):
    pass


def check_dictionary(model, layer, name, fields):
    """Stops when the layer's struct `name`, as read here, lacks a member of the C dictionary it mirrors: the replayer
    would drop that member without a word, and the language would seem to behave differently. Returns the C name of each
    field: C has an underscore after a name that is a word of its own (`inline_`), a layer only when it is one there too, and
    Rust after its own words (`type_`)."""
    key = "margen" + name.lower()
    for c_name, c_fields in model.dicts.items():
        if c_name.replace("_", "") != key:
            continue
        names = [f.name for f in c_fields]
        c_names = {n: n if n in names else n[:-1] if n.endswith("_") and n[:-1] in names else n + "_" for n in fields}
        have = set(c_names.values())
        lacking = [n for n in names if n not in have and not (n.startswith("has_") and n[4:] in names)]
        if lacking:
            sys.exit("replaygen.py: %s: %s has no member read for %s" % (layer, name, ", ".join(lacking)))
        return c_names
    return {n: n for n in fields}


def cpp_root(t, ctx):
    """The C++ class of the root interface of class `t`."""
    classes, model = ctx[4], ctx[5]
    root_c = model.interfaces[classes[t]].root
    return [name for name, c in classes.items() if c == root_c][0]


def cpp_value(t, v, ctx):
    """(storage type, C++ expression building the stored value from JSON `v`) for parameter or field type `t`."""
    _, structs, variants, enums, classes = ctx[:5]
    t = t.strip()
    prim = {"bool": "rp_bool(%s)", "double": "rp_num(%s)", "float": "(float)rp_num(%s)"}
    if t in prim:
        return t, prim[t] % v
    if re.match(r"u?int\d+_t$", t):
        return t, "(%s)rp_int(%s)" % (t, v)
    if t in ("std::string_view", "std::string"):
        return "std::string", "rp_string(%s)" % v
    m = re.match(r"std::optional<(.+)>$", t)
    if m:
        inner_t, inner = cpp_value(m.group(1), v, ctx)
        return "std::optional<%s>" % inner_t, "(rp_null(%s) ? std::optional<%s>() : std::optional<%s>(%s))" % (
            v, inner_t, inner_t, inner)
    if t in classes:
        # Objects are kept as their root interface (`EventTarget` for a node); a derived one is reached with the
        # layer's own checked cast, `Element::downcast(target)`.
        root = cpp_root(t, ctx)
        if root == t:
            return t, "rp_obj<%s>(%s)" % (t, v)
        if not ctx[5].interfaces[classes[t]].downcast:
            return t, "rp_derived<%s>(%s)" % (t, v)
        return t, "rp_cast(%s::downcast(rp_obj<%s>(%s)))" % (t, root, v)
    if t in enums:
        return t, "static_cast<%s>(rp_int(%s))" % (t, v)
    if t in variants:
        alts = variants[t]
        cases = []
        for i, alt in enumerate(alts):
            st, expr = cpp_value(alt, "x", ctx)
            cases.append("if (tag == %d) return %s{std::in_place_index<%d>, %s};" % (i, t, i, expr))
        return t, "[&](const json* u) { int64_t tag = rp_int(rp_key(u, \"u\")); const json* x = rp_key(u, \"v\"); %s throw rp_untranslatable(\"union member\"); }(%s)" % (
            " ".join(cases), v)
    if t in structs:
        check_dictionary(ctx[5], "C++", t, [fname for _, fname in structs[t]])
        sets = []
        for ft, fname in structs[t]:
            # A member whose null is not the same as leaving it out is an option of an option.
            if ft.startswith("std::optional<std::optional<"):
                st, expr = cpp_value(ft[len("std::optional<"):-1], "x", ctx)
                expr = "std::make_optional(%s)" % expr
            else:
                st, expr = cpp_value(ft, "x", ctx)
            sets.append("if (const json* x = rp_key(d, \"%s\")) r.%s = %s;" % (fname, fname, expr))
        return t, "[&](const json* d) { (void)d; %s r{}; %s return r; }(%s)" % (t, " ".join(sets), v)
    m = re.match(r"std::shared_ptr<const (\w+)>$", t)   # a dictionary in a dictionary
    if m:
        inner_t, inner = cpp_value(m.group(1), v, ctx)
        return t, "std::make_shared<const %s>(%s)" % (inner_t, inner)
    m = re.match(r"std::vector<(.+)>$", t)
    if m:
        inner_t, inner = cpp_value(m.group(1), "x", ctx)
        return t, "[&](const json* s) { %s r; for (size_t i = 0; i < s->length; i++) { const json* x = &s->items[i]; r.push_back(%s); } return r; }(%s)" % (
            "std::vector<%s>" % inner_t, inner, v)
    raise Untranslatable(t)


def cpp_param(t, v, ctx):
    """(declaration of a local `p`, expression passing it) for a parameter of type `t`."""
    t = t.strip()
    m = re.match(r"std::optional<std::span<const (\w+)>>$", t)   # a list that may be null
    if m:
        st, expr = cpp_value("std::optional<std::vector<%s>>" % m.group(1), v, ctx)
        return st, expr, "({} ? std::optional<std::span<const %s>>(*{}) : std::nullopt)" % m.group(1)
    m = re.match(r"const (.+)&$", t)
    if m:
        st, expr = cpp_value(m.group(1), v, ctx)
        return st, expr, "{}"
    m = re.match(r"const (\w+)\*$", t)
    if m:
        st, expr = cpp_value("std::optional<%s>" % m.group(1), v, ctx)
        return st, expr, "({} ? &*{} : nullptr)"
    m = re.match(r"std::span<const (.+)>$", t)
    if m:
        elem = m.group(1)
        if elem == "std::string_view":
            st, expr = cpp_value("std::vector<std::string>", v, ctx)
            return st, expr, "rp_views({})"
        st, expr = cpp_value("std::vector<%s>" % elem, v, ctx)
        return st, expr, "std::span<const %s>({})" % elem
    if t == "std::string_view":
        return "std::string", "rp_string(%s)" % v, "std::string_view({})"
    if t == "std::optional<std::string_view>":
        return "std::optional<std::string>", "rp_opt_string(%s)" % v, "rp_view({})"
    st, expr = cpp_value(t, v, ctx)
    return st, expr, "{}"


def cpp_put(t, var, ctx, depth=0):
    """C++ statements writing the value `var` of type `t` to the answer. `depth` numbers the names in nested values."""
    w, i, deeper = "w%d" % depth, "i%d" % depth, depth + 1
    _, structs, variants, enums, classes = ctx[:5]
    t = t.strip()
    if t == "void":
        return "rp_put_raw(\"null\");"
    if t == "bool":
        return "rp_put_bool(%s);" % var
    if t in ("double", "float"):
        return "rp_put_num(%s);" % var
    if re.match(r"u?int\d+_t$", t):
        return "rp_put_int((int64_t)%s);" % var
    if t == "std::string":
        return "rp_put_str(%s);" % var
    if t in classes:
        root = cpp_root(t, ctx)
        # A DOMRect is a DOMRectReadOnly, but no cast leads back: programs never need one. It is kept as both.
        both = root != t and not ctx[5].interfaces[classes[t]].downcast
        return "rp_put_obj<%s>(%s);" % (root, var) + (" rp_keep_derived<%s>(%s);" % (t, var) if both else "")
    if t in enums:
        return "rp_put_int((int64_t)%s);" % var
    if t in structs:   # a returned dictionary
        return "".join("rp_put_raw(\"%s\\\"%s\\\":\"); { %s } " % (
            "," if n else "{", fname, cpp_put(ft, "%s.%s" % (var, fname), ctx, deeper))
            for n, (ft, fname) in enumerate(structs[t])) + "rp_put_raw(\"}\");"
    m = re.match(r"std::optional<(.+)>$", t)
    if m:
        inner = m.group(1)
        if inner in variants:
            cases = " ".join("if (%s->index() == %d) { rp_put_raw(\"{\\\"u\\\":%d,\\\"v\\\":\"); auto&& %s = std::get<%d>(*%s); %s rp_put_raw(\"}\"); }" % (
                var, n, n, w, n, var, cpp_put(alt, w, ctx, deeper)) for n, alt in enumerate(variants[inner]))
            return "if (!%s) rp_put_raw(\"null\"); else { %s }" % (var, cases)
        return "if (!%s) rp_put_raw(\"null\"); else { auto&& %s = *%s; %s }" % (var, w, var, cpp_put(inner, w, ctx, deeper))
    m = re.match(r"std::vector<(.+)>$", t)
    if m:
        return "rp_put_raw(\"[\"); for (size_t %s = 0; %s < %s.size(); %s++) { if (%s) rp_put_raw(\",\"); auto&& %s = %s[%s]; %s } rp_put_raw(\"]\");" % (
            i, i, var, i, i, w, var, i, cpp_put(m.group(1), w, ctx, deeper))
    raise Untranslatable("result " + t)


def write_cpp(model, path):
    methods, structs, variants, enums, classes = read_cpp(model)
    ctx = (methods, structs, variants, enums, classes, model)
    out = ["// Generated by scripts/verify/wpt-bun/replaygen.py from margen/web.hpp. Do not edit."]
    names, missing = [], {}
    for fn in replayed_functions(model):
        meth = methods.get(fn.name)
        params = c_params(fn)
        body = []
        try:
            if meth is None:
                raise Untranslatable("no C++ method calls it")
            receiver = None
            pi = 0
            if not meth.static:
                receiver = "self"
                body.append("auto self = %s;" % cpp_value(meth.owner, "&a->items[0]", ctx)[1])
                pi = 1
            if len(meth.params) != len(params) - pi:
                raise Untranslatable("%d C++ parameters for %d C arguments" % (len(meth.params), len(params) - pi))
            passes = []
            for j, (pt, pn) in enumerate(meth.params):
                st, expr, pas = cpp_param(pt, "&a->items[%d]" % (pi + j), ctx)
                body.append("%s p%d = %s;" % (st, j, expr))
                passes.append(pas.replace("{}", "p%d" % j))
            call = "%s%s(%s)" % ("self." if receiver else "%s::" % meth.owner, meth.name, ", ".join(passes))
            ret = meth.ret
            if ret == "void":
                body.append("%s;" % call)
                body.append(cpp_put("void", "", ctx))
            else:
                body.append("auto r = %s;" % call)
                body.append(cpp_put(ret, "r", ctx))
            entry = "static void rpx_%s(const json* a) {\n    if (a->length != %d) throw rp_untranslatable(\"argument count\");\n    %s\n}" % (
                fn.name, len(params), "\n    ".join(body))
        except Untranslatable as e:
            missing[fn.name] = str(e)
            entry = "static void rpx_%s(const json*) { throw rp_untranslatable(%s); }" % (
                fn.name, cstr("C++: " + str(e)))
        out.append(entry)
        names.append(fn.name)
    names.sort()
    out.append("static const rp_entry rp_calls[] = {")
    out += ["    { \"%s\", rpx_%s }," % (n, n) for n in names]
    out.append("};")
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")
    return len(names), missing


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


# ---------------------------------------------------------------------------------------------------------------------
# Rust
# ---------------------------------------------------------------------------------------------------------------------

def rust_root(t, ctx):
    """The Rust type of the root interface of class `t`."""
    classes, model = ctx[4], ctx[-1]
    root_c = model.interfaces[classes[t]].root
    return [name for name, c in classes.items() if c == root_c][0]


def rust_value(t, v, ctx):
    """A Rust expression building an owned value of type `t` from JSON `v` (a `&Json`)."""
    methods, structs, variants, enums, classes, qualified = ctx[:6]
    t = t.strip()
    if t == "bool":
        return "rp_bool(%s)" % v
    if t in ("f64", "f32"):
        return "rp_num(%s) as %s" % (v, t)
    if re.match(r"[iu](8|16|32|64)$", t):
        return "rp_int(%s) as %s" % (v, t)
    if t == "String":
        return "rp_string(%s)" % v
    m = re.match(r"Option<(.+)>$", t)
    if m:
        return "(if rp_null(%s) { None } else { Some(%s) })" % (v, rust_value(m.group(1), v, ctx))
    m = re.match(r"Box<(\w+)>$", t)   # a dictionary in a dictionary
    if m:
        return "Box::new(%s)" % rust_value(m.group(1), v, ctx)
    m = re.match(r"Vec<(.+)>$", t)
    if m:
        return "rp_items(%s).iter().map(|x| %s).collect::<Vec<_>>()" % (v, rust_value(m.group(1), "x", ctx))
    if t in classes:
        # Objects are kept as their root interface (`EventTarget` for a node); a derived one is reached with the
        # crate's own checked cast, `Element::downcast(&target)`.
        root = rust_root(t, ctx)
        if root == t:
            return "rp_obj::<%s>(%s)" % (qualified[t], v)
        if not ctx[-1].interfaces[classes[t]].downcast:
            return "rp_derived::<%s>(%s)" % (qualified[t], v)
        return "%s::downcast(&rp_obj::<%s>(%s)).expect(\"an object of the type the call takes\")" % (
            qualified[t], qualified[root], v)
    if t in enums:
        return "%s::from_c(rp_int(%s) as _)" % (qualified[t], v)
    if t in variants:
        q, vs = variants[t]
        arms = []
        for i, (vn, vt) in enumerate(vs):
            arms.append("%d => %s::%s(%s)," % (i, q, vn, rust_value(vt, "x", ctx)))
        return "{ let u = %s; let x = rp_key(u, \"v\").unwrap_or(&NULL); match rp_int(rp_key(u, \"u\").unwrap_or(&NULL)) { %s _ => panic!(\"a member the union does not have\") } }" % (
            v, " ".join(arms))
    if t in structs:
        q, fields = structs[t]
        c_names = check_dictionary(ctx[-1], "Rust", t, [fname for _, fname in fields])
        # A member whose null is not the same as leaving it out is an option of an option.
        given = lambda ft: "Some(%s)" % rust_value(ft[len("Option<"):-1], "x", ctx) if ft.startswith("Option<Option<") \
            else rust_value(ft, "x", ctx)   # noqa: E731
        sets = " ".join("if let Some(x) = rp_key(d, \"%s\") { r.%s = %s; }" % (c_names[fname], fname, given(ft))
                        for ft, fname in fields)
        return "{ let d = %s; let mut r = %s::default(); %s r }" % (v, q, sets)
    raise Untranslatable(t)


def rust_param(t, v, ctx):
    """(expression building the stored value, expression passing local `{}`) for parameter type `t`."""
    t = t.strip()
    if t == "&str":
        return rust_value("String", v, ctx), "&{}"
    if t == "Option<&str>":
        return rust_value("Option<String>", v, ctx), "{}.as_deref()"
    if t == "&[&str]":
        return rust_value("Vec<String>", v, ctx), "&{}.iter().map(|s| s.as_str()).collect::<Vec<&str>>()"
    m = re.match(r"Option<&\[&(\w+)\]>$", t)   # a list that may be null
    if m:
        return rust_value("Option<Vec<%s>>" % m.group(1), v, ctx), "{}.as_ref().map(|list| list.iter().collect::<Vec<_>>()).as_deref()"
    m = re.match(r"&\[&(\w+)\]$", t)
    if m:
        return rust_value("Vec<%s>" % m.group(1), v, ctx), "&{}.iter().collect::<Vec<_>>()"
    m = re.match(r"&\[(.+)\]$", t)
    if m:
        return rust_value("Vec<%s>" % m.group(1), v, ctx), "&{}"
    m = re.match(r"Option<&(.+)>$", t)
    if m:
        return rust_value("Option<%s>" % m.group(1), v, ctx), "{}.as_ref()"
    m = re.match(r"&(\w+)$", t)
    if m:
        return rust_value(m.group(1), v, ctx), "&{}"
    return rust_value(t, v, ctx), "{}"


def rust_put(t, var, ctx):
    methods, structs, variants, enums, classes, qualified = ctx[:6]
    t = t.strip()
    if t == "()":
        return "rp_put_raw(out, \"null\");"
    if t == "bool":
        return "rp_put_bool(out, %s);" % var
    if t in ("f64", "f32"):
        return "rp_put_num(out, %s as f64);" % var
    if re.match(r"[iu](8|16|32|64)$", t):
        return "rp_put_int(out, %s as i64);" % var
    if t in ("String", "&'static str"):
        return "rp_put_str(out, &%s);" % var
    if t in classes:
        root = qualified[rust_root(t, ctx)]
        # A DomRect is a DomRectReadOnly, but no cast leads back: programs never need one. It is kept as both.
        both = root != qualified[t] and not ctx[-1].interfaces[classes[t]].downcast
        return "{ let root: &%s = &%s; rp_put_obj(out, root.as_raw() as usize, root); %s}" % (
            root, var, "rp_keep_derived(root.as_raw() as usize, &%s); " % var if both else "")
    if t in enums:
        return "rp_put_int(out, %s.to_c() as i64);" % var
    if t in structs:   # a returned dictionary, whose member `type` has another name in Rust
        parts = "".join("rp_put_raw(out, \"%s\\\"%s\\\":\"); %s " % (
            "," if i else "{", "type" if fname == "type_" else fname, rust_put(ft, "r.%s" % fname, ctx)) for i, (ft, fname) in enumerate(structs[t][1]))
        return "{ let r = %s; %s rp_put_raw(out, \"}\"); }" % (var, parts)
    m = re.match(r"Option<(.+)>$", t)
    if m:
        inner = m.group(1)
        if inner in variants:
            q, vs = variants[inner]
            arms = " ".join("%s::%s(w) => { rp_put_raw(out, \"{\\\"u\\\":%d,\\\"v\\\":\"); %s rp_put_raw(out, \"}\"); }" % (
                q, vn, i, rust_put(vt, "w", ctx)) for i, (vn, vt) in enumerate(vs))
            return "match %s { None => rp_put_raw(out, \"null\"), Some(u) => match u { %s } }" % (var, arms)
        return "match %s { None => rp_put_raw(out, \"null\"), Some(w) => { %s } }" % (var, rust_put(inner, "w", ctx))
    m = re.match(r"Vec<(.+)>$", t)
    if m:
        return "rp_put_raw(out, \"[\"); for (i, w) in %s.into_iter().enumerate() { if i > 0 { rp_put_raw(out, \",\"); } %s } rp_put_raw(out, \"]\");" % (
            var, rust_put(m.group(1), "w", ctx))
    raise Untranslatable("result " + t)


def write_rust(model, path):
    methods, structs, variants, enums, classes, qualified = read_rust(model)
    ctx = (methods, structs, variants, enums, classes, qualified, model)
    out = ["// Generated by scripts/verify/wpt-bun/replaygen.py from the margen crate's web API. Do not edit.",
           "#[allow(unused_imports)]",
           "use margen::{%s};" % ", ".join(sorted(module for _, module in RUST_MODULES)),
           "#[allow(unused_imports)]",
           "use margen::{%s};" % ", ".join(t for t in model.rust_traits),
           "#[allow(unused_variables, unused_mut, unused_parens, clippy::all)]",
           "fn rp_call(name: &str, a: &Json, out: &mut String) -> Result<(), Answer> {",
           "    match name {"]
    missing = {}
    count = 0
    for fn in replayed_functions(model):
        meth = methods.get(fn.name)
        params = c_params(fn)
        count += 1
        try:
            if meth is None:
                raise Untranslatable("no Rust method calls it")
            body = ["if rp_items(a).len() != %d { return Err(Answer::Untranslatable(\"argument count\".into())); }" % len(params)]
            pi = 0
            owner = meth.owner.split("::")[1]
            if not meth.static:
                body.append("let this = %s;" % rust_value(owner, "&rp_items(a)[0]", ctx))
                pi = 1
            if len(meth.params) != len(params) - pi:
                raise Untranslatable("%d Rust parameters for %d C arguments" % (len(meth.params), len(params) - pi))
            passes = []
            for j, (pt, pn) in enumerate(meth.params):
                if "impl Fn" in pt:
                    raise Untranslatable("callback parameter")
                build, pas = rust_param(pt, "&rp_items(a)[%d]" % (pi + j), ctx)
                body.append("let p%d = %s;" % (j, build))
                passes.append(pas.replace("{}", "p%d" % j))
            call = "%s%s(%s)" % ("this." if not meth.static else "%s::" % meth.owner, meth.name, ", ".join(passes))
            ret = meth.ret
            rm = re.match(r"Result<(.+), DomException>$", ret)
            if rm:
                body.append("let r = %s.map_err(Answer::Exception)?;" % call)
                ret = rm.group(1)
            else:
                body.append("let r = %s;" % call)
            if ret == "Self":
                ret = owner
            m2 = re.match(r"Option<Self>$", ret)
            if m2:
                ret = "Option<%s>" % owner
            body.append(rust_put(ret, "r", ctx))
            out.append("        \"%s\" => {\n            %s\n        }" % (fn.name, "\n            ".join(body)))
        except Untranslatable as e:
            missing[fn.name] = str(e)
            out.append("        \"%s\" => return Err(Answer::Untranslatable(%s.into()))," % (fn.name, cstr("Rust: " + str(e))))
    out.append("        _ => return Err(Answer::Untranslatable(\"unknown function\".into())),")
    out.append("    }")
    out.append("    Ok(())")
    out.append("}")
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")
    return count, missing


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out_dir = sys.argv[1]
    os.makedirs(out_dir, exist_ok=True)
    model = capi.load()
    n = write_c(model, os.path.join(out_dir, "c_calls.c"))
    ncpp, mcpp = write_cpp(model, os.path.join(out_dir, "cpp_calls.inc"))
    nrs, mrs = write_rust(model, os.path.join(out_dir, "rust_calls.rs"))
    print("replaygen.py: C %d functions; C++ %d (%d not translated); Rust %d (%d not translated)" % (
        n, ncpp, len(mcpp), nrs, len(mrs)))
    for lang, missing in (("C++", mcpp), ("Rust", mrs)):
        reasons = {}
        for r in missing.values():
            reasons[r] = reasons.get(r, 0) + 1
        for r, c in sorted(reasons.items(), key=lambda x: -x[1])[:12]:
            print("  %s not translated: %d %s" % (lang, c, r))


if __name__ == "__main__":
    main()
