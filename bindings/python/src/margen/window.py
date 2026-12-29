"""The Window: the one object you construct to get a document (docs/BINDINGS.md, "The public API").

    import margen

    window = margen.Window(
        html="<!doctype html><article class=card><h1>Hello</h1></article>",
        base_url="https://example.com/users/",
        width=800, height=600,
        engines=[margen.Style()],
    )
    print(window.inner_width, window.document.node_name)   # 800 #document

A window holds a document made from the content you give it and the settings a browser window has. No script runs:
`<script>` elements stay in the document as inert elements. Style sheets, fonts and images named by URL are loaded only
when `engines` has a `margen.loader.Load(hook)`, through your hook.
"""

import ctypes
from ctypes import POINTER, byref, c_bool, c_double, c_int32, c_size_t, c_uint32, c_uint64, c_void_p
from typing import Any, Callable, Iterable, Optional

from . import _animations, _runtime
from ._runtime import Library, Str, check, handle_arg, integer, number, optional_str_arg, str_arg, run_async, run_on_document_thread, wrap
from .web import CSSStyleDeclaration, CSSStyleProperties, Document, Element, Event, EventTarget, MediaQueryList

__all__ = ["Window", "Engine", "Style", "Layout", "Animations"]


class Engine:
    """An engine a `Window` runs. Construct the ones you want and pass them in `engines`."""

    __slots__ = ()
    _value = 0

    def _fill(self, init) -> None:
        """Writes what the engine needs into a `margen_window_init`, if anything."""

    def __repr__(self):
        return f"{type(self).__name__}()"


class Style(Engine):
    """Computed styles (the cascade, media queries, viewport units), from the cssstyle crate."""

    __slots__ = ()
    _value = 1


class Layout(Engine):
    """Geometry (`get_bounding_client_rect`, `offset_top`, `client_width`, ...), from the boxlayout crate; needs `Style`.
    A document with content the engine cannot lay out yet makes those members raise `NotSupportedError`."""

    __slots__ = ()
    _value = 2


class Animations(Engine):
    """CSS animations, CSS transitions and the Web Animations API (`animate`, `get_animations`, ...), from the animtimeline
    crate; needs `Style`. They run on the window's clock, which `window.advance(milliseconds)` moves."""

    __slots__ = ()
    _value = 3

def _loader():
    from . import loader   # not at the top: loader.py needs `Engine` from here

    return loader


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
        ("load_hook", c_void_p),
        ("load_cors", c_bool),
        ("load_csp", c_bool),
        ("load_limits", c_uint64 * 7),
    ]


_c = Library({
    "margen_window_init_default": (None, [c_void_p]),
    "margen_window_new": (c_int32, [c_void_p, c_void_p]),
    "margen_window_release": (None, [c_void_p]),
    "margen_window_document": (c_void_p, [c_void_p]),
    "margen_window_inner_width": (c_uint32, [c_void_p]),
    "margen_window_inner_height": (c_uint32, [c_void_p]),
    "margen_window_device_pixel_ratio": (c_double, [c_void_p]),
    "margen_window_has_engine": (c_bool, [c_void_p, c_int32]),
    "margen_window_get_computed_style": (c_int32, [c_void_p, c_void_p, Str, c_void_p]),
    "margen_window_match_media": (c_int32, [c_void_p, Str, c_void_p]),
    "margen_window_resize_to": (c_int32, [c_void_p, c_uint32, c_uint32]),
    "margen_window_advance": (c_int32, [c_void_p, c_double]),
    "margen_window_run_tasks": (c_int32, [c_void_p, c_void_p]),
    "margen_window_poll_loaded": (c_int32, [c_void_p, c_void_p]),
    "margen_window_event_target": (c_void_p, [c_void_p]),
})


class Window:
    """`Window`: a document made from `html` (parsed as a browser parses a page; leave it out for an empty document to
    build with the DOM), with the settings of a browser window and the engines in `engines`.

    `content_type` is "text/html" (the default), "application/xhtml+xml" or "application/xml"; `base_url` is the
    document's URL (default about:blank); `media_type` is "screen" or "print"; `color_scheme` is "light" or "dark".
    A setting the library refuses raises the web's error for it (`TypeError`, `RangeError`, `NotSupportedError`).
    """

    __slots__ = ("_ptr", "_reference", "__weakref__")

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
        self._ptr = self._reference = None
        engines = list(engines)
        for engine in engines:
            if not isinstance(engine, Engine):
                raise TypeError(f"engines takes margen.Style(), margen.Layout(), margen.Animations() and margen.Load(hook), not {type(engine).__name__}")
        init = _WindowInitC()
        _c.margen_window_init_default(byref(init))
        strings = [optional_str_arg(value) for value in (html, content_type, base_url, media_type, color_scheme)]
        init.html, init.content_type, init.base_url, init.media_type, init.color_scheme = strings
        init.width = integer(width)
        init.height = integer(height)
        init.device_pixel_ratio = number(device_pixel_ratio)
        values = (c_int32 * max(len(engines), 1))(*[engine._value for engine in engines])
        init.engines = ctypes.cast(values, POINTER(c_int32))
        init.engine_count = len(engines)
        for engine in engines:
            engine._fill(init)
        result = c_void_p()
        check(_c.margen_window_new(byref(init), byref(result)))
        self._ptr = result.value
        self._reference = _runtime._Reference(result.value, _c.margen_window_release)
        _runtime.note_window(self)
        _animations.attach(self)

    def _live(self):
        if not self._ptr:
            raise ValueError("the window is closed")
        return self._ptr

    @property
    def document(self) -> Document:
        """`window.document`. It stays valid after the window is closed or collected: it is a reference of its own."""
        return wrap(_c.margen_window_document(self._live()), Document)

    @property
    def inner_width(self) -> int:
        """`window.innerWidth`: the viewport's width in CSS pixels."""
        return _c.margen_window_inner_width(self._live())

    @property
    def inner_height(self) -> int:
        """`window.innerHeight`."""
        return _c.margen_window_inner_height(self._live())

    @property
    def device_pixel_ratio(self) -> float:
        """`window.devicePixelRatio`."""
        return _c.margen_window_device_pixel_ratio(self._live())

    def close(self) -> None:
        """Lets go of the window now instead of when it is collected. Documents and elements already taken from it stay
        valid. Closing twice does nothing; using a closed window raises `ValueError`. `with Window(...) as window:`
        closes it at the end of the block."""
        self._ptr = self._reference = None
        _animations.detach(self)

    @property
    def closed(self) -> bool:
        """`window.closed`: whether `close` was called."""
        return self._ptr is None

    def has_engine(self, engine: type) -> bool:
        """Whether the window runs an engine: `window.has_engine(margen.Style)`."""
        return _c.margen_window_has_engine(self._live(), engine._value)

    def get_computed_style(self, element: Element, pseudo_element: Optional[str] = None) -> CSSStyleProperties:
        """`window.getComputedStyle(element, pseudoElement)`: the live computed style of an element of this window, read as
        `style.width` or `style.get_property_value("--name")`. Needs the `Style` engine.

        The style keeps the element's document alive, not the window: read what you need before the window is closed."""
        result = c_void_p()
        check(_c.margen_window_get_computed_style(
            self._live(), handle_arg(element, Element), optional_str_arg(pseudo_element), byref(result)))
        return wrap(result.value, CSSStyleDeclaration)

    def match_media(self, query: str) -> MediaQueryList:
        """`window.matchMedia(query)`: whether the window fits a media query, now and whenever that changes. `matches` of the
        result is measured against this window, and its `change` event comes when the answer changes (`resize_to`). A query
        with a syntax error is no error: as on the web it reads "not all" and matches nothing.

        The window keeps a list that has a `change` listener, also when the program does not. Needs the `Style` engine."""
        result = c_void_p()
        check(_c.margen_window_match_media(self._live(), str_arg(query), byref(result)))
        return wrap(result.value, MediaQueryList)

    def resize_to(self, width: int, height: int) -> None:
        """`window.resizeTo(width, height)`: gives the window another viewport, in CSS pixels. Styles and geometry are those of
        the new size when it returns, and the lists of `match_media` whose answer changed have had their `change` event.
        There is no `resize` event. A width or height of 0 raises `RangeError`."""
        check(_c.margen_window_resize_to(self._live(), integer(width), integer(height)))

    def advance(self, milliseconds: float) -> None:
        """Moves the window's clock forward and runs the animations to that time: `document.timeline.current_time` is the new
        time, computed styles are those of that time, and the events of the animations that started or ended are
        dispatched. Needs the `Animations` engine.

        The clock starts at 0 and only this moves it, so the same calls give the same values. One call is one frame,
        however long: use `advance(1000 / 60)` in a loop to see each frame of a 60 Hz screen. `advance(0)` applies what the
        program did since the last call without moving the time. In a callback it raises `InvalidStateError`, as `run_tasks`
        does."""
        try:
            check(_c.margen_window_advance(self._live(), number(milliseconds)))
        finally:
            _animations.advanced(self)

    def run_tasks(self) -> bool:
        """Runs what waits in the window, as a browser does when a script has ended: the callbacks of mutation observers, and
        the `slotchange`, `toggle` and `select` events. Returns whether anything ran; `while window.run_tasks(): pass` runs
        until nothing waits.

        The web dispatches these a moment after the call that caused them. Here that moment is this call, `advance` and
        `loaded`: no timer and no thread runs them behind the program's back. In a callback it raises `InvalidStateError`,
        because a task never runs in the middle of another call. What still waits when the window is closed is dropped."""
        ran = c_bool()
        try:
            check(_c.margen_window_run_tasks(self._live(), byref(ran)))
        finally:
            _animations.advanced(self)
        return ran.value

    def loaded(self) -> None:
        """Loads the page: returns when every style sheet, font and image it asked for has arrived or failed.
        `document.ready_state` is then "complete" and the window's `load` event has fired. Call it again after a change
        that needs something new. What waits in the window runs too (`run_tasks`); without a `Load` engine that is all
        it does.

        The hook runs on this thread, while the engine is free, so it may use the window. A hook that is a coroutine
        function runs on an event loop made for this call; where a loop is running already, use
        `await window.loaded_async()`. An exception in a hook goes to `sys.unraisablehook`, and that load fails."""
        _loader()._wait(self._poll_loaded)

    async def loaded_async(self) -> None:
        """`loaded`, for asyncio: the event loop keeps running while the page loads, and hooks that are coroutine
        functions run on it. A hook that is a plain function runs on the thread of the other `_async` calls."""
        await _loader()._Waiter(self._poll_loaded).wait_async()

    def _poll_loaded(self) -> bool:
        result = c_bool()
        check(_c.margen_window_poll_loaded(self._live(), byref(result)))
        return result.value

    def _event_target(self) -> EventTarget:
        return wrap(_c.margen_window_event_target(self._live()), EventTarget)

    def add_event_listener(self, type: str, listener: Any, options: Any = None) -> None:
        """`window.addEventListener(type, listener, options)`. The page's `load` event fires here, and events that bubble
        past the document arrive here."""
        self._event_target().add_event_listener(type, listener, options)

    def remove_event_listener(self, type: str, listener: Any, options: Any = None) -> None:
        """`window.removeEventListener(type, listener, options)`."""
        self._event_target().remove_event_listener(type, listener, options)

    def dispatch_event(self, event: Event) -> bool:
        """`window.dispatchEvent(event)`. False if a listener cancelled the event."""
        return self._event_target().dispatch_event(event)

    def __reduce_ex__(self, protocol):
        raise TypeError("Window wraps an object of the engine and cannot be copied or pickled")

    def __enter__(self) -> "Window":
        self._live()
        return self

    def __exit__(self, exc_type, exc, traceback) -> None:
        self.close()

    def batch(self, function: Callable[[Document], Any]) -> Any:
        """Runs `function(window.document)` on the document thread and returns its result. The calls it makes are direct,
        so a thousand of them cost what one does from another thread (docs/BINDINGS.md, section 18). From an `async`
        function use `await window.batch_async(function)`."""
        return run_on_document_thread(lambda: function(self.document))

    async def batch_async(self, function: Callable[[Document], Any]) -> Any:
        """`batch`, for asyncio: the event loop keeps running while the document thread works. It takes its turn with the
        other `_async` calls, so it runs after those started before it."""
        return await run_async(self.batch, function)

    def __repr__(self):
        if not self._ptr:
            return "<Window closed>"
        return f"<Window {self.inner_width}x{self.inner_height} at {self._ptr:#x}>"
