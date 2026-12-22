"""The Window: the one object you construct to get a document (docs/BINDINGS.md, "The public API").

    import margen

    window = margen.Window(
        html="<!doctype html><article class=card><h1>Hello</h1></article>",
        base_url="https://example.com/users/",
        width=800, height=600,
        engines=[margen.Style()],
    )
    print(window.inner_width, window.document.node_name)   # 800 #document

A window holds a document made from the content you give it and the settings a browser window has. Nothing is fetched
and no script runs: style sheets, fonts and images named by URL are not loaded, and `<script>` elements stay in the
document as inert elements.
"""

import ctypes
from ctypes import POINTER, byref, c_bool, c_double, c_int32, c_size_t, c_uint32, c_void_p
from typing import Iterable, Optional

from ._runtime import Function, Str, check, release_handle, str_arg
from .dom import Document

__all__ = ["Window", "Engine", "Style", "Layout"]


class Engine:
    """An engine a `Window` runs. Construct the ones you want and pass them in `engines`."""

    __slots__ = ()
    _value = 0

    def __repr__(self):
        return f"{type(self).__name__}()"


class Style(Engine):
    """Computed styles (the cascade, media queries, viewport units), from the cssstyle crate."""

    __slots__ = ()
    _value = 1


class Layout(Engine):
    """Geometry, from the boxlayout crate; needs `Style`. Not part of the library yet: a window refuses it with
    `NotSupportedError`."""

    __slots__ = ()
    _value = 2


class _WindowInitC(ctypes.Structure):
    """`margen_window_init`, laid out as margen/window.h declares it."""

    _fields_ = [
        ("struct_size", c_size_t),
        ("html", Str),
        ("content_type", Str),
        ("base_url", Str),
        ("width", c_uint32),
        ("height", c_uint32),
        ("device_pixel_ratio", c_double),
        ("media_type", Str),
        ("color_scheme", Str),
        ("engines", POINTER(c_int32)),
        ("engine_count", c_size_t),
    ]


_margen_window_init_default = Function("margen_window_init_default", [c_void_p], None)
_margen_window_new = Function("margen_window_new", [c_void_p, c_void_p], c_int32)
_margen_window_release = Function("margen_window_release", [c_void_p], None)
_margen_window_document = Function("margen_window_document", [c_void_p], c_void_p)
_margen_window_inner_width = Function("margen_window_inner_width", [c_void_p], c_uint32)
_margen_window_inner_height = Function("margen_window_inner_height", [c_void_p], c_uint32)
_margen_window_device_pixel_ratio = Function("margen_window_device_pixel_ratio", [c_void_p], c_double)


class Window:
    """`Window`: a document made from `html` (parsed as a browser parses a page; leave it out for an empty document to
    build with the DOM), with the settings of a browser window and the engines in `engines`.

    `content_type` is "text/html" (the default), "application/xhtml+xml" or "application/xml"; `base_url` is the
    document's URL (default about:blank); `media_type` is "screen" or "print"; `color_scheme` is "light" or "dark".
    A setting the library refuses raises the web's error for it (`TypeError`, `RangeError`, `NotSupportedError`).
    """

    __slots__ = ("_ptr", "__weakref__")

    def __init__(
        self,
        html: Optional[str] = None,
        content_type: Optional[str] = None,
        base_url: Optional[str] = None,
        width: int = 1280,
        height: int = 720,
        device_pixel_ratio: float = 1.0,
        media_type: Optional[str] = None,
        color_scheme: Optional[str] = None,
        engines: Iterable[Engine] = (),
    ) -> None:
        self._ptr = None
        engines = list(engines)
        for engine in engines:
            if not isinstance(engine, Engine):
                raise TypeError(f"engines takes margen.Style() and margen.Layout(), not {type(engine).__name__}")
        init = _WindowInitC()
        _margen_window_init_default(byref(init))
        strings = [str_arg(html), str_arg(content_type), str_arg(base_url), str_arg(media_type), str_arg(color_scheme)]
        init.html, init.content_type, init.base_url, init.media_type, init.color_scheme = strings
        init.width = width
        init.height = height
        init.device_pixel_ratio = device_pixel_ratio
        values = (c_int32 * max(len(engines), 1))(*[engine._value for engine in engines])
        init.engines = ctypes.cast(values, POINTER(c_int32))
        init.engine_count = len(engines)
        result = c_void_p()
        check(_margen_window_new(byref(init), byref(result)))
        self._ptr = result.value

    @property
    def document(self) -> Document:
        """`window.document`."""
        return Document._wrap(_margen_window_document(self._ptr))

    @property
    def inner_width(self) -> int:
        """`window.innerWidth`: the viewport's width in CSS pixels."""
        return _margen_window_inner_width(self._ptr)

    @property
    def inner_height(self) -> int:
        """`window.innerHeight`."""
        return _margen_window_inner_height(self._ptr)

    @property
    def device_pixel_ratio(self) -> float:
        """`window.devicePixelRatio`."""
        return _margen_window_device_pixel_ratio(self._ptr)

    def __del__(self):
        pointer = getattr(self, "_ptr", None)
        if pointer:
            self._ptr = None
            release_handle(pointer, _margen_window_release)

    def __repr__(self):
        return f"<Window {self.inner_width}x{self.inner_height} at {self._ptr:#x}>"
