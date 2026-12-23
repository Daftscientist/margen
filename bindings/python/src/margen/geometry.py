"""Where elements are: the geometry members of CSSOM View, in a window that runs `Style` and `Layout`.

    import margen

    window = margen.Window(html="<!doctype html><p style='width: 50%'>Hello</p>", width=800,
                           engines=[margen.Style(), margen.Layout()])
    paragraph = margen.HTMLElement.downcast(window.document.query_selector("p"))
    rect = paragraph.get_bounding_client_rect()
    print(rect.x, rect.width, paragraph.offset_top)

The document is laid out when geometry is asked for, and again after it changed. Without `Layout`, or for a document the
engine cannot lay out yet, these members raise `NotSupportedError`, which says what to add or what is not supported.

Written by hand, over the same C functions the generated modules use (margen/cssom_view.h), until the generator covers
the whole web API for Python; the names are the ones it gives.
"""

from ctypes import byref, c_double, c_int32, c_void_p
from typing import Iterator, Optional

from ._runtime import T_POINTER, T_STATUS, T_STR, T_U32, Function, Handle, check, str_arg
from .dom import Document, Element, EventTarget

__all__ = ["DOMRect", "DOMRectList", "HTMLElement"]


class DOMRect(Handle):
    """The `DOMRect` interface: a rectangle in CSS pixels, from the top left corner of the viewport."""

    __slots__ = ()
    _retain = Function("margen_dom_rect_retain", [T_POINTER], T_POINTER)
    _release = Function("margen_dom_rect_release", [T_POINTER], None)

    def __repr__(self):
        return f"DOMRect(x={self.x:g}, y={self.y:g}, width={self.width:g}, height={self.height:g})"


def _coordinate(name: str) -> property:
    function = Function(f"margen_dom_rect_{name}", [T_POINTER], c_double)
    return property(lambda self: function(self._ptr), doc=f"`attribute unrestricted double {name}`")


for _name in ("x", "y", "width", "height"):
    setattr(DOMRect, _name, _coordinate(_name))


_margen_dom_rect_list_length = Function("margen_dom_rect_list_length", [T_POINTER], T_U32)
_margen_dom_rect_list_item = Function("margen_dom_rect_list_item", [T_POINTER, T_U32, T_POINTER], T_STATUS)


class DOMRectList(Handle):
    """The `DOMRectList` interface: the rectangles of an element's boxes. It is a sequence too: `len(rects)`, `rects[0]`,
    `for rect in rects`."""

    __slots__ = ()
    _retain = Function("margen_dom_rect_list_retain", [T_POINTER], T_POINTER)
    _release = Function("margen_dom_rect_list_release", [T_POINTER], None)

    @property
    def length(self) -> int:
        """`readonly attribute unsigned long length`"""
        return _margen_dom_rect_list_length(self._ptr)

    def item(self, index: int) -> Optional[DOMRect]:
        """`DOMRect? item(unsigned long index)`"""
        result = c_void_p()
        check(_margen_dom_rect_list_item(self._ptr, index, byref(result)))
        return DOMRect._wrap(result.value)

    def __len__(self) -> int:
        return self.length

    def __getitem__(self, index: int) -> DOMRect:
        length = self.length
        if not -length <= index < length:
            raise IndexError("DOMRectList index out of range")
        return self.item(index % length)

    def __iter__(self) -> Iterator[DOMRect]:
        return (self[index] for index in range(self.length))


def _number(interface: str, name: str, idl: str) -> property:
    """A read-only `long` attribute that needs layout."""
    function = Function(f"margen_{interface}_{name}", [T_POINTER, T_POINTER], T_STATUS)

    def get(self) -> int:
        result = c_int32()
        check(function(self._ptr, byref(result)))
        return result.value

    return property(get, doc=f"`{idl}`")


_margen_html_element_downcast = Function("margen_html_element_downcast", [T_POINTER], T_POINTER)
_margen_html_element_offset_parent = Function("margen_html_element_offset_parent", [T_POINTER, T_POINTER], T_STATUS)


class HTMLElement(Element):
    """The `HTMLElement` interface (`margen_html_element`), as far as geometry goes."""

    __slots__ = ()

    @classmethod
    def downcast(cls, other: EventTarget) -> Optional["HTMLElement"]:
        """The same object seen as an `HTMLElement`, or None if it is not one."""
        return cls._downcast(other, _margen_html_element_downcast)

    @property
    def offset_parent(self) -> Optional[Element]:
        """`readonly attribute Element? offsetParent`"""
        result = c_void_p()
        check(_margen_html_element_offset_parent(self._ptr, byref(result)))
        return Element._wrap(result.value)

    offset_top = _number("html_element", "offset_top", "readonly attribute long offsetTop")
    offset_left = _number("html_element", "offset_left", "readonly attribute long offsetLeft")
    offset_width = _number("html_element", "offset_width", "readonly attribute long offsetWidth")
    offset_height = _number("html_element", "offset_height", "readonly attribute long offsetHeight")


_margen_element_get_bounding_client_rect = Function("margen_element_get_bounding_client_rect", [T_POINTER, T_POINTER], T_STATUS)
_margen_element_get_client_rects = Function("margen_element_get_client_rects", [T_POINTER, T_POINTER], T_STATUS)
_margen_document_query_selector = Function("margen_document_query_selector", [T_POINTER, T_STR, T_POINTER], T_STATUS)


def _get_bounding_client_rect(self) -> DOMRect:
    """`DOMRect getBoundingClientRect()`"""
    result = c_void_p()
    check(_margen_element_get_bounding_client_rect(self._ptr, byref(result)))
    return DOMRect._wrap(result.value)


def _get_client_rects(self) -> DOMRectList:
    """`DOMRectList getClientRects()`"""
    result = c_void_p()
    check(_margen_element_get_client_rects(self._ptr, byref(result)))
    return DOMRectList._wrap(result.value)


def _query_selector(self, selectors: str) -> Optional[Element]:
    """`Element? querySelector(DOMString selectors)`"""
    selectors_c = str_arg(selectors)
    result = c_void_p()
    check(_margen_document_query_selector(self._ptr, selectors_c, byref(result)))
    return Element._wrap(result.value)


# The members CSSOM View adds to the generated classes.
Element.get_bounding_client_rect = _get_bounding_client_rect
Element.get_client_rects = _get_client_rects
for _name, _idl in {
    "client_top": "clientTop",
    "client_left": "clientLeft",
    "client_width": "clientWidth",
    "client_height": "clientHeight",
    "scroll_top": "scrollTop",
    "scroll_left": "scrollLeft",
    "scroll_width": "scrollWidth",
    "scroll_height": "scrollHeight",
}.items():
    setattr(Element, _name, _number("element", _name, f"readonly attribute long {_idl}"))
Document.query_selector = _query_selector
del _name, _idl
