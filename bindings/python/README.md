# margen for Python

Python bindings for Margen's web APIs: the same `Document`, `Element`, `EventTarget`, `Event` and friends that a web page's script has, with the same names and behaviour, called from Python.

Status: **tested** (Python 3.12) against the C test double in `../testdouble` and against the engine's library, `libmargen`: the shared conformance suite (`../conformance`, all 34 cases) runs on both, and the package's own tests and a per-call cost benchmark (`bench/bench.sh`) run on the test double. It binds a sample of the web API (about 20 members of 7 interfaces, plus the `Window`); [STUBS.md](../../docs/STUBS.md#bindings-on-the-real-engine-2026-12-22) says what is left. A release packs it as the wheel `margen-engine`, with the library inside (`pip install margen-engine`, [docs/INSTALL.md](../../docs/INSTALL.md#python)).

## How it works

The bindings use `ctypes` only, so there is nothing to compile. They load Margen's shared library and call its C functions (the ABI is described in `docs/BINDINGS.md`).

| File | What it is |
|---|---|
| `src/margen/_runtime.py` | Hand-written. Loads the library, checks the ABI version, converts strings, owns handles, keeps callbacks alive. |
| `src/margen/errors.py` | Hand-written. One exception class per `DOMException` name. |
| `src/margen/dom.py` | **Generated** from the templates in [`../templates/python`](../templates/python). Do not edit. One class per interface. |
| `tests/test_dom.py` | Tests, run against the test double. |

## Using it

```python
import margen

document = margen.Document()
div = document.create_element("div")
div.class_list.add("card", "wide")
div.id = "main"
document.append_child(div)

def on_click(event):
    print(event.type_, "on", event.current_target)

div.add_event_listener("click", margen.EventListener(on_click), margen.AddEventListenerOptions(once=True))
div.dispatch_event(margen.Event(document, "click"))
```

The wheel from PyPI carries the library and finds it itself. For a library you built, point `MARGEN_LIBRARY` at it, or call `margen.load("/path/to/libmargen.so")` once at the start.

### How the web platform maps to Python

| Web platform | Python |
|---|---|
| `element.appendChild(node)` | `element.append_child(node)`: methods and properties in `snake_case` |
| `element.id = "x"` | `element.id = "x"`: attributes are properties |
| `event.type` | `event.type_`: names that clash with Python get a trailing underscore |
| `node.firstChild` is `null` | `node.first_child is None` |
| `DOMString` | `str` (UTF-8 across the boundary; lone surrogates become U+FFFD) |
| `add(DOMString... tokens)` | `add(*tokens)` |
| a dictionary such as `EventInit` | a dataclass: `EventInit(bubbles=True)` |
| a union such as `(AddEventListenerOptions or boolean)` | pass either type |
| a callback or listener | a Python callable, wrapped in `EventListener(callable)` |
| `throw new DOMException(...)` | `raise margen.InvalidCharacterError` and the other classes in `margen.errors`, all `margen.DomException` |
| `Element` extends `Node` | `class Element(Node)`, so `isinstance` works and inherited methods are available |
| `dyn_into` / casting down | `margen.Element.downcast(node)` returns an `Element` or `None` |

`SyntaxError` and `TimeoutError` are spelled `SyntaxError_` and `TimeoutError_` so they do not hide Python's own.

## Rules to know

- **One thread.** The thread that first loads the library is the document thread. Call the API only from it. A handle dropped on another thread is not released at once but queued; call `margen.drain_release_queue()` from your main loop to run the queue.
- **Handles are references.** Each wrapper owns one reference to a Margen object and releases it when Python collects the wrapper (in CPython, as soon as the last name for it goes away). Two wrappers are `==` when they are the same object.
- **Listeners and cycles.** A callback that holds the element it is attached to makes a loop that neither Python nor the engine can see, so neither is ever freed. Hold a `weakref.ref` to the element inside the callback, as the tests do.
- **Exceptions in callbacks** are printed to stderr and do not reach the engine; the next listener still runs, as in a browser.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.

## Running the tests

```sh
cd bindings/python
sh test/run.sh                                   # the tests, then the check that every conformance case was reported
python3 -m unittest discover -s tests -v          # only the tests
```

The test builds the test double (a few hundred lines of C that stand in for the real library; it needs `cc`) and runs every test against it. Set `MARGEN_TESTDOUBLE` to use a library you built yourself. The tests also check that no object, string or callback is leaked.
