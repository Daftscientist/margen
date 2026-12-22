"""The runtime layer under the generated modules: loading the library and moving values across the C ABI.

Nothing here is specific to one interface. It implements, for Python, the rules of docs/BINDINGS.md:

* strings are UTF-8 with an explicit length, in both directions (section 3);
* every handle owns one reference and is released exactly once (section 2);
* a failing call returns a status, and the message is read right after it (section 9);
* a callback is a function pointer plus user data that the engine frees once (section 8);
* any thread may call anything: the library hands a call to the document thread, and the GIL is released while the call
  waits, because ctypes releases it around every foreign call (section 18). The one thing that never waits is Python's
  cycle collector: what it finds is released by the next call (see `release_handle`).

The generated modules (`dom.py`, ...) import from here; application code does not.
"""

import ctypes
import ctypes.util
import gc
import itertools
import os
import sys
import threading
import traceback
from collections import deque
from ctypes import POINTER, byref, c_bool, c_int32, c_size_t, c_uint32, c_void_p
from pathlib import Path
from typing import Any, Callable, Dict, Optional

from .errors import exception_for

#: The ABI version these bindings were written for. The library's `margen_abi_version()` must equal it.
ABI_VERSION = 1


class AbiMismatchError(RuntimeError):
    """The loaded library speaks a different version of the C ABI than these bindings."""


class LibraryNotFoundError(OSError):
    """The Margen shared library could not be found."""


# ---------------------------------------------------------------------------------------------------------------------
# C types
# ---------------------------------------------------------------------------------------------------------------------

class Str(ctypes.Structure):
    """`margen_str`: a borrowed UTF-8 string. `data` is NULL for null."""

    _fields_ = [("data", c_void_p), ("len", c_size_t)]


class OwnedString(ctypes.Structure):
    """`margen_string`: an owned UTF-8 string returned by the engine. Free it with `margen_string_free`."""

    _fields_ = [("data", c_void_p), ("len", c_size_t)]


class StrSlice(ctypes.Structure):
    """`margen_str_slice`: a borrowed list of strings."""

    _fields_ = [("items", POINTER(Str)), ("len", c_size_t)]


# The names the generated modules use for argument and result types.
T_STR = Str
T_STRING = OwnedString
T_STR_SLICE = StrSlice
T_POINTER = c_void_p
T_BOOL = c_bool
T_U32 = c_uint32
T_STATUS = c_int32


# ---------------------------------------------------------------------------------------------------------------------
# The library
# ---------------------------------------------------------------------------------------------------------------------

_library: Optional[ctypes.CDLL] = None
_load_lock = threading.RLock()


def _candidate_names():
    if sys.platform == "win32":
        filename = "margen.dll"
    elif sys.platform == "darwin":
        filename = "libmargen.dylib"
    else:
        filename = "libmargen.so"
    bundled = Path(__file__).with_name(filename)
    if bundled.is_file():
        yield str(bundled)
    yield filename
    found = ctypes.util.find_library("margen")
    if found:
        yield found


def load(path: Optional[str] = None) -> ctypes.CDLL:
    """Loads the Margen shared library and checks its ABI version. Called for you on first use.

    Any thread may load the library and any thread may use what it returns: a call made on a thread other than the
    document thread (the engine's own, started by `margen_init`) is handed to it, and the calling thread waits with the
    interpreter lock released, so other Python threads and asyncio's loop go on (docs/BINDINGS.md, section 18).

    `path` names the library file. Without it, the environment variable `MARGEN_LIBRARY` is used, followed by the bundled
    library and the platform's usual search for `margen`. Calling `load` again after a successful load returns the same
    library.
    """
    global _library
    with _load_lock:
        if _library is not None:
            return _library
        chosen = path or os.environ.get("MARGEN_LIBRARY")
        candidates = [chosen] if chosen else list(_candidate_names())
        errors = []
        library = None
        for candidate in candidates:
            try:
                library = ctypes.CDLL(candidate)
                break
            except OSError as error:
                errors.append(f"{candidate}: {error}")
        if library is None:
            raise LibraryNotFoundError(
                "could not load the Margen library (set MARGEN_LIBRARY to its path, or call margen.load(path)): "
                + "; ".join(errors)
            )
        library.margen_abi_version.restype = c_uint32
        library.margen_abi_version.argtypes = []
        version = library.margen_abi_version()
        if version != ABI_VERSION:
            raise AbiMismatchError(
                f"the Margen library has ABI version {version}, these Python bindings need {ABI_VERSION}"
            )
        library.margen_init.restype = c_bool
        library.margen_init.argtypes = []
        if not library.margen_init():
            raise RuntimeError("the Margen engine could not start: another thread of this process is its document thread")
        _library = library
        return library


def library() -> ctypes.CDLL:
    return _library if _library is not None else load()


class Function:
    """A C function of the library, with its signature, looked up on first use.

    Declaring them lazily lets `import margen` succeed before a library is available, for example while building
    documentation.
    """

    __slots__ = ("name", "argtypes", "restype", "_function")

    def __init__(self, name: str, argtypes, restype):
        self.name = name
        self.argtypes = argtypes
        self.restype = restype
        self._function = None

    def _resolve(self):
        function = getattr(library(), self.name)
        function.argtypes = self.argtypes
        function.restype = self.restype
        self._function = function
        return function

    def __call__(self, *args):
        if _collected:
            _release_collected()
        function = self._function or self._resolve()
        return function(*args)

    @property
    def address(self) -> int:
        """The address of the C function, for `margen_release_later`."""
        function = self._function or self._resolve()
        return ctypes.cast(function, c_void_p).value


_string_free = Function("margen_string_free", [OwnedString], None)
_last_error_name = Function("margen_last_error_name", [], OwnedString)
_last_error_message = Function("margen_last_error_message", [], OwnedString)
_release_later = Function("margen_release_later", [c_void_p, c_void_p], None)
_drain_release_queue = Function("margen_drain_release_queue", [], c_size_t)


def drain_release_queue() -> int:
    """Runs the releases that `margen_release_later` queued, and returns how many; like every call, it first makes the
    releases the cycle collector found. Python itself never uses the library's queue: it is here for code that calls
    `margen_release_later` itself."""
    return _drain_release_queue()


_JOB = ctypes.CFUNCTYPE(None, c_void_p)
_run_on_document_thread = Function("margen_run_on_document_thread", [_JOB, c_void_p], c_bool)


def run_on_document_thread(function: Callable[[], Any]) -> Any:
    """Runs `function()` on the document thread, waits for it, and returns its result (an exception it raises is raised
    here). Every call `function` makes is direct, and so cheap (about 100 ns instead of several microseconds), and the
    callbacks of those calls run on the document thread too. Use it to do many calls in one go, as `Window.batch` does."""
    outcome: list = []

    def job(_context):
        try:
            outcome.append((True, function()))
        except BaseException as error:   # noqa: BLE001 - carried to the caller's thread
            outcome.append((False, error))

    trampoline = _JOB(job)
    if not _run_on_document_thread(trampoline, None):
        raise RuntimeError("the Margen engine could not run the function: it has no document thread")
    succeeded, value = outcome[0]
    if not succeeded:
        raise value
    return value


_async_executor = None
_async_executor_lock = threading.Lock()


def _executor_for_async_calls():
    """The one thread that runs `run_async` calls, started with the first of them. One thread, because the engine runs
    one call at a time anyway and the order a program starts calls in is the order it expects them to happen in."""
    global _async_executor
    with _async_executor_lock:
        if _async_executor is None:
            from concurrent.futures import ThreadPoolExecutor

            _async_executor = ThreadPoolExecutor(max_workers=1, thread_name_prefix="margen-async")
        return _async_executor


async def run_async(function: Callable[..., Any], *args: Any) -> Any:
    """Runs `function(*args)` on a thread of the library's own and returns its result, so the event loop keeps running
    while the engine works (the interpreter lock is free while a call waits). Every generated operation has an `_async`
    variant that is this around the call (`await element.set_attribute_async("id", "x")`); use `run_async` for anything
    else, or to run several calls in one go. Calls started this way run one at a time, in the order they were started, and
    a listener such a call causes runs on that thread. An exception the function raises is raised here."""
    import asyncio
    import functools

    return await asyncio.get_running_loop().run_in_executor(_executor_for_async_calls(), functools.partial(function, *args))


# ---------------------------------------------------------------------------------------------------------------------
# Strings
# ---------------------------------------------------------------------------------------------------------------------

def str_arg(value: Optional[str]) -> Str:
    """A `margen_str` for a Python string (`None` is null). The returned object keeps the bytes alive; keep it until
    the call has returned."""
    if value is None:
        return Str(None, 0)
    # A lone surrogate cannot be encoded as UTF-8. The engine replaces invalid bytes with U+FFFD, like TextDecoder.
    data = value.encode("utf-8", "surrogatepass")
    buffer = ctypes.create_string_buffer(data, len(data) + 1)   # never zero bytes: an empty string is not null
    result = Str(ctypes.cast(buffer, c_void_p), len(data))
    result._keepalive = buffer
    return result


def str_slice_arg(values) -> StrSlice:
    """A `margen_str_slice` for a list of Python strings. Keep the returned object until the call has returned."""
    strings = [str_arg(v) for v in values]
    items = (Str * max(len(strings), 1))(*strings)
    result = StrSlice(ctypes.cast(items, POINTER(Str)), len(strings))
    result._keepalive = (strings, items)
    return result


def take_string(value: OwnedString, nullable: bool = False) -> Optional[str]:
    """Converts an owned `margen_string` to `str` and frees it. A null string is `None` when `nullable`, else ''."""
    if not value.data:
        return None if nullable else ""
    try:
        return ctypes.string_at(value.data, value.len).decode("utf-8", "replace")
    finally:
        _string_free(value)


def pointer_to(value) -> Optional[Any]:
    """`byref(value)`, or NULL for None. Used for optional dictionaries and unions, which are passed by pointer."""
    return None if value is None else byref(value)


# ---------------------------------------------------------------------------------------------------------------------
# Errors
# ---------------------------------------------------------------------------------------------------------------------

def check(status: int) -> None:
    """Raises the matching exception for a failed call. Must be called straight after the call: the message is the
    last error of this thread."""
    if status == 0:
        return
    name = take_string(_last_error_name())
    message = take_string(_last_error_message())
    raise exception_for(status, name, message)


# ---------------------------------------------------------------------------------------------------------------------
# Handles
# ---------------------------------------------------------------------------------------------------------------------

# A release is a call, and a call from another thread waits for the engine. The cycle collector runs finalizers on
# whichever thread happened to allocate, at any point: that thread may hold a lock (a logging handler's, say) that a
# listener on a third thread is waiting for while the engine waits for the listener. Waiting there would leave all three
# stuck, so what the collector finds is queued and the next call into the library releases it. A wrapper whose last name
# goes away (`del`, the end of a function) is released at once, as a call at that line would be.
_collector = threading.local()
_collected: "deque[tuple]" = deque()   # (release function, pointer); appending and popping are atomic


def _on_collection(phase: str, _info: dict) -> None:
    _collector.running = phase == "start"


gc.callbacks.append(_on_collection)


def release_handle(pointer: int, release: Function) -> None:
    """Drops one reference. On any thread: a release from another thread is handed to the document thread, and this thread
    waits for it with the interpreter lock released. Inside a garbage collection it is queued instead, and nothing waits."""
    if getattr(_collector, "running", False):
        _collected.append((release, pointer))
    else:
        release(pointer)


def _release_collected() -> None:
    # Releasing can drop a callback's closure and with it more wrappers, whose releases come back here: the loop below
    # takes what they queue, so they must not start a loop of their own.
    if getattr(_collector, "releasing", False) or getattr(_collector, "running", False):
        return
    _collector.releasing = True
    try:
        while True:
            try:
                release, pointer = _collected.popleft()
            except IndexError:
                return
            (release._function or release._resolve())(pointer)
    finally:
        _collector.releasing = False


class Handle:
    """Base class of every interface wrapper: owns one reference to a Margen object.

    Subclasses are generated, one per interface. Python's inheritance mirrors the IDL's: an `Element` is a `Node` is an
    `EventTarget`, and since every handle of one object holds the same address (docs/BINDINGS.md, section 12) an
    `Element` can be passed anywhere a `Node` is expected without conversion.

    The reference is dropped when the wrapper is garbage collected. Two wrappers are equal when they hold the same object.
    """

    __slots__ = ("_ptr", "__weakref__")

    # Set by each generated class.
    _release: Function
    _retain: Function

    def __init__(self, *args, **kwargs):
        raise TypeError(
            f"{type(self).__name__} cannot be created directly; get one from the API that returns it"
        )

    @classmethod
    def _wrap(cls, pointer):
        """Takes over one reference. `None` (a NULL handle) stays `None`."""
        if not pointer:
            return None
        wrapper = object.__new__(cls)
        wrapper._ptr = pointer
        return wrapper

    @classmethod
    def _downcast(cls, other: "Handle", downcast: Function):
        """The same object as `cls`, or None if it is not one. Adds a reference of its own: casts reuse the caller's."""
        pointer = downcast(other._ptr)
        if not pointer:
            return None
        return cls._wrap(cls._retain(pointer))

    def __del__(self):
        pointer = getattr(self, "_ptr", None)
        if pointer:
            self._ptr = None
            release_handle(pointer, self._release)

    def __reduce_ex__(self, protocol):
        # A copy or an unpickled object would hold the same pointer and release it a second time.
        raise TypeError(f"{type(self).__name__} wraps an object of the engine and cannot be copied or pickled")

    def __eq__(self, other):
        return isinstance(other, Handle) and self._ptr == other._ptr

    def __hash__(self):
        return hash(self._ptr)

    def __repr__(self):
        return f"<{type(self).__name__} at {self._ptr:#x}>"


# ---------------------------------------------------------------------------------------------------------------------
# Callbacks
# ---------------------------------------------------------------------------------------------------------------------

# The user data handed to the engine is a number that names a Python callable. The table keeps the callable alive until
# the engine calls `free_user_data`, which happens when the object holding the callback is destroyed.
_callbacks: Dict[int, Callable] = {}
_callback_ids = itertools.count(1)
# Reentrant: a garbage collection that starts while this thread holds the lock can release a wrapper, the last holder of
# a listener, and the engine then calls `_free_user_data` on this same thread.
_callbacks_lock = threading.RLock()


def register_callback(function: Callable) -> int:
    with _callbacks_lock:
        identifier = next(_callback_ids)
        _callbacks[identifier] = function
    return identifier


def call_callback(user_data: int, make_arguments: Callable[[], tuple]) -> None:
    """Runs a registered callable from a C trampoline.

    An exception must not unwind into the engine. As on the web, where an exception in a listener is reported and the
    other listeners still run, it is printed and dispatch goes on.
    """
    function = _callbacks.get(user_data)
    if function is None:
        return
    try:
        function(*make_arguments())
    except BaseException:
        traceback.print_exc()


FREE_USER_DATA = ctypes.CFUNCTYPE(None, c_void_p)


def _free_user_data(user_data: int) -> None:
    if _callbacks is None:   # the interpreter is shutting down and has already cleared the module
        return
    with _callbacks_lock:
        _callbacks.pop(user_data, None)


#: Passed to every `*_new` that takes a callback. Module level, so the function pointer lives as long as the process.
free_user_data = FREE_USER_DATA(_free_user_data)
