# SPDX-License-Identifier: LGPL-2.1-or-later
"""Loading: the `Load` engine for `Window(engines=[Style(), Load(hook)])`, and what can be put around a hook.

    import urllib.request
    from margen import Window
    from margen.cssstyle import Style
    from margen.loader import Load, Response

    def hook(request):
        with urllib.request.urlopen(request.url) as answer:
            return Response(answer.status, dict(answer.headers), answer.read())

    window = Window(html=page, base_url="https://example.com/", engines=[Style(), Load(hook)])
    window.loaded()

The engine has no network, file or cookie code: it asks `hook` for each style sheet, font and image the page needs, and
applies the answers as a browser does. `Controls` puts rules, limits, a cache, a recording and a log around a hook, and a
`Recording` answers later runs with the same bytes and no network.
"""

import asyncio
import ctypes
import inspect
import sys
import threading
import time
from ctypes import POINTER, c_bool, c_char_p, c_int32, c_size_t, c_uint8, c_uint16, c_uint32, c_uint64, c_void_p
from typing import Any, Awaitable, Callable, Dict, Iterable, List, Mapping, NamedTuple, Optional, Tuple, Union

from . import _runtime
from ._runtime import Library, Str, check, integer, number, optional_str_arg, str_arg

__all__ = ["Load", "Request", "Response", "LoadError", "Limits", "Hook", "Controls", "Rule", "Cache", "Recording", "LogEntry", "fetch"]

_ABSENT = c_size_t(-1).value
_NO_LIMIT = c_uint64(-1).value

#: The names of `margen_load_kind`, `margen_load_mode` and `margen_load_error_kind`, by number.
_KINDS = ("style", "font", "image", "object", "svg", "other")
_MODES = ("no-cors", "cors", "same-origin")
_ERRORS = ("network", "refused", "timeout", "limit-exceeded", "not-found", "cancelled")

_LOAD = ctypes.CFUNCTYPE(None, c_void_p, c_void_p, c_void_p)
_TEXT = (c_size_t, [c_void_p, c_void_p, c_size_t])
_TEXT_AT = (c_size_t, [c_void_p, c_size_t, c_void_p, c_size_t])
_TEXT_NAMED = (c_size_t, [c_void_p, Str, c_void_p, c_size_t])

_c = Library({
    "margen_load_request_new": (c_void_p, [Str, c_int32]),
    "margen_load_request_free": (None, [c_void_p]),
    "margen_load_request_set_mode": (None, [c_void_p, c_int32]),
    "margen_load_request_set_header": (None, [c_void_p, Str, Str]),
    "margen_load_request_set_origin": (None, [c_void_p, Str]),
    "margen_load_request_set_redirects": (None, [c_void_p, c_uint32]),
    "margen_load_request_url": _TEXT,
    "margen_load_request_method": _TEXT,
    "margen_load_request_kind": (c_int32, [c_void_p]),
    "margen_load_request_mode": (c_int32, [c_void_p]),
    "margen_load_request_origin": _TEXT,
    "margen_load_request_redirects": (c_uint32, [c_void_p]),
    "margen_load_request_header_count": (c_size_t, [c_void_p]),
    "margen_load_request_header_name": _TEXT_AT,
    "margen_load_request_header_value": _TEXT_AT,
    "margen_load_response_new": (c_void_p, [c_uint16]),
    "margen_load_response_set_header": (None, [c_void_p, Str, Str]),
    "margen_load_response_set_body": (None, [c_void_p, c_char_p, c_size_t]),
    "margen_load_response_set_url": (None, [c_void_p, Str]),
    "margen_load_response_status": (c_uint16, [c_void_p]),
    "margen_load_response_body": _TEXT,
    "margen_load_response_url": _TEXT,
    "margen_load_response_header_count": (c_size_t, [c_void_p]),
    "margen_load_response_header_name": _TEXT_AT,
    "margen_load_response_header_value": _TEXT_AT,
    "margen_load_hook_new": (c_void_p, [_LOAD, c_void_p, c_void_p]),
    "margen_load_hook_release": (None, [c_void_p]),
    "margen_load_reply_send": (None, [c_void_p, c_void_p]),
    "margen_load_reply_fail": (None, [c_void_p, c_int32, Str]),
    "margen_load_reply_drop": (None, [c_void_p]),
    "margen_load_fetch": (c_void_p, [c_void_p, c_void_p]),
    "margen_load_outcome_free": (None, [c_void_p]),
    "margen_load_outcome_ok": (c_bool, [c_void_p]),
    "margen_load_outcome_response": (c_void_p, [c_void_p]),
    "margen_load_outcome_error_kind": (c_int32, [c_void_p]),
    "margen_load_outcome_error_message": _TEXT,
    "margen_load_controls_new": (c_void_p, [c_void_p]),
    "margen_load_controls_release": (None, [c_void_p]),
    "margen_load_controls_allow": (c_int32, [c_void_p, Str, Str, Str, c_int32]),
    "margen_load_controls_deny": (c_int32, [c_void_p, Str, Str, Str, c_int32]),
    "margen_load_controls_allow_private_addresses": (c_int32, [c_void_p, c_bool]),
    "margen_load_controls_limit": (c_int32, [c_void_p, c_int32, c_uint64]),
    "margen_load_controls_cache": (c_int32, [c_void_p, c_void_p]),
    "margen_load_controls_record": (c_int32, [c_void_p, c_void_p]),
    "margen_load_controls_header": (c_int32, [c_void_p, Str, Str]),
    "margen_load_controls_hook": (c_void_p, [c_void_p]),
    "margen_load_controls_log_count": (c_size_t, [c_void_p]),
    "margen_load_controls_log_url": _TEXT_AT,
    "margen_load_controls_log_kind": (c_int32, [c_void_p, c_size_t]),
    "margen_load_controls_log_loaded": (c_bool, [c_void_p, c_size_t]),
    "margen_load_controls_log_status": (c_uint16, [c_void_p, c_size_t]),
    "margen_load_controls_log_bytes": (c_uint64, [c_void_p, c_size_t]),
    "margen_load_controls_log_from_cache": (c_bool, [c_void_p, c_size_t]),
    "margen_load_controls_log_error_kind": (c_int32, [c_void_p, c_size_t]),
    "margen_load_controls_log_message": _TEXT_AT,
    "margen_load_cache_new": (c_void_p, [c_uint64]),
    "margen_load_cache_release": (None, [c_void_p]),
    "margen_load_cache_count": (c_size_t, [c_void_p]),
    "margen_load_cache_clear": (None, [c_void_p]),
    "margen_load_recording_new": (c_void_p, []),
    "margen_load_recording_release": (None, [c_void_p]),
    "margen_load_recording_count": (c_size_t, [c_void_p]),
    "margen_load_recording_save": _TEXT,
    "margen_load_recording_load": (c_int32, [c_char_p, c_size_t, c_void_p]),
    "margen_load_recording_replay": (c_void_p, [c_void_p]),
})


# ---------------------------------------------------------------------------------------------------------------------
# Requests, responses and errors
# ---------------------------------------------------------------------------------------------------------------------

def _bytes(copy, *arguments) -> Optional[bytes]:
    """What one of the library's copy functions gives: asks for the length, then copies. None if there is nothing."""
    length = copy(*arguments, None, 0)
    if length == _ABSENT:
        return None
    buffer = (c_uint8 * max(length, 1))()
    copy(*arguments, buffer, length)
    return ctypes.string_at(buffer, length)


def _text(copy, *arguments) -> Optional[str]:
    data = _bytes(copy, *arguments)
    return None if data is None else data.decode("utf-8", "replace")


def _number_of(names: Tuple[str, ...], value: str, what: str) -> int:
    try:
        return names.index(value)
    except ValueError:
        raise ValueError(f"{value!r} is not a {what}: use one of {', '.join(map(repr, names))}") from None


class _Headers(Dict[str, str]):
    """Header names and values. Names are kept in lower case, and `headers["Content-Type"]` finds `content-type`."""

    def __init__(self, items: Iterable[Tuple[str, str]] = ()):
        super().__init__((name.lower(), value) for name, value in items)

    def __getitem__(self, name: str) -> str:
        return super().__getitem__(name.lower())

    def __contains__(self, name: object) -> bool:
        return isinstance(name, str) and super().__contains__(name.lower())

    def get(self, name, default=None):   # type: ignore[override]
        return super().get(name.lower(), default)


class Request:
    """What the page asks for. A hook gets one; make one yourself only for `fetch`.

    `url` is absolute. `kind` says what it is for: "style", "font", "image", "object", "svg" or "other". `mode` is
    the Fetch mode: "no-cors", "cors" or "same-origin". `origin` is the page's origin (None if it is not known),
    `headers` what the engine would send, and `redirects` how many redirects led here.
    """

    __slots__ = ("url", "kind", "mode", "method", "origin", "headers", "redirects")

    def __init__(self, url: str, kind: str = "other", *, mode: str = "no-cors", origin: Optional[str] = None,
                 headers: Optional[Mapping[str, str]] = None) -> None:
        _number_of(_KINDS, kind, "request kind")
        _number_of(_MODES, mode, "request mode")
        self.url = url
        self.kind = kind
        self.mode = mode
        self.method = "GET"
        self.origin = origin
        self.headers = _Headers((headers or {}).items())
        self.redirects = 0

    @classmethod
    def _read(cls, pointer: int) -> "Request":
        request = cls.__new__(cls)
        request.url = _text(_c.margen_load_request_url, pointer) or ""
        request.kind = _KINDS[_c.margen_load_request_kind(pointer)]
        request.mode = _MODES[_c.margen_load_request_mode(pointer)]
        request.method = _text(_c.margen_load_request_method, pointer) or "GET"
        request.origin = _text(_c.margen_load_request_origin, pointer)
        request.headers = _Headers(
            (_text(_c.margen_load_request_header_name, pointer, i) or "", _text(_c.margen_load_request_header_value, pointer, i) or "")
            for i in range(_c.margen_load_request_header_count(pointer)))
        request.redirects = _c.margen_load_request_redirects(pointer)
        return request

    def _make(self) -> int:
        """The library's request, which the caller frees."""
        pointer = _c.margen_load_request_new(str_arg(self.url), _KINDS.index(self.kind))
        _c.margen_load_request_set_mode(pointer, _MODES.index(self.mode))
        if self.origin is not None:
            _c.margen_load_request_set_origin(pointer, str_arg(self.origin))
        for name, value in self.headers.items():
            _c.margen_load_request_set_header(pointer, str_arg(name), str_arg(value))
        return pointer

    def __repr__(self):
        return f"<Request {self.kind} {self.url}>"


class Response:
    """The answer to a request: `status`, `headers` (a mapping, or pairs) and `body` (bytes, or text sent as UTF-8).

    The engine follows a redirect itself: answer with the 3xx status and the `location` header, and it asks again. A hook
    that followed redirects on its own gives the last address as `url`."""

    __slots__ = ("status", "headers", "body", "url")

    def __init__(self, status: int = 200, headers: Union[Mapping[str, str], Iterable[Tuple[str, str]], None] = None,
                 body: Union[bytes, bytearray, memoryview, str] = b"", *, url: Optional[str] = None) -> None:
        self.status = integer(status)
        if not 100 <= self.status <= 599:
            raise ValueError(f"{status} is not an HTTP status")
        pairs = headers.items() if isinstance(headers, Mapping) else headers or ()
        self.headers = _Headers(pairs)
        if isinstance(body, str):
            body = body.encode()
        elif not isinstance(body, (bytes, bytearray, memoryview)):
            raise TypeError(f"body takes bytes or str, not {type(body).__name__}")
        self.body = bytes(body)
        self.url = url

    @property
    def text(self) -> str:
        """`body` read as UTF-8."""
        return self.body.decode("utf-8", "replace")

    @classmethod
    def _read(cls, pointer: int) -> "Response":
        headers = [
            (_text(_c.margen_load_response_header_name, pointer, i) or "", _text(_c.margen_load_response_header_value, pointer, i) or "")
            for i in range(_c.margen_load_response_header_count(pointer))]
        response = cls.__new__(cls)
        response.status = _c.margen_load_response_status(pointer)
        response.headers = _Headers(headers)
        response.body = _bytes(_c.margen_load_response_body, pointer) or b""
        response.url = _text(_c.margen_load_response_url, pointer) or None
        return response

    def _make(self) -> int:
        """The library's response, which `margen_load_reply_send` takes."""
        # Everything that can raise comes before the response is made, so that none is left behind.
        headers = [(str_arg(name), str_arg(value)) for name, value in self.headers.items()]
        url = None if self.url is None else str_arg(self.url)
        pointer = _c.margen_load_response_new(self.status)
        for name, value in headers:
            _c.margen_load_response_set_header(pointer, name, value)
        _c.margen_load_response_set_body(pointer, self.body, len(self.body))
        if url is not None:
            _c.margen_load_response_set_url(pointer, url)
        return pointer

    def __repr__(self):
        return f"<Response {self.status}, {len(self.body)} bytes>"


class LoadError(Exception):
    """Why a request got no response. Raise it from a hook to end a load on purpose; `fetch` raises it too.

    `kind` is "network" (the default), "refused", "timeout", "limit-exceeded", "not-found" or "cancelled"."""

    def __init__(self, message: str = "", kind: str = "network") -> None:
        super().__init__(message)
        _number_of(_ERRORS, kind, "kind of load error")
        self.message = message
        self.kind = kind


# ---------------------------------------------------------------------------------------------------------------------
# Hooks
# ---------------------------------------------------------------------------------------------------------------------

#: A hook: a function that takes a `Request` and returns a `Response`, or a coroutine function that does.
HookFunction = Callable[[Request], Union[Response, Awaitable[Response]]]

#: The `_Waiter` this thread is loading for, if any: it runs the coroutines that hooks return.
_waiting = threading.local()


class _Reply:
    """The answering end of one request. The first answer counts; one that is never answered ends the load as cancelled."""

    __slots__ = ("_pointer",)

    def __init__(self, pointer: int):
        self._pointer = pointer

    def _take(self) -> Optional[int]:
        pointer, self._pointer = self._pointer, None
        return pointer

    def answer(self, value: Any) -> None:
        if not isinstance(value, Response):
            raise TypeError(f"the load hook must return a margen.loader.Response, not {type(value).__name__}")
        response = value._make()
        pointer = self._take()
        if pointer:
            _c.margen_load_reply_send(pointer, response)

    def fail(self, error: BaseException) -> None:
        kind = error.kind if isinstance(error, LoadError) else "network"
        message = str(error) or type(error).__name__
        pointer = self._take()
        if pointer:
            _c.margen_load_reply_fail(pointer, _ERRORS.index(kind), str_arg(message))

    def __del__(self):
        pointer = self._take()
        if pointer and _c is not None:
            _c.margen_load_reply_drop(pointer)


def _report(error: BaseException, function: Any) -> None:
    """Tells the program about an exception in a hook, as for any callback: through `sys.unraisablehook`. A `LoadError` is
    an answer, not a mistake, and is only given to the page."""
    if not isinstance(error, LoadError):
        sys.unraisablehook(_Unraisable(type(error), error, error.__traceback__, "Exception ignored in the load hook", function))


class _Unraisable(NamedTuple):
    """The argument of `sys.unraisablehook`."""

    exc_type: type
    exc_value: BaseException
    exc_traceback: Any
    err_msg: str
    object: Any


async def _answer_later(function: Any, awaitable: Awaitable[Response], reply: _Reply) -> None:
    try:
        reply.answer(await awaitable)
    except asyncio.CancelledError as error:
        reply.fail(LoadError(str(error) or "the page stopped waiting for it", "cancelled"))
        raise
    except Exception as error:   # noqa: BLE001 - reported, and the load fails
        reply.fail(error)
        _report(error, function)


def _call_hook(user_data: int, request: int, reply_pointer: int) -> None:
    """Runs a Python hook for the library. Nothing it raises reaches the engine."""
    reply = _Reply(reply_pointer)
    entry = _runtime._callbacks.get(user_data)
    if entry is None:
        return
    function = entry[0]
    value = None
    try:
        value = function(Request._read(request))
        if inspect.isawaitable(value):
            waiter = getattr(_waiting, "waiter", None)
            if waiter is not None:
                waiter.start(_answer_later(function, value, reply))
            else:
                _run_now(_answer_later(function, value, reply))
        else:
            reply.answer(value)
    except Exception as error:   # noqa: BLE001 - reported, and the load fails
        if inspect.iscoroutine(value):
            value.close()   # it never ran: nothing could run it here
        reply.fail(error)
        _report(error, function)


def _run_now(coroutine) -> None:
    """Runs a coroutine to its end for a load that no window waits for (`fetch`)."""
    try:
        asyncio.get_running_loop()
    except RuntimeError:
        asyncio.run(coroutine)
        return
    coroutine.close()
    raise RuntimeError("this hook is a coroutine function and an event loop is running on this thread: call fetch from another thread")


_load_function = _LOAD(_call_hook)


class Hook:
    """A load hook as an object: what `Controls.hook` and `Recording.replay` return, to pass to `Load`, `Controls` or
    `fetch`. Those take a plain function too, so there is rarely a reason to make one."""

    __slots__ = ("_ptr",)

    def __init__(self, function: HookFunction) -> None:
        self._ptr = None
        if not callable(function):
            raise TypeError(f"a load hook is a function that takes a Request and returns a Response, not {type(function).__name__}")
        self._ptr = _c.margen_load_hook_new(_load_function, _runtime.register_callback(function), ctypes.cast(_runtime.free_user_data, c_void_p))

    @classmethod
    def _adopt(cls, pointer: int) -> "Hook":
        hook = cls.__new__(cls)
        hook._ptr = pointer
        return hook

    def __del__(self):
        if self._ptr and _c is not None:
            _c.margen_load_hook_release(self._ptr)


def _as_hook(value: Union[HookFunction, Hook, "Controls"]) -> Hook:
    if isinstance(value, Hook):
        return value
    if isinstance(value, Controls):
        return value.hook()
    return Hook(value)


def fetch(hook: Union[HookFunction, Hook, "Controls"], request: Request) -> Response:
    """Loads one request through a hook and waits for the answer: to try a hook, or a set of `Controls`, without a window.
    Raises `LoadError` when there is no response."""
    held = _as_hook(hook)
    pointer = request._make()
    try:
        outcome = _c.margen_load_fetch(held._ptr, pointer)
    finally:
        _c.margen_load_request_free(pointer)
    try:
        if _c.margen_load_outcome_ok(outcome):
            return Response._read(_c.margen_load_outcome_response(outcome))
        raise LoadError(_text(_c.margen_load_outcome_error_message, outcome) or "", _ERRORS[_c.margen_load_outcome_error_kind(outcome)])
    finally:
        _c.margen_load_outcome_free(outcome)


# ---------------------------------------------------------------------------------------------------------------------
# Rules, limits, caches and recordings
# ---------------------------------------------------------------------------------------------------------------------

_DEFAULT: Any = _runtime.MISSING


class Limits:
    """What may be loaded. Leave a limit out for the default of whatever takes the limits; None turns it off.

    `response_bytes` is for one response and `total_bytes` for all of them; `requests` counts every request, a redirect
    being one more; `redirects` is in a row for one load; `concurrent` is how many the hook works on at once;
    `request_timeout` (from asking the hook to its answer) and `page_timeout` (from the first request on) are in seconds.
    """

    #: In the order of `margen_load_limit`.
    _NAMES = ("response_bytes", "total_bytes", "requests", "redirects", "concurrent", "request_timeout", "page_timeout")
    __slots__ = _NAMES

    def __init__(self, *, response_bytes: Optional[int] = _DEFAULT, total_bytes: Optional[int] = _DEFAULT,
                 requests: Optional[int] = _DEFAULT, redirects: Optional[int] = _DEFAULT, concurrent: Optional[int] = _DEFAULT,
                 request_timeout: Optional[float] = _DEFAULT, page_timeout: Optional[float] = _DEFAULT) -> None:
        values = (response_bytes, total_bytes, requests, redirects, concurrent, request_timeout, page_timeout)
        for name, value in zip(self._NAMES, values):
            if value is not _DEFAULT and value is not None and not number(value) >= 0:
                raise ValueError(f"{name} must be zero or more, or None for no limit")
            setattr(self, name, value)

    def _changed(self) -> List[Tuple[int, int]]:
        """The limits that were given: (`margen_load_limit`, value) with times in milliseconds."""
        changed = []
        for position, name in enumerate(self._NAMES):
            value = getattr(self, name)
            if value is _DEFAULT:
                continue
            if value is None or value == float("inf"):
                changed.append((position, _NO_LIMIT))
            elif name.endswith("timeout"):
                changed.append((position, round(number(value) * 1000)))
            else:
                changed.append((position, integer(value)))
        return changed

    def __repr__(self):
        given = ", ".join(f"{name}={getattr(self, name)!r}" for name in self._NAMES if getattr(self, name) is not _DEFAULT)
        return f"Limits({given})"


class Rule:
    """Which requests a rule is about: every part that is given must match. `host` and `url` may hold `*`:
    `Rule(host="*.example.com", kind="font")`."""

    __slots__ = ("scheme", "host", "url", "kind")

    def __init__(self, *, scheme: Optional[str] = None, host: Optional[str] = None, url: Optional[str] = None, kind: Optional[str] = None) -> None:
        if kind is not None:
            _number_of(_KINDS, kind, "request kind")
        self.scheme = scheme
        self.host = host
        self.url = url
        self.kind = kind

    def _arguments(self) -> tuple:
        return (optional_str_arg(self.scheme), optional_str_arg(self.host), optional_str_arg(self.url),
                -1 if self.kind is None else _KINDS.index(self.kind))

    def __repr__(self):
        given = ", ".join(f"{name}={getattr(self, name)!r}" for name in self.__slots__ if getattr(self, name) is not None)
        return f"Rule({given})"


class Cache:
    """Responses kept in memory, to share between windows: give it to the `Controls` of each. `max_bytes` bounds what it
    holds (0, the default, is no bound)."""

    __slots__ = ("_ptr",)

    def __init__(self, max_bytes: int = 0) -> None:
        self._ptr = None
        self._ptr = _c.margen_load_cache_new(integer(max_bytes))

    def __len__(self) -> int:
        """How many responses it holds."""
        return _c.margen_load_cache_count(self._ptr)

    def clear(self) -> None:
        """Forgets every response."""
        _c.margen_load_cache_clear(self._ptr)

    def __del__(self):
        if self._ptr and _c is not None:
            _c.margen_load_cache_release(self._ptr)


class Recording:
    """Every answer of a run, to give again. Pass one to `Controls(record=...)` while loading, `save` it, and later load
    the same page with `Load(Recording.load(data).replay())`: no network, and the same layout each time."""

    __slots__ = ("_ptr",)

    def __init__(self) -> None:
        self._ptr = None
        self._ptr = _c.margen_load_recording_new()

    @classmethod
    def load(cls, data: bytes) -> "Recording":
        """Reads what `save` returned. Raises an error for bytes that are not a recording."""
        result = c_void_p()
        data = bytes(data)
        check(_c.margen_load_recording_load(data, len(data), ctypes.byref(result)))
        recording = cls.__new__(cls)
        recording._ptr = result.value
        return recording

    def save(self) -> bytes:
        """The recording as bytes, to keep in a file."""
        return _bytes(_c.margen_load_recording_save, self._ptr) or b""

    def replay(self) -> Hook:
        """A hook that answers from the recording alone. A request that is not in it fails as "not-found"."""
        return Hook._adopt(_c.margen_load_recording_replay(self._ptr))

    def __len__(self) -> int:
        """How many answers it holds."""
        return _c.margen_load_recording_count(self._ptr)

    def __del__(self):
        if self._ptr and _c is not None:
            _c.margen_load_recording_release(self._ptr)


class LogEntry(NamedTuple):
    """One request of a `Controls.log`: what was asked for, and how it ended."""

    url: str
    kind: str
    #: Whether a response came. `status` and `bytes` are about it.
    loaded: bool
    status: int
    bytes: int
    from_cache: bool
    #: Without a response: the kind of a `LoadError`, and why. None for a request that loaded.
    error_kind: Optional[str]
    message: str


class Controls:
    """Rules, limits, a cache, a recording and a log around a hook: `Load(Controls(hook, deny=[Rule(host="*.ads.example")]))`.

    `allow` and `deny` are lists of `Rule`: a request that a deny rule matches is refused, and when there are allow rules
    one of them must match. Private and local addresses are refused unless `allow_private_addresses` is true. `headers`
    are added to every request the hook sees. The settings are fixed once the controls are used."""

    __slots__ = ("_ptr", "_hook")

    def __init__(self, hook: Union[HookFunction, Hook], *, allow: Iterable[Rule] = (), deny: Iterable[Rule] = (),
                 allow_private_addresses: bool = False, limits: Optional[Limits] = None, cache: Optional[Cache] = None,
                 record: Optional[Recording] = None, headers: Optional[Mapping[str, str]] = None) -> None:
        self._ptr = self._hook = None
        inner = _as_hook(hook)
        self._ptr = _c.margen_load_controls_new(inner._ptr)
        for rule in allow:
            check(_c.margen_load_controls_allow(self._ptr, *rule._arguments()))
        for rule in deny:
            check(_c.margen_load_controls_deny(self._ptr, *rule._arguments()))
        check(_c.margen_load_controls_allow_private_addresses(self._ptr, bool(allow_private_addresses)))
        for limit, value in limits._changed() if limits else ():
            check(_c.margen_load_controls_limit(self._ptr, limit, value))
        if cache is not None:
            check(_c.margen_load_controls_cache(self._ptr, cache._ptr))
        if record is not None:
            check(_c.margen_load_controls_record(self._ptr, record._ptr))
        for name, value in (headers or {}).items():
            check(_c.margen_load_controls_header(self._ptr, str_arg(name), str_arg(value)))

    def hook(self) -> Hook:
        """The controls as a hook, for something other than `Load`, `fetch` or another `Controls`, which take them as they
        are."""
        if self._hook is None:
            self._hook = Hook._adopt(_c.margen_load_controls_hook(self._ptr))
        return self._hook

    @property
    def log(self) -> List[LogEntry]:
        """Every request so far, refused ones too, in the order they ended."""
        entries = []
        for i in range(_c.margen_load_controls_log_count(self._ptr)):
            loaded = _c.margen_load_controls_log_loaded(self._ptr, i)
            entries.append(LogEntry(
                _text(_c.margen_load_controls_log_url, self._ptr, i) or "",
                _KINDS[_c.margen_load_controls_log_kind(self._ptr, i)],
                loaded,
                _c.margen_load_controls_log_status(self._ptr, i),
                _c.margen_load_controls_log_bytes(self._ptr, i),
                _c.margen_load_controls_log_from_cache(self._ptr, i),
                None if loaded else _ERRORS[_c.margen_load_controls_log_error_kind(self._ptr, i)],
                _text(_c.margen_load_controls_log_message, self._ptr, i) or "",
            ))
        return entries

    def __del__(self):
        if self._ptr and _c is not None:
            _c.margen_load_controls_release(self._ptr)


# ---------------------------------------------------------------------------------------------------------------------
# The engine
# ---------------------------------------------------------------------------------------------------------------------

from .window import Engine   # noqa: E402 - window.py needs nothing from here, and `Load` needs its base class


class Load(Engine):
    """What the page refers to by URL: its style sheets, `@import`, fonts and images, from the loader crate.

    `hook` takes a `Request` and returns a `Response`; it may be a coroutine function. A `Controls`, or the hook of a
    `Recording`, does as well. Call `window.loaded()` (or `await window.loaded_async()`) to load. `cors` checks
    cross-origin fonts and CORS requests as a browser does, and `csp` applies the document's Content-Security-Policy;
    both are on by default. Without `limits` a page may use 32 MiB for one response and 256 MiB for all, 2000 requests, 20
    redirects in a row, 30 seconds for one request and 120 for the page."""

    __slots__ = ("_hook", "_cors", "_csp", "_limits")
    _value = 3

    def __init__(self, hook: Union[HookFunction, Hook, Controls], cors: bool = True, csp: bool = True, limits: Optional[Limits] = None) -> None:
        self._hook = _as_hook(hook)
        self._cors = bool(cors)
        self._csp = bool(csp)
        self._limits = limits

    def _fill(self, init) -> None:
        """Writes the engine's part of a `margen_window_init`."""
        init.load_hook = self._hook._ptr
        init.load_cors = self._cors
        init.load_csp = self._csp
        for limit, value in self._limits._changed() if self._limits else ():
            init.load_limits[limit] = value

    def __repr__(self):
        return "Load(...)"


class _Waiter:
    """Waits for a page: asks the engine what it still needs, and runs the coroutines its hooks return on an event loop.

    The engine calls a hook only inside `poll`, on the thread that calls it, and never while it waits for that thread."""

    #: How long to wait for an answer before asking again. The engine's time limits are checked when it is asked.
    _PATIENCE = 0.05

    def __init__(self, poll: Callable[[], bool], loop: Optional[asyncio.AbstractEventLoop] = None):
        self._poll = poll
        self._loop = loop
        self._tasks: set = set()
        self._stopped = False

    def poll(self) -> bool:
        """One step on this thread: hooks run, answers are applied. Whether the page has everything."""
        outer = getattr(_waiting, "waiter", None)
        _waiting.waiter = self
        try:
            return self._poll()
        finally:
            _waiting.waiter = outer

    def start(self, coroutine) -> None:
        """Called by a hook that returned a coroutine, from whichever thread it ran on."""
        if self._stopped:   # `loaded_async` was cancelled while a step still ran: the reply goes, and the load ends
            coroutine.close()
            return
        self._loop = self._loop or asyncio.new_event_loop()
        self._loop.call_soon_threadsafe(self._create, coroutine)

    def _create(self, coroutine) -> None:
        # An answer can make the engine start another request at once, on this thread: the hook then finds this waiter.
        async def run():
            outer = getattr(_waiting, "waiter", None)
            _waiting.waiter = self
            try:
                await coroutine
            finally:
                _waiting.waiter = outer

        task = self._loop.create_task(run())
        self._tasks.add(task)
        task.add_done_callback(self._tasks.discard)

    async def _next_answer(self) -> None:
        await asyncio.sleep(0)   # what `start` scheduled becomes a task
        if self._tasks:
            await asyncio.wait(self._tasks, timeout=self._PATIENCE, return_when=asyncio.FIRST_COMPLETED)
        else:
            await asyncio.sleep(0.001)   # the hook is waiting for another window that shares it

    async def _stop(self) -> None:
        self._stopped = True
        await asyncio.sleep(0)
        tasks = list(self._tasks)
        for task in tasks:
            task.cancel()
        if tasks:
            await asyncio.gather(*tasks, return_exceptions=True)

    def wait(self) -> None:
        """Waits on this thread. Coroutines run on an event loop of the waiter's own, on this thread too."""
        try:
            while not self.poll():
                if self._loop is not None:
                    self._loop.run_until_complete(self._next_answer())
                else:
                    time.sleep(0.001)   # the hook is waiting for another window that shares it
        finally:
            if self._loop is not None:
                self._loop.run_until_complete(self._stop())
                self._loop.run_until_complete(self._loop.shutdown_asyncgens())
                self._loop.close()

    async def wait_async(self) -> None:
        """Waits without holding the event loop up. The engine's steps, and hooks that are plain functions, run on the
        library's thread for async calls; coroutines run on the loop."""
        self._loop = asyncio.get_running_loop()
        try:
            while not await _runtime.run_async(self.poll):
                await self._next_answer()
        finally:
            await self._stop()


def _wait(poll: Callable[[], bool]) -> None:
    waiter = _Waiter(poll)
    try:
        asyncio.get_running_loop()
    except RuntimeError:
        waiter.wait()
        return
    # A loop is running on this thread, so coroutines cannot run here while it waits.
    waiter.start = _refuse_coroutine   # type: ignore[method-assign]
    waiter.wait()


def _refuse_coroutine(coroutine) -> None:
    coroutine.close()
    raise RuntimeError("the load hook is a coroutine function and an event loop is running on this thread: use `await window.loaded_async()`")
