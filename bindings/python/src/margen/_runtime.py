"""The runtime layer under the generated modules: loading the library and moving values across the C ABI.

Nothing here is specific to one interface. It implements, for Python, the rules of docs/BINDINGS.md:

* strings are UTF-8 with an explicit length, in both directions (section 3);
* every handle owns one reference and is released exactly once (section 2);
* a failing call returns a status, and the message is read right after it (section 9);
* a callback is a function pointer plus user data that the engine frees once (section 8);
* handles dropped on another thread are released later, on the document thread (section 18).

The generated modules (`dom.py`, ...) import from here; application code does not.
"""

import ctypes
import ctypes.util
import itertools
import os
import sys
import threading
import traceback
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
_engine_thread: Optional[int] = None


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

    The first thread that loads the library is the document thread: every web API call has to be made from it
    (docs/BINDINGS.md, section 18), and loading sets the engine up on it (`margen_init`). Dropping a handle on another
    thread is allowed, it is released later.

    `path` names the library file. Without it, the environment variable `MARGEN_LIBRARY` is used, followed by the bundled
    library and the platform's usual search for `margen`. Calling `load` again after a successful load returns the same
    library.
    """
    global _library, _engine_thread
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
            raise RuntimeError("the Margen engine belongs to another thread of this process: load it from that thread")
        _library = library
        _engine_thread = threading.get_ident()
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
    """Runs the releases that other threads queued, and returns how many. The host calls this from its loop, on the
    document thread."""
    return _drain_release_queue()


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

def release_handle(pointer: int, release: Function) -> None:
    """Drops one reference. Off the document thread (a finalizer in a thread pool, say) it is queued instead."""
    if threading.get_ident() == _engine_thread:
        release(pointer)
    else:
        _release_later(pointer, release.address)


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
_callbacks_lock = threading.Lock()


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
    with _callbacks_lock:
        _callbacks.pop(user_data, None)


#: Passed to every `*_new` that takes a callback. Module level, so the function pointer lives as long as the process.
free_user_data = FREE_USER_DATA(_free_user_data)
