"""Python bindings for Margen's web APIs.

Margen is an HTML and CSS engine without a browser around it. This package gives Python the same APIs a web page's
script has (`Document`, `Element`, `EventTarget`, ...), over the engine's C ABI, with the same names and behaviour.

    import margen

    document = margen.Window().document     # an empty HTML document
    div = document.create_element("div")
    div.class_list.add("card", "wide")
    document.append_child(div)

The shared library is found through the `MARGEN_LIBRARY` environment variable, or `margen.load(path)`. Any thread may
use any object: a call from a thread other than the engine's is handed to it while the caller waits with the interpreter
lock released, so threads and asyncio work as they do with any blocking call. `window.batch(function)` (and
`await window.batch_async(function)`) runs a whole function on the engine's thread, where each call is direct. Every
operation has an `_async` variant for asyncio (`await element.append_child_async(child)`), and `await margen.run_async(f)`
runs anything on a thread of the library's own while the event loop goes on (docs/BINDINGS.md, section 18).
"""

from ._runtime import ABI_VERSION, AbiMismatchError, LibraryNotFoundError, drain_release_queue, load, run_async, run_on_document_thread
from .dom import *  # noqa: F401,F403  (the generated interfaces)
from .errors import *  # noqa: F401,F403
from .errors import DomException
from .geometry import DOMRect, DOMRectList, HTMLElement
from .window import Engine, Layout, Style, Window
from . import dom as _dom
from . import errors as _errors

__all__ = (
    ["ABI_VERSION", "AbiMismatchError", "LibraryNotFoundError", "drain_release_queue", "load", "run_async", "run_on_document_thread", "DomException"]
    + ["Window", "Engine", "Style", "Layout", "DOMRect", "DOMRectList", "HTMLElement"]
    + list(_dom.__all__)
    + [name for name in dir(_errors) if name.endswith("Error") or name.endswith("Error_")]
)
