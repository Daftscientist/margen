"""Reads struct layouts from Margen's C headers (crates/*/webapi/margen/*.h), the single source of the C ABI.

The binding spec's dictionary and union layouts come from here, not from a list kept by hand, so a member added to a
header can no longer be missing from a binding (the 16-byte AddEventListenerOptions that the engine writes 32 bytes
into). Only the shapes the generated headers use are understood; anything else raises ValueError instead of guessing.
"""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# The kinds a member can have and what each is on the 64-bit platforms Margen supports (LP64 and LLP64 agree here):
# (size, alignment). `i32` is a C enum, `ptr` any pointer, `str` a margen_str and `str_slice` a margen_str_slice.
KINDS = {"size": (8, 8), "bool": (1, 1), "u32": (4, 4), "i32": (4, 4), "ptr": (8, 8), "str": (16, 8), "str_slice": (16, 8)}

# How each kind is spelled in the languages whose generated code declares the struct itself.
PYTHON_TYPES = {"size": "c_size_t", "bool": "c_bool", "u32": "c_uint32", "i32": "c_int32", "ptr": "c_void_p",
                "str": "Str", "str_slice": "StrSlice"}
CSHARP_TYPES = {"size": "nuint", "bool": "byte", "u32": "uint", "i32": "int", "ptr": "void*", "str": "MargenStr",
                "str_slice": "MargenStrSlice"}


def find_header(name):
    """The path of `margen/<name>` (such as dom.h) in whichever crate exports it."""
    found = sorted(ROOT.glob(f"crates/*/webapi/margen/{name}"))
    if len(found) != 1:
        raise ValueError(f"expected one crates/*/webapi/margen/{name}, found {len(found)}")
    return found[0]


def _enums(text):
    return set(re.findall(r"\}\s*(margen_\w+)\s*;", " ".join(re.findall(r"typedef enum \w+ \{.*?\}\s*\w+\s*;", text, re.S))))


def _kind(ctype, enums):
    ctype = " ".join(ctype.replace("const ", "").split())
    if "*" in ctype:
        return "ptr"
    table = {"size_t": "size", "bool": "bool", "uint32_t": "u32", "margen_str": "str", "margen_str_slice": "str_slice"}
    if ctype in table:
        return table[ctype]
    if ctype in enums or ctype.endswith("_tag"):
        return "i32"
    raise ValueError(f"the C type {ctype!r} has no layout kind; add it to cheader.KINDS")


MEMBER = re.compile(r"^\s*([A-Za-z_][\w \*]*?)\s*(\w+);\s*(?:/\*(.*?)\*/)?\s*$")


def parse_struct(text, c_name):
    """The members of `struct c_name { ... };` in order, as dicts with `c_field`, `kind` and `comment`. A member that is
    an anonymous union has `kind` "union" and `members` (the value of a tagged union)."""
    enums = _enums(text)
    match = re.search(rf"^struct {re.escape(c_name)} \{{\n(.*?)^\}};", text, re.S | re.M)
    if not match:
        raise ValueError(f"struct {c_name} is not defined in the header")
    members, stack = [], None
    for line in match.group(1).splitlines():
        if not line.strip():
            continue
        if re.match(r"^\s*union \{\s*$", line):
            stack = []
            continue
        closing = re.match(r"^\s*\}\s*(\w+);", line)
        if closing and stack is not None:
            members.append({"c_field": closing.group(1), "kind": "union", "members": stack, "comment": ""})
            stack = None
            continue
        found = MEMBER.match(line)
        if not found:
            raise ValueError(f"struct {c_name}: cannot read the member line {line.strip()!r}")
        entry = {"c_field": found.group(2), "kind": _kind(found.group(1), enums), "comment": (found.group(3) or "").strip()}
        (stack if stack is not None else members).append(entry)
    return members
