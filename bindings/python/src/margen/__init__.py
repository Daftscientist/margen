"""Python bindings for Margen's web APIs.

Margen is an HTML and CSS engine without a browser around it. This package gives Python the same APIs a web page's
script has (`Document`, `Element`, `CSSStyleSheet`, `Event`, ...), over the engine's C ABI, with the same names and behaviour.

    from margen import Window
    from margen.cssstyle import Style

    window = Window(html="<article class=card style='width: 50%'>Hello</article>", width=800, engines=[Style()])
    card = window.document.query_selector(".card")
    card.class_list.add("active")
    print(card.text_content, window.get_computed_style(card).width)

The shared library is found through the `MARGEN_LIBRARY` environment variable, or `margen.load(path)`. Any thread may
use any object: a call from a thread other than the engine's is handed to it while the caller waits with the interpreter
lock released, so threads and asyncio work as they do with any blocking call. `window.batch(function)` (and
`await window.batch_async(function)`) runs a whole function on the engine's thread, where each call is direct. Every
operation has an `_async` variant for asyncio (`await element.append_child_async(child)`), and `await margen.run_async(f)`
runs anything on a thread of the library's own while the event loop goes on (docs/BINDINGS.md, section 18).
"""

from ._runtime import ABI_VERSION, AbiMismatchError, LibraryNotFoundError, drain_release_queue, load, run_async, run_on_document_thread
from .web import *  # noqa: F401,F403  (the generated interfaces)
from .errors import *  # noqa: F401,F403
from .errors import DOMException
from .window import Animations, Engine, Layout, Style, Window
from .loader import Load
from . import errors as _errors
from . import web as _web

__all__ = (
    ["ABI_VERSION", "AbiMismatchError", "LibraryNotFoundError", "drain_release_queue", "load", "run_async", "run_on_document_thread", "DOMException"]
    + ["Window", "Engine", "Style", "Layout", "Animations", "Load"]
    + list(_web.__all__)
    + [name for name in dir(_errors) if name.endswith("Error")]
)
