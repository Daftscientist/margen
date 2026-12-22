"""Python bindings for Margen's web APIs.

Margen is an HTML and CSS engine without a browser around it. This package gives Python the same APIs a web page's
script has (`Document`, `Element`, `EventTarget`, ...), over the engine's C ABI, with the same names and behaviour.

    import margen

    document = margen.Window().document     # an empty HTML document
    div = document.create_element("div")
    div.class_list.add("card", "wide")
    document.append_child(div)

The shared library is found through the `MARGEN_LIBRARY` environment variable, or `margen.load(path)`. Everything must
run on one thread, the one that first uses the library (docs/BINDINGS.md, section 18).
"""

from ._runtime import ABI_VERSION, AbiMismatchError, LibraryNotFoundError, drain_release_queue, load
from .dom import *  # noqa: F401,F403  (the generated interfaces)
from .errors import *  # noqa: F401,F403
from .errors import DomException
from .window import Engine, Layout, Style, Window
from . import dom as _dom
from . import errors as _errors

__all__ = (
    ["ABI_VERSION", "AbiMismatchError", "LibraryNotFoundError", "drain_release_queue", "load", "DomException"]
    + ["Window", "Engine", "Style", "Layout"]
    + list(_dom.__all__)
    + [name for name in dir(_errors) if name.endswith("Error") or name.endswith("Error_")]
)
