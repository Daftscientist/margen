"""The runtime layer under the generated modules: loading the library and moving values across the C ABI.

Nothing here is specific to one interface. It implements, for Python, the rules of docs/BINDINGS.md:

* strings are UTF-8 with an explicit length, in both directions (section 3);
* every handle owns one reference and is released exactly once (section 2);
* a failing call returns a status, and the message is read right after it (section 9);
* a callback is a function pointer plus user data that the engine frees once (section 8);
* any thread may call anything: the library hands a call to the document thread, and the GIL is released while the call
  waits, because ctypes releases it around every foreign call (section 18). The one thing that never waits is Python's
  cycle collector: what it finds is released by the next call (see `release_handle`);
* one object of the engine has one Python object, of the most specific class, for as long as the program holds it (see `wrap`).

The generated module `web.py` imports from here; application code does not.
"""

import ctypes
import ctypes.util
import functools
import gc
import itertools
import operator
import os
import sys
import threading
import weakref
from collections import deque
from collections.abc import Mapping
from datetime import datetime, timedelta, timezone
from ctypes import POINTER, byref, c_bool, c_char_p, c_double, c_int32, c_size_t, c_uint16, c_uint32, c_void_p
from pathlib import Path
from types import BuiltinMethodType, FunctionType, MethodType, MethodWrapperType
from typing import Any, Callable, Dict, Optional

from .errors import exception_for

try:
    # The members programs call most, compiled (bindings/python/native). Where it was not built, or cannot be loaded (the
    # free-threaded build of Python), every member goes through ctypes, with the same results. So it does before Python
    # 3.10, whose stable ABI the module is built for: an older Python might load it all the same, and nothing tests that.
    # The environment variable is for tests: MARGEN_NATIVE=0 leaves the module out, 1 insists on it.
    if os.environ.get("MARGEN_NATIVE") == "0":
        _native = None
    elif sys.version_info < (3, 10):
        raise ImportError("margen._native needs Python 3.10 or later")
    else:
        from . import _native
except ImportError:
    if os.environ.get("MARGEN_NATIVE") == "1":
        raise
    _native = None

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
    """`margen_str`: a borrowed UTF-8 string. `data` is NULL for null. ctypes keeps the bytes alive with the struct."""

    _fields_ = [("data", c_char_p), ("len", c_size_t)]


class OwnedString(ctypes.Structure):
    """`margen_string`: an owned UTF-8 string returned by the engine. Free it with `margen_string_free`."""

    _fields_ = [("data", c_void_p), ("len", c_size_t)]


class Slice(ctypes.Structure):
    """Every `margen_*_slice`: a borrowed list. What it points to is kept alive in `keep`."""

    _fields_ = [("items", c_void_p), ("len", c_size_t)]


class Array(ctypes.Structure):
    """Every `margen_*_array`: an owned list returned by the engine."""

    _fields_ = [("items", c_void_p), ("len", c_size_t)]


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
        if _native is not None:
            _native.use_library(library._handle)
        _library = library
        return library


def library() -> ctypes.CDLL:
    return _library if _library is not None else load()


class Library:
    """The C functions a module uses, as attributes: `_c.margen_node_first_child(pointer)`.

    A function gets its signature from `signatures` when it is first used, and is then an attribute of this object, so a
    call goes straight to ctypes. Looking them up late lets `import margen` succeed before a library is available, for
    example while building documentation.
    """

    def __init__(self, signatures: Dict[str, tuple]):
        self._signatures = signatures

    def __getattr__(self, name: str):
        try:
            result, arguments = self._signatures[name]
        except KeyError:
            raise AttributeError(name) from None
        function = getattr(library(), name)
        function.restype = result
        function.argtypes = arguments
        setattr(self, name, function)
        return function

    def find(self, name: str):
        """The function, or None if the loaded library does not have it (a library built for a part of the API)."""
        try:
            return getattr(self, name)
        except AttributeError:
            return None


_JOB = ctypes.CFUNCTYPE(None, c_void_p)

_c = Library({
    "margen_abi_version": (c_uint32, []),
    "margen_string_free": (None, [OwnedString]),
    "margen_string_array_free": (None, [Array]),
    "margen_last_error_name": (OwnedString, []),
    "margen_last_error_message": (OwnedString, []),
    "margen_release_later": (None, [c_void_p, c_void_p]),
    "margen_drain_release_queue": (c_size_t, []),
    "margen_run_on_document_thread": (c_bool, [_JOB, c_void_p]),
    "margen_element_local_name": (OwnedString, [c_void_p]),
    "margen_node_node_type": (c_uint16, [c_void_p]),
})


def drain_release_queue() -> int:
    """Runs the releases that `margen_release_later` queued, and returns how many; like every call, it first makes the
    releases the cycle collector found."""
    if _collected:
        _release_collected()
    return _c.margen_drain_release_queue()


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

    if not _c.margen_run_on_document_thread(_JOB(job), None):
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
# Plain values
# ---------------------------------------------------------------------------------------------------------------------

class _Missing:
    """The default of an argument that only some overloads of a method have."""

    def __repr__(self):
        return "<left out>"


MISSING = _Missing()


def integer(value) -> int:
    """An `int` for an integer parameter. As on the web, a number outside the C type's range wraps around."""
    try:
        return operator.index(value)
    except TypeError:
        raise TypeError(f"expected an int, not {type(value).__name__}") from None


def number(value) -> float:
    """A `float` for a floating-point parameter; an int is one too, a string is not."""
    if isinstance(value, (str, bytes)):
        raise TypeError(f"expected a number, not {type(value).__name__}")
    try:
        return float(value)
    except TypeError:
        raise TypeError(f"expected a number, not {type(value).__name__}") from None


class OptionalU32(ctypes.Structure):
    """`margen_optional_u32`."""

    _fields_ = [("has_value", c_bool), ("value", c_uint32)]

    @classmethod
    def make(cls, value):
        return cls(False, 0) if value is None else cls(True, integer(value))


class OptionalBool(ctypes.Structure):
    """`margen_optional_bool`."""

    _fields_ = [("has_value", c_bool), ("value", c_bool)]

    @classmethod
    def make(cls, value):
        return cls(False, False) if value is None else cls(True, bool(value))


class OptionalF64(ctypes.Structure):
    """`margen_optional_f64`."""

    _fields_ = [("has_value", c_bool), ("value", c_double)]

    @classmethod
    def make(cls, value):
        return cls(False, 0) if value is None else cls(True, number(value))


def take_optional(value):
    """The value of a `margen_optional_*` result, or None."""
    return value.value if value.has_value else None


_EPOCH = datetime(1970, 1, 1, tzinfo=timezone.utc)


def date_of(milliseconds):
    """The web's `Date`, a number of milliseconds since 1970, as a `datetime` in UTC. A date after the year 9999, which
    HTML has and Python has not, is an `OverflowError`."""
    return None if milliseconds is None else _EPOCH + timedelta(milliseconds=milliseconds)


def milliseconds_of(date):
    """The other way. A `datetime` without a time zone is taken as UTC, which is what the inputs of HTML mean."""
    if date is None:
        return None
    if not isinstance(date, datetime):
        raise TypeError(f"expected a datetime or None, not {type(date).__name__}")
    return ((date if date.tzinfo else date.replace(tzinfo=timezone.utc)) - _EPOCH) / timedelta(milliseconds=1)


def nullable_list_arg(values, slice_arg) -> Slice:
    """The slice that `slice_arg` makes of a list, or the null one of None: an empty list has an address."""
    return Slice() if values is None else slice_arg(values)


def take_nullable_list(array: Array, take):
    """What `take` makes of an owned array, or None for the null one."""
    return take(array) if array.items else None


class Enumeration:
    """An IDL enumeration: a string in Python, the string's position in C."""

    def __init__(self, name: str, values: tuple):
        self.name = name
        self.values = values
        self._numbers = {value: i for i, value in enumerate(values)}

    def arg(self, value) -> int:
        try:
            return self._numbers[value]
        except (KeyError, TypeError):
            raise TypeError(f"{value!r} is not a {self.name}: use one of {', '.join(map(repr, self.values))}") from None


# ---------------------------------------------------------------------------------------------------------------------
# Strings
# ---------------------------------------------------------------------------------------------------------------------

_NULL_STRING = Str(None, 0)


def str_arg(value: str) -> Str:
    """A `margen_str` for a Python string."""
    if not isinstance(value, str):
        raise TypeError(f"expected a str, not {type(value).__name__}")
    try:
        data = value.encode()
    except UnicodeEncodeError:
        # A lone surrogate cannot be encoded as UTF-8. The engine replaces invalid bytes with U+FFFD, like TextDecoder.
        data = value.encode("utf-8", "surrogatepass")
    return Str(data, len(data))


def optional_str_arg(value: Optional[str]) -> Str:
    """`str_arg`, where None is null or an argument that was left out."""
    return _NULL_STRING if value is None else str_arg(value)


def str_or_empty_arg(value: Optional[str]) -> Str:
    """`str_arg` for the attributes that take null as the empty string (`element.inner_html = None`)."""
    return str_arg("" if value is None else value)


def _slice(items, *keep) -> Slice:
    result = Slice(ctypes.addressof(items), len(items))
    result.keep = (items, *keep)
    return result


def str_slice_arg(values) -> Slice:
    """A `margen_str_slice` for the strings in `values`."""
    if isinstance(values, str):
        raise TypeError("expected a list of strings, not a str")
    strings = [str_arg(v) for v in values]
    return _slice((Str * len(strings))(*strings), strings)


def number_slice_arg(values, ctype) -> Slice:
    """A slice of numbers of a C type."""
    numbers = [number(v) for v in values]
    return _slice((ctype * len(numbers))(*numbers))


def take_nullable_string(value: OwnedString) -> Optional[str]:
    """Converts an owned `margen_string` to `str` and frees it. A null string is None."""
    data = value.data
    if not data:
        return None
    try:
        return ctypes.string_at(data, value.len).decode("utf-8", "replace")
    finally:
        _c.margen_string_free(value)


def take_string(value: OwnedString) -> str:
    """`take_nullable_string` for a type that is never null."""
    return take_nullable_string(value) or ""


def take_string_array(array: Array) -> list:
    """The strings of an owned `margen_string_array`, which is freed."""
    try:
        items = ctypes.cast(array.items, POINTER(OwnedString))
        return [ctypes.string_at(items[i].data, items[i].len).decode("utf-8", "replace") if items[i].data else "" for i in range(array.len)]
    finally:
        _c.margen_string_array_free(array)


# ---------------------------------------------------------------------------------------------------------------------
# Errors
# ---------------------------------------------------------------------------------------------------------------------

#: What a callback whose result the engine waits for (a NodeFilter) raised, by the thread that made the call. The web
#: throws it out of the call that ran the callback, and so does `check`.
_raised_in_callback: Dict[int, BaseException] = {}


def check(status: int) -> None:
    """Raises the matching exception for a failed call. Must be called straight after the call: the message is the
    last error of this thread."""
    if status:
        name = take_string(_c.margen_last_error_name())
        message = take_string(_c.margen_last_error_message())
        if not _raised_in_callback:
            raise exception_for(status, name, message)
    if _raised_in_callback:
        error = _raised_in_callback.pop(threading.get_ident(), None)
        if error is not None:
            raise error
        if status:
            raise exception_for(status, name, message)
    if _collected:
        _release_collected()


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
if _native is not None:
    gc.callbacks.append(_native.note_collection)


def release_handle(pointer: int, release, count: int = 1) -> None:
    """Drops `count` references. On any thread: a release from another thread is handed to the document thread, and this
    thread waits for it with the interpreter lock released. Inside a garbage collection it is queued instead, and nothing
    waits."""
    if getattr(_collector, "running", False):
        _collected.append((release, pointer, count))
    else:
        _release_now(release, pointer, count)


def _release_now(release, pointer: int, count: int) -> None:
    if count > 1:
        # All in one hand-over: the library's queue takes them without waiting, and draining it is one call.
        address = ctypes.cast(release, c_void_p)
        for _ in range(count - 1):
            _c.margen_release_later(pointer, address)
        _c.margen_drain_release_queue()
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
                release, pointer, count = _collected.popleft()
            except IndexError:
                return
            _release_now(release, pointer, count)
    finally:
        _collector.releasing = False


class _Reference:
    """The references a wrapper owns: one, and one more for every later time the engine returned the same object. They are
    dropped together when the wrapper dies.

    It is an object of its own, not a `__del__` of the wrapper, so that a wrapper is out of the table below before its
    references are dropped: a thread that looks the address up gets a live wrapper or none.
    """

    __slots__ = ("pointer", "release", "count")

    def __init__(self, pointer, release):
        self.pointer = pointer
        self.release = release
        self.count = 1

    # Arguments, not globals: when the program ends, wrappers that are still alive die after Python has emptied this module.
    # The process takes the engine's objects with it then, so there is nothing to release.
    def __del__(self, _ending=sys.is_finalizing, _release=release_handle):
        if not _ending():
            _release(self.pointer, self.release, self.count)


# Guards the tables of wrappers and the counts above. Reentrant, because a collection can start while it is held; nothing
# calls the engine under it.
_wrappers_lock = threading.RLock()

# The most extra references a wrapper collects before it gives them back.
_MOST_REFERENCES = 64


class _Owner:
    """What a wrapper holds: the address of its object and the references it owns. `margen._native.Handle` is the same in C."""

    __slots__ = ("_ptr", "_reference", "__weakref__")


class Handle(_Owner if _native is None else _native.Handle):
    """Base class of every interface: owns references to one object of the engine.

    Subclasses are generated, one per interface. Python's inheritance mirrors the IDL's: an `Element` is a `Node` is an
    `EventTarget`, and since every handle of one object holds the same address (docs/BINDINGS.md, section 12) an
    `Element` can be passed anywhere a `Node` is expected without conversion.

    One object of the engine has one wrapper at a time, so `a is b` compares nodes as `===` does in a page. The engine's
    object is released when the wrapper is garbage collected.
    """

    __slots__ = ()

    # Set by each generated class: its C functions and the start of their names, and the checked cast from the root class.
    _library: Library
    _c_name: str
    _downcast_name: Optional[str] = None

    #: The classes directly below this one, and the live wrappers of this family of classes by address.
    _children: list
    _wrappers: "weakref.WeakValueDictionary[int, Handle]"

    def __init_subclass__(cls, **kwargs):
        super().__init_subclass__(**kwargs)
        if "_c_name" not in cls.__dict__:
            return   # a class an application derives: the engine never returns one
        cls._children = []
        _classes[cls._c_name] = cls
        parent = next((base for base in cls.__mro__[1:] if "_c_name" in base.__dict__), None)
        if parent is None:
            cls._wrappers = weakref.WeakValueDictionary()
        elif "_downcast_name" in cls.__dict__:
            parent._children.append(cls)
        if "__new__" not in cls.__dict__:
            cls.__new__ = _illegal_constructor
        for name, function in list(cls.__dict__.items()):
            if isinstance(function, FunctionType) and not name.startswith("_"):
                setattr(cls, name + "_async", _async_variant(function))
        if _native is not None:
            _native.install(cls)

    @classmethod
    def _function(cls, operation: str):
        return getattr(cls._library, f"{cls._c_name}_{operation}")

    @classmethod
    def _is(cls, pointer: int) -> bool:
        """Is the object an instance of this interface? No, if the library does not know the interface."""
        downcast = cls._library.find(cls._downcast_name)
        return downcast is not None and bool(downcast(pointer))

    @classmethod
    def _borrow(cls, pointer):
        """The wrapper for a handle the engine lends (a callback's argument): takes a reference of its own."""
        return wrap(cls._function("retain")(pointer), cls) if pointer else None

    @classmethod
    def _borrow_all(cls, handles: Slice) -> list:
        items = ctypes.cast(handles.items, POINTER(c_void_p))
        return [cls._borrow(items[i]) for i in range(handles.len)]

    @classmethod
    def downcast(cls, object: "Handle"):
        """`object` if it implements this interface, else None. Objects already come as their most specific class, so
        `isinstance(object, margen.HTMLInputElement)` says the same."""
        if not isinstance(object, Handle):
            raise TypeError(f"expected an object of the engine, not {type(object).__name__}")
        return object if isinstance(object, cls) else None

    def __reduce_ex__(self, protocol):
        # A copy or an unpickled object would hold the same pointer and release it a second time.
        raise TypeError(f"{type(self).__name__} wraps an object of the engine and cannot be copied or pickled")

    def __repr__(self):
        return f"<{type(self).__name__} at {self._ptr:#x}>"


def _illegal_constructor(cls, *args, **kwargs):
    raise TypeError(f"{cls.__name__} cannot be created directly; get one from the API that returns it")


def _async_variant(function):
    async def variant(self, *args, **kwargs):
        return await run_async(functools.partial(function, self, *args, **kwargs))

    variant.__name__ = function.__name__ + "_async"
    variant.__qualname__ = function.__qualname__ + "_async"
    variant.__doc__ = f"`{function.__name__}` for asyncio: the event loop goes on while the engine works (see `margen.run_async`)."
    return variant


def wrap(pointer, cls):
    """The wrapper of an object the engine returned as `cls`, taking over one reference. NULL is None.

    The wrapper is of the most specific class (`query_selector("a")` gives an `HTMLAnchorElement`), and the same one as
    last time while the program still holds it.
    """
    if _native is not None:
        return _native.wrap(pointer, cls)
    if _collected:
        _release_collected()
    if not pointer:
        return None
    wrapper = _known_wrapper(pointer, cls)
    if wrapper is not None:
        return wrapper
    try:
        actual = _most_specific(pointer, cls)
        reference = _Reference(pointer, cls._function("release"))
    except BaseException:
        cls._function("release")(pointer)
        raise
    with _wrappers_lock:
        wrapper = cls._wrappers.get(pointer)
        if wrapper is None:
            wrapper = object.__new__(actual)
            wrapper._ptr = pointer
            wrapper._reference = reference
            cls._wrappers[pointer] = wrapper
    # If another thread was first, `reference` drops the extra one here.
    return wrapper


def _known_wrapper(pointer, cls):
    """The live wrapper of the object, which takes over the reference; None if it has none."""
    surplus = 0
    with _wrappers_lock:
        wrapper = cls._wrappers.get(pointer)
        if wrapper is None:
            return None
        reference = wrapper._reference
        reference.count += 1
        if reference.count >= _MOST_REFERENCES:
            surplus = reference.count - 1
            reference.count = 1
    if surplus:
        release_handle(pointer, reference.release, surplus)
    return wrapper


def wrap_new(pointer, cls):
    """What a constructor returns."""
    return wrap(pointer, cls)


# The classes that a node's type says without a cast (`Node.TEXT_NODE` is 3). Elements, documents and fragments have more
# specific classes, which are looked for.
_NODE_CLASSES = {
    1: "margen_element", 2: "margen_attr", 3: "margen_text", 4: "margen_cdata_section", 7: "margen_processing_instruction",
    8: "margen_comment", 9: "margen_document", 10: "margen_document_type", 11: "margen_document_fragment",
}

# Every generated class by the start of its C functions' names.
_classes: Dict[str, type] = {}

# The class of the elements with a local name, learned from the first of them (`a` is HTMLAnchorElement). An SVG element has
# "svg " in front of its name (`svg a` is SVGAElement).
_element_classes: Dict[str, type] = {}

# The classes above all elements of a namespace, and what is in front of their names in `_element_classes`.
_ELEMENT_FAMILIES = {"margen_html_element": "", "margen_svg_element": "svg "}


def _most_specific(pointer: int, cls):
    """The most specific class of an object known to be a `cls`, by the library's checked casts."""
    while cls._children:
        if cls._c_name == "margen_element" or cls._c_name in _ELEMENT_FAMILIES:
            return _element_class(pointer, cls)
        if cls._c_name == "margen_node" and _c.find("margen_node_node_type") is not None:
            node_type = _c.margen_node_node_type(pointer)
            cls = _classes[_NODE_CLASSES[node_type]]
            if node_type not in (1, 9, 11):
                return cls
            continue
        for child in sorted(cls._children, key=_family_size, reverse=True):
            if child._is(pointer):
                cls = child
                break
        else:
            break
    return cls


@functools.lru_cache(maxsize=None)
def _family_size(cls) -> int:
    """How many classes derive from `cls`: the likelier casts are tried first (an `Element` before an `Attr`)."""
    return 1 + sum(_family_size(child) for child in cls._children)


def _element_class(pointer: int, cls):
    if _c.find("margen_element_local_name") is None:
        return cls
    name = take_string(_c.margen_element_local_name(pointer))
    for prefix in _ELEMENT_FAMILIES.values():
        known = _element_classes.get(prefix + name)
        # The cast is still checked: an HTML `a` and an SVG `a` have the same name.
        if known is not None and known._is(pointer):
            return known

    def search(family):
        """The class below `family` that has no class below it which the object is of too."""
        below = next((child for child in family._children if child._is(pointer)), None)
        return family if below is None else search(below)

    for family_name, prefix in _ELEMENT_FAMILIES.items():
        family = _classes[family_name]
        if family is cls or family._is(pointer):
            # One hand-over for all the casts.
            _element_classes[prefix + name] = found = run_on_document_thread(functools.partial(search, family))
            return found
    return cls


def handle_arg(value, cls) -> int:
    """The address in a wrapper, checked to be of the interface the C function needs."""
    if isinstance(value, cls):
        return value._ptr
    raise TypeError(f"expected {cls.__name__}, not {type(value).__name__}")


def optional_handle_arg(value, cls) -> Optional[int]:
    """`handle_arg`, where None is null or an argument that was left out."""
    return None if value is None else handle_arg(value, cls)


def handle_slice_arg(values, cls) -> Slice:
    """A slice of handles."""
    values = list(values)
    return _slice((c_void_p * len(values))(*[handle_arg(v, cls) for v in values]), values)


def take_handle_array(array: Array, cls, free) -> list:
    """The objects in an owned array of handles. Each wrapper takes over its reference; the array itself is freed."""
    items = ctypes.cast(array.items, POINTER(c_void_p))
    pointers = [items[i] for i in range(array.len)]
    array.len = 0
    free(array)
    return [wrap(pointer, cls) for pointer in pointers]


def _item_reader(collection) -> Callable:
    """What reads one item: `item`, or `get_item` of the lists of SVG."""
    return collection.item if hasattr(collection, "item") else collection.get_item


def list_item(collection, position):
    """`collection[position]` for the interfaces that are lists: an index (from the end if negative) or a slice."""
    length = collection.length
    item = _item_reader(collection)
    if isinstance(position, slice):
        return [item(i) for i in range(*position.indices(length))]
    try:
        i = operator.index(position)
    except TypeError:
        raise TypeError(f"{type(collection).__name__} indices are integers or slices, not {type(position).__name__}") from None
    if i < 0:
        i += length
    if not 0 <= i < length:
        raise IndexError(f"{type(collection).__name__} index out of range")
    return item(i)


def list_iter(collection):
    """Iterates over a live list as JavaScript does: by position, until there is nothing at the next one."""
    if not hasattr(collection, "item"):
        # `get_item` past the end is an error.
        i = 0
        while i < collection.length:
            yield collection.get_item(i)
            i += 1
        return
    i = 0
    while True:
        item = collection.item(i)
        if item is None or item == "":
            return
        yield item
        i += 1


class Named:
    """`element.dataset["status"]`: the named properties of a `DOMStringMap`. As the engine's C API answers it, a name that
    is not there reads as the empty string, and the names cannot be listed."""

    __slots__ = ()

    def __getitem__(self, name):
        return self.named_item(name)

    def __setitem__(self, name, value):
        self.set_named_item(name, value)

    def __delitem__(self, name):
        self.delete_named_property(name)

    __iter__ = None
    __contains__ = None


# ---------------------------------------------------------------------------------------------------------------------
# Dictionaries and unions
# ---------------------------------------------------------------------------------------------------------------------

class Dictionary:
    """An IDL dictionary: a `dict` in Python, a struct in C.

    `fields` maps each Python key to `(C field, conversion, required, C flag, nullable, by pointer)`. The flag is the
    `has_...` member that says the value is set, for members without a default.
    """

    def __init__(self, library: Library, name: str, struct, default: str, fields: Dict[str, tuple]):
        self.name = name
        self.struct = struct
        self.fields = fields
        self.required = [key for key, field in fields.items() if field[2]]
        self._library = library
        self._default = default

    def make(self, values):
        """The C struct: first filled with the IDL defaults by the library, then with the values given. A value of None
        leaves the member out, unless null is one of its values."""
        if not isinstance(values, Mapping):
            raise TypeError(f"expected a dict with the keys of {self.name}, not {type(values).__name__}")
        result = self.struct()
        getattr(self._library, self._default)(byref(result))
        result.keep = keep = []
        for key, value in values.items():
            field = self.fields.get(key)
            if field is None:
                raise TypeError(f"{self.name} has no member {key!r}")
            c_name, convert, required, flag, nullable, by_pointer = field
            if value is None:
                if required and not nullable:
                    raise TypeError(f"{self.name} needs a value for {key!r}")
                if nullable:
                    # An optional number is a struct, and one that was just made says that there is none.
                    held = getattr(result, c_name)
                    setattr(result, c_name, type(held)() if isinstance(held, ctypes.Structure) else None)
                    if flag:
                        setattr(result, flag, True)
                continue
            converted = convert(value)
            keep.append(converted)
            setattr(result, c_name, ctypes.addressof(converted) if by_pointer else converted)
            if flag:
                setattr(result, flag, True)
        for key in self.required:
            if key not in values:
                raise TypeError(f"{self.name} needs {key!r}")
        return result

    def arg(self, values):
        return byref(self.make(values))

    def optional_arg(self, values):
        """NULL, every default, when there are no values."""
        return byref(self.make(values)) if values else None


class UnionType:
    """An IDL union: the type of the Python value chooses the member.

    `struct` is the ctypes struct of an argument, None for a union that is only returned. `members` holds, in tag order,
    `(kind, C field, class, conversion, conversion of a result)`.
    """

    def __init__(self, name: str, struct, members: tuple):
        self.name = name
        self.struct = struct
        self.members = members

    def _member(self, value) -> int:
        kinds = [member[0] for member in self.members]
        for i, (kind, _, cls, _, _) in enumerate(self.members):
            if kind == "interface" and isinstance(value, cls()):
                return i
        if isinstance(value, bool) and "bool" in kinds:
            return kinds.index("bool")
        if isinstance(value, str):
            kind = "string"
        elif isinstance(value, Mapping):
            kind = "dictionary"
        elif isinstance(value, (int, float)):
            kind = "number"
        else:
            kind = "sequence" if hasattr(value, "__iter__") and not isinstance(value, Handle) else None
        if kind not in kinds:
            raise TypeError(f"expected {self.name}, not {type(value).__name__}")
        return kinds.index(kind)

    def arg(self, value):
        """The C struct for the value."""
        tag = self._member(value)
        kind, field, _, convert, _ = self.members[tag]
        converted = convert(value)
        result = self.struct()
        result.tag = tag
        result.keep = converted
        if kind == "dictionary":
            converted = ctypes.addressof(converted)
        holder, name = (result, "value") if self.struct._fields_[1][1] is c_void_p else (result.value, field)
        setattr(holder, name, converted)
        return result

    def optional_arg(self, value):
        """A pointer to the struct; NULL for None."""
        return None if value is None else byref(self.arg(value))

    def slice_arg(self, values) -> Slice:
        """A slice of the union."""
        values = list(values)
        structs = [self.arg(value) for value in values]
        return _slice((self.struct * len(structs))(*structs), structs, values)

    def take(self, value):
        """The Python value of a result."""
        if value.tag < 0:
            return None
        _, field, _, _, convert = self.members[value.tag]
        return convert(value.value if isinstance(value.value, (int, type(None))) else getattr(value.value, field))


# ---------------------------------------------------------------------------------------------------------------------
# Callbacks
# ---------------------------------------------------------------------------------------------------------------------

# The user data handed to the engine is a number that names a Python callable, with what to do when the engine lets go of
# it. The table keeps the callable alive until the engine calls `free_user_data`, which happens when the object holding the
# callback is destroyed.
_callbacks: Dict[int, tuple] = {}
_callback_ids = itertools.count(1)   # `next` and the dict's own operations are atomic


def _nothing() -> None:
    pass


def register_callback(function: Callable, freed: Callable[[], None] = _nothing) -> int:
    identifier = next(_callback_ids)
    _callbacks[identifier] = (function, freed)
    return identifier


FREE_USER_DATA = ctypes.CFUNCTYPE(None, c_void_p)


def _free_user_data(user_data: int) -> None:
    if _callbacks is None:   # the interpreter is shutting down and has already cleared the module
        return
    entry = _callbacks.pop(user_data, None)
    if entry is not None:
        entry[1]()


#: Passed to every `*_new` that takes a callback. Module level, so the function pointer lives as long as the process.
free_user_data = FREE_USER_DATA(_free_user_data)


def _run_callback(user_data: int, make_arguments: Callable[[], tuple]) -> None:
    """Runs a registered callable from a C trampoline.

    An exception must not unwind into the engine. As on the web, where an exception in a listener is reported and the
    other listeners still run, it is reported and dispatch goes on: `ctypes` gives what leaves this function to
    `sys.unraisablehook`, which prints it unless the program has set another hook.
    """
    entry = _callbacks.get(user_data)
    if entry is not None:
        entry[0](*make_arguments())


class Callback:
    """An IDL callback function (`MutationCallback`): any callable in Python, a function pointer with user data in C."""

    def __init__(self, name: str, struct, convert: Callable[..., tuple]):
        self.name = name
        self._struct = struct
        self._invoke = struct.Function(
            lambda user_data, *arguments: _run_callback(user_data, lambda: convert(*arguments)))

    def arg(self, function):
        if not callable(function):
            raise TypeError(f"expected a callable ({self.name}), not {type(function).__name__}")
        return self._struct(self._invoke, register_callback(function), ctypes.cast(free_user_data, c_void_p))


class _HeldHandle:
    """A handle passed to one call and released after it: ctypes keeps the argument until the call has returned."""

    __slots__ = ("_as_parameter_", "_reference")

    def __init__(self, pointer, release):
        self._as_parameter_ = pointer
        self._reference = _Reference(pointer, release)


def _identity(value) -> Any:
    """What tells one listener from another, as on the web: which object it is, not what it is equal to.

    `obj.method` is a new object each time it is read, so a bound method is known by its object and its function. The ids
    are good only while something keeps the objects alive (see `CallbackInterface._held`).
    """
    if isinstance(value, MethodType):
        return id(value.__self__), id(value.__func__)
    if isinstance(value, (BuiltinMethodType, MethodWrapperType)):   # `seen.append`, `seen.__contains__`
        return id(value.__self__), value.__name__
    return id(value)


class CallbackInterface:
    """An IDL callback interface (`EventListener`, `NodeFilter`): a callable in Python, or an object with the interface's
    method (`handle_event`); an object of its own in the engine.

    The web compares listeners by identity: `remove_event_listener` takes off the function that was added. So while the
    engine holds the object made for a callable, the same callable gets the same object.
    """

    #: What a filter answers after it raised, so that the traversal ends: NodeFilter.FILTER_REJECT.
    _AFTER_AN_ERROR = 2

    def __init__(self, library: Library, name: str, c_name: str, method: str, result, arguments: tuple, convert: Callable[..., tuple]):
        self.name = name
        self._library = library
        self._c_name = c_name
        self._method = method
        self._convert = convert
        # `_identity` of a listener: the listener, which must live as long as its id is a key here, and the engine's object
        # for it. Changed only on the document thread.
        self._held: Dict[Any, tuple] = {}
        self._invoke = ctypes.CFUNCTYPE(result, c_void_p, *arguments)(self._report if result is None else self._answer)
        if _native is not None and name == "EventListener":
            self._invoke = _native.hear   # the same as `_report` for a listener, in C

    def _report(self, user_data, *arguments):
        _run_callback(user_data, lambda: self._convert(*arguments))

    def _answer(self, user_data, *arguments) -> int:
        thread = threading.get_ident()
        if thread in _raised_in_callback:
            return self._AFTER_AN_ERROR
        try:
            return integer(_callbacks[user_data][0](*self._convert(*arguments)))
        except BaseException as error:   # noqa: BLE001 - raised by `check`, in the call that ran the callback
            _raised_in_callback[thread] = error
            return self._AFTER_AN_ERROR

    def arg(self, value):
        if value is None:
            return None
        if callable(value):
            function = value
        elif callable(getattr(value, self._method, None)):
            # The web looks the method up at each call, so a program may give the object another one after registering it.
            def function(*arguments):
                return getattr(value, self._method)(*arguments)
        else:
            raise TypeError(f"expected a callable ({self.name}) or None, not {type(value).__name__}")
        key = _identity(value)

        def acquire():
            # On the document thread, where the engine also destroys the object and `forget` runs: nothing comes between
            # finding it and taking a reference.
            held = self._held.get(key)
            if held is not None:
                return getattr(self._library, self._c_name + "_retain")(held[1])
            user_data = register_callback(function, lambda: self._held.pop(key, None))
            pointer = getattr(self._library, self._c_name + "_new")(self._invoke, user_data, free_user_data)
            self._held[key] = (value, pointer)
            return pointer

        return _HeldHandle(run_on_document_thread(acquire), getattr(self._library, self._c_name + "_release"))


# ---------------------------------------------------------------------------------------------------------------------
# The window and events
# ---------------------------------------------------------------------------------------------------------------------

#: The window made last, for events that are not in any document (see `document_of_event`).
_newest_window: Callable[[], Any] = _nothing


def note_window(window) -> None:
    global _newest_window
    _newest_window = weakref.ref(window)


class _Kept:
    """The address of a wrapper as an argument that keeps the wrapper until the call has returned."""

    __slots__ = ("_as_parameter_", "_wrapper")

    def __init__(self, wrapper):
        self._as_parameter_ = wrapper._ptr
        self._wrapper = wrapper


def document_of_event(event) -> _Kept:
    """The document whose time origin `event.time_stamp` is measured from. In a page that is the page's own; here it is the
    document of the event's target, or, for an event that was not dispatched, the document of the window made last."""
    target = event.target
    document = None
    if target is not None:
        document = getattr(target, "owner_document", None) or (target if hasattr(target, "create_element") else None)
    if document is None:
        window = _newest_window()
        document = window.document if window is not None and not window.closed else None
    if document is None:
        raise exception_for(11, "InvalidStateError", "the event has no document to measure its time from")
    return _Kept(document)


if _native is not None:
    _native.use_runtime(sys.modules[__name__])
