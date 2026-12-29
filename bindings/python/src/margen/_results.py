"""The dictionaries that a member returns (`effect.get_timing()`), as plain dicts, and two helpers for arguments.

In C a returned dictionary is a struct that owns the strings and lists in it until its `_clear` function is called
(docs/BINDINGS.md, section 5): everything is copied out of it first. The structs are in the generated `_web_abi.py`, and
the conversions in `web.py`.
"""

import ctypes
from ctypes import POINTER, byref
from typing import Callable, Dict, Optional

from ._runtime import Array, Dictionary, Library, OwnedString, Slice, UnionType, _slice


def copy_nullable_string(value: OwnedString) -> Optional[str]:
    """The text of a string that something else owns; a null string is None."""
    return ctypes.string_at(value.data, value.len).decode("utf-8", "replace") if value.data else None


def copy_string(value: OwnedString) -> str:
    return copy_nullable_string(value) or ""


def copy_numbers(array: Array) -> list:
    """The numbers in a list that something else owns."""
    return ctypes.cast(array.items, POINTER(ctypes.c_double))[: array.len] if array.len else []


def copy_union(union: UnionType, value):
    """The Python value of a union inside a returned dictionary, which stays the owner of a string in it."""
    if value.tag < 0:
        return None
    kind, field, _, _, _ = union.members[value.tag]
    if kind not in ("bool", "number", "string"):
        raise TypeError(f"{union.name} is not expected in a dictionary")
    held = getattr(value.value, field)
    return copy_string(held) if kind == "string" else held


class ResultDictionary:
    """One dictionary. `fields` maps each key to `(C field, conversion or None, may be left out)`."""

    def __init__(self, library: Library, clear: str, fields: Dict[str, tuple]):
        self.fields = fields
        self._library = library
        self._clear = clear
        self._struct = None

    def copy(self, struct) -> dict:
        """The dictionary in a struct, which stays as it is."""
        result = {}
        for key, (c_name, convert, optional) in self.fields.items():
            value = getattr(struct, c_name)
            if optional:
                if not value.has_value:
                    continue
                value = value.value
            result[key] = value if convert is None else convert(value)
        return result

    def take(self, struct) -> dict:
        """The same, and then the struct is given back to the library."""
        try:
            return self.copy(struct)
        finally:
            getattr(self._library, self._clear)(byref(struct))

    def copy_list(self, array: Array) -> list:
        """The dictionaries in a list that something else owns."""
        if self._struct is None:
            from . import _web_abi

            self._struct = _web_abi.STRUCTS[self._clear[: -len("_clear")]]
        items = ctypes.cast(array.items, POINTER(self._struct))
        return [self.copy(items[i]) for i in range(array.len)]

    def take_list(self, array: Array, free: Callable) -> list:
        """The dictionaries in an owned list, which `free` gives back."""
        try:
            return self.copy_list(array)
        finally:
            free(array)


def dictionary_slice_arg(dictionary: Dictionary, values) -> Slice:
    """A slice of a dictionary, one struct after the other."""
    structs = [dictionary.make(value) for value in values]
    return _slice((dictionary.struct * len(structs))(*structs), structs)


def value_or_members(value, members: dict):
    """An argument that is a number or a dictionary, whose members can be keyword arguments: `animate(keyframes, 300)` and
    `animate(keyframes, duration=300)`."""
    if not members:
        return value
    if value is not None:
        raise TypeError("give the options as one argument or as keyword arguments, not both")
    return members
