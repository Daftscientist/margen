# margen for Python

Python bindings for Margen's web APIs: the same `Document`, `Element`, `EventTarget`, `Event` and friends that a web page's script has, with the same names and behaviour, called from Python.

Status: **the whole web API**, tested against the engine's library, `libmargen`. `margen-bindgen` writes the package from the same WebIDL as the Rust, C and C++ ones, so it has every interface, member, dictionary, enumeration and callback that they have (some 2,350 functions of 267 interfaces); [`../parity/check.py`](../parity) fails the build when one is missing. On the engine it runs the two shared [conformance suites](../conformance/README.md), its own tests of the whole API, of threads and of asyncio, all with `PYTHONMALLOC=malloc`, and it replays every call of the web-platform-tests pages ([`tests/replay`](tests/replay/replay.py), [how](../../docs/TESTING.md#one-test-suite-five-languages), [counts](../../README.md#one-test-suite-five-languages)), with the result that the page got, apart from the differences that are listed with their reasons. Against the C test double in `../testdouble` it runs its tests on Python 3.12 and on the free-threaded 3.13t, and under AddressSanitizer. What is left is in [STUBS.md](../../docs/STUBS.md#bindings-on-the-real-engine-2026-12-22). A release packs it as the wheel `margen-engine`, with the library and the compiled module inside (`pip install margen-engine`, [docs/INSTALL.md](../../docs/INSTALL.md)); nothing is published yet.

## How it works

The package loads Margen's shared library and calls its C functions (the ABI is described in `docs/BINDINGS.md`). It can do that in two ways, with the same results:

- **Through a compiled module**, `margen._native`, for the members that programs call most: those whose arguments and results are strings, numbers, booleans and objects of the engine. A call costs tens of nanoseconds. Build it with `sh native/build.sh`, which needs a C compiler and Python's headers (`python3-dev`). One build serves CPython 3.10 and later.
- **Through `ctypes`**, for every other member, and for all of them where the module is absent: on free-threaded Python, on Python 3.9, or because nobody built it. Nothing needs compiling, and a call costs a microsecond or more.

You do not choose: the package uses the module when it finds it. `MARGEN_NATIVE=0` leaves it out and `MARGEN_NATIVE=1` insists on it, for tests.

| File | What it is |
|---|---|
| `src/margen/web.py`, `web.pyi` | **Generated** by [`margen-bindgen`](../../crates/internal/margen-bindgen/README.md). Do not edit. One class per interface, and their types. |
| `src/margen/_web_abi.py` | **Generated.** The C functions and structs, as `ctypes` needs them. A function is looked up in the library when it is first called. |
| `native/members.h`, `classes.h` | **Generated.** The compiled members: one C function each, for the plain case. Anything else goes to the function of `web.py` that it stands in for. |
| `native/native.c`, `build.sh` | Hand-written. What the compiled members share (objects and their identity, strings, errors, the interpreter lock), and the script that builds the module. |
| `src/margen/_css_properties.py`, `.pyi` | **Generated** by [`../templates/css_properties.py`](../templates). The CSS properties as attributes: `style.background_color`. |
| `src/margen/_runtime.py` | Hand-written. Loads the library, checks the ABI version, converts strings, owns handles, keeps callbacks alive. |
| `src/margen/window.py`, `cssstyle.py`, `boxlayout.py` | Hand-written. The `Window`, and the engines it runs. |
| `src/margen/errors.py` | Hand-written. One exception class per `DOMException` name. |

## Using it

```python
from margen import Window
from margen.cssstyle import Style

window = Window(
    html="<!doctype html><style>.card { width: 50% }</style><article class=card><h1>Hello</h1></article>",
    width=800, height=600,
    engines=[Style()],              # leave out for the DOM only
)
card = window.document.query_selector(".card")
card.class_list.add("active")
card.style.color = "teal"
print(card.text_content, window.get_computed_style(card).width)

def on_click(event):
    print(event.type, "on", event.current_target)

card.add_event_listener("click", on_click, {"once": True})
card.click()
```

[`examples/python`](../../examples/python) has five programs to copy from. A released wheel carries the library and finds it itself (none is published yet). For a library you built, point `MARGEN_LIBRARY` at it, or call `margen.load("/path/to/libmargen.so")` once at the start.

### How the web platform maps to Python

| Web platform | Python |
|---|---|
| `element.appendChild(node)` | `element.append_child(node)`: methods and properties in `snake_case` |
| `element.id = "x"` | `element.id = "x"`: attributes are properties |
| `link.as` | `link.as_`: a name that is a Python keyword gets a trailing underscore |
| `node.firstChild` is `null` | `node.first_child is None` |
| `DOMString` | `str` (UTF-8 across the boundary; lone surrogates become U+FFFD) |
| `add(DOMString... tokens)` | `add(*tokens)` |
| an options dictionary at the end of a call | keyword arguments: `Event("input", bubbles=True)`, `observer.observe(node, child_list=True)` |
| any other dictionary, such as one in a union | a `dict`, or the class of its name, which is one: `{"once": True}` |
| a union such as `(AddEventListenerOptions or boolean)` | pass either type |
| an enumeration | its web string: `element.attach_shadow(mode="open")` |
| a callback or listener | a Python callable, or an object with the method `handle_event` |
| `element.children[0]`, `for (const child of element.children)` | the same: a list of the DOM is a Python sequence |
| `element.dataset.status` | `element.dataset["status"]` |
| `new Range()`, `CSS.supports("color", "red")` | the document comes first, because there is no current page: `Range(document)`, `CSS.supports(document, "color", "red")` |
| `throw new DOMException(...)` | `raise margen.InvalidCharacterError` and the other classes in `margen.errors`, all `margen.DOMException` |
| `Element` extends `Node` | `class Element(Node)`, so `isinstance` works and inherited methods are available |
| an `<a>` is an `HTMLAnchorElement` | the same: every object has the class of its own interface, and `margen.HTMLAnchorElement.downcast(node)` tells a type checker so (or gives `None`) |

`SyntaxError` and `TimeoutError` are `DOMSyntaxError` and `DOMTimeoutError`, so they do not hide Python's own. The web's `TypeError` and `RangeError` are also Python's `TypeError` and `ValueError`.

## Rules to know

- **Any thread, and asyncio.** Call the API from any thread. On the engine's own thread a call is direct; from any other it is handed to that thread and waits for the result, with the GIL released while it waits, so other Python threads run meanwhile. A listener runs on the thread whose call caused it, a failing call reads its own error, and a wrapper dropped on any thread releases at once. A wrapper that only the cycle collector can free (one in a reference cycle) is released by the next call into the library instead, so that a collection never waits for the engine. Every operation has an `_async` coroutine (`await element.append_child_async(child)`): the call runs on one worker thread, in the order the calls were started, and the event loop keeps running while it waits. `await margen.run_async(function)` runs a whole function that way, and `window.batch(function)` runs one on the engine's thread, where every call is direct ([what that saves](#what-a-call-costs)). `margen.drain_release_queue()` remains only for a program that queued releases itself with `margen_release_later`.
- **Handles are references.** Each wrapper owns one reference to a Margen object and releases it when Python collects the wrapper (in CPython, as soon as the last name for it goes away). An object has one wrapper at a time, so `is` tells whether two values are the same object.
- **Listeners and cycles.** A callback that holds the element it is attached to makes a loop that neither Python nor the engine can see, so neither is ever freed. Hold a `weakref.ref` to the element inside the callback, as the tests do.
- **Geometry.** In a window with `engines=[margen.Style(), margen.Layout()]`, elements have `get_bounding_client_rect()`, `get_client_rects()`, and an `HTMLElement` also `offset_top`, `offset_width` and the rest. Without `Layout` they raise `NotSupportedError`, which says what to add ([docs/STUBS.md](../../docs/STUBS.md) lists what the engine cannot lay out yet).
- **Animations.** In a window with `engines=[margen.Style(), margen.Animations()]`, CSS animations, transitions, `element.animate()` and `get_animations()` run on a clock that `window.advance(milliseconds)` moves; it stands still otherwise. Keyframes are a list of dictionaries, or one dictionary of lists, with property names in either spelling (`margin-left`, `margin_left`). `animation.ready` and `animation.finished` are futures: `await` them in asyncio, or ask with `done()`. They are settled by `advance()` and by the calls that end an animation. Without `Animations` the calls raise `NotSupportedError`, which says what to add ([docs/STUBS.md](../../docs/STUBS.md#the-animations-engine-on-the-window-2026-12-24) lists what is not there yet).
- **Loading.** In a window with `engines=[margen.Style(), margen.Load(hook)]`, your function `hook` answers for the page's style sheets, fonts and images, and `window.loaded()` (or `await window.loaded_async()`) waits for them ([docs/LOADING.md](../../docs/LOADING.md)).
- **Exceptions in callbacks** go to `sys.unraisablehook`, which prints them to stderr, and do not reach the engine; the next listener still runs, as in a browser.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.

## What a call costs

Nanoseconds for one call inside `window.batch`, on the real engine (GitHub-hosted runner, AMD EPYC 9V74, CPython 3.12.3, 2026-12-24; now is commit `fbeb137e4`, before is `6e9ad648e`). The engine's own work, which C pays too, is in the first column:

| Call | In C | Python now | Python before |
|---|---:|---:|---:|
| `node.node_type` | 9 | 30 | 219 |
| `element.tag_name` | 45 | 66 | 1,135 |
| `element.get_attribute("class")` | 129 | 173 | 2,163 |
| `element.set_attribute("title", "hello, world")` | 133 | 178 | 1,608 |
| `element.first_child` | 18 | 59 | 971 |
| `document.query_selector("p")` | 103 | 173 | 2,130 |
| `document.create_element("p")` | 97 | 399 | 6,850 |
| an event with one listener | 111 | 224 | 2,940 |

Without the compiled module, a call costs what it did before. Outside a batch, each call also waits for the engine's thread: 4 to 9 microseconds on that machine. So put a loop of many calls in a batch. All the measurements, and how to repeat them, are in [bindings/README.md](../README.md#cost-of-a-call).

## Running the tests

```sh
cd bindings/python
sh test/run.sh                                   # the tests, then the check that every conformance case was reported
python3 -m unittest discover -s tests -v          # only the tests
MARGEN_LIBRARY=/path/to/libmargen.so python3 -m unittest discover -s tests -p test_web.py     # the whole API, on the engine
```

`test/run.sh` runs the tests twice, with the compiled module and through `ctypes` alone, where Python's headers are installed. The engine job of the Bindings workflow does the same against the engine. The replay of the web-platform-tests in CI goes through `ctypes`; the compiled module was replayed by hand on 2026-12-24, on 1,720 pages: 2,573,182 calls, and none with a result that is not already listed as different.

The test builds the test double (a few hundred lines of C that stand in for the real library; it needs `cc`) and runs every test against it. Set `MARGEN_TESTDOUBLE` to use a library you built yourself. The tests also check that no object, string or callback is leaked.
