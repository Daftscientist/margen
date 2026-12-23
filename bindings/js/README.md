# margen for JavaScript (Bun first, Node too)

The web platform's own APIs (`Document`, `Element`, `EventTarget`, `Event` and friends), with the same names and behaviour, for programs written in JavaScript on **Bun** or **Node**. One npm package, `margen`; the same classes on both.

| | Bun | Node |
|---|---|---|
| How it reaches the library | `bun:ffi` calls the C functions directly | a Node-API addon (written in C) calls them |
| Anything to compile | **no** | the addon, once (`build.sh` or `node-gyp`) |
| Works in a `bun build --compile` executable | **yes** | not applicable |
| Chosen | when running under Bun | otherwise |

Bun is a supported language; Node is not yet (see [the supported languages](../../docs/BINDINGS.md#supported-languages-decided-2026-12-21)): its backend is kept building and tested, and is not promised.

The choice is made when the library loads. `MARGEN_BACKEND=bun` or `MARGEN_BACKEND=node` overrides it (Bun can also load the addon, which the tests use to compare the two).

## Using it with Bun

```js
import { Document, Event } from 'margen';

const document = new Document();
const div = document.createElement('div');
div.classList.add('card', 'wide');
div.id = 'main';
document.appendChild(div);

div.addEventListener('click', (event) => {
  console.log(event.type, 'on', event.currentTarget);
}, { once: true });
div.dispatchEvent(new Event(document, 'click'));
```

```sh
MARGEN_LIBRARY=/path/to/libmargen.so bun app.js
bun build --compile app.js --outfile app     # one executable; give it MARGEN_LIBRARY when it runs
```

A release publishes `margen` with the engine for each platform in a second package (`@margen/margen-linux-x64`), which npm installs for you (`bun add margen`, [docs/INSTALL.md](../../docs/INSTALL.md#bun)), and the package finds it itself. For a library you built, tell the package where it is with `MARGEN_LIBRARY`, or call `load('/path/to/libmargen.so')` once before anything else. Nothing else is needed: no addon, no build step.

## Using it with Node

The same code works, but Node is not a supported language and the published package has no addon. Build the addon once from a checkout, then tell the package where it is (`MARGEN_NODE_ADDON`, or `load('/path/to/margen.node')`):

```sh
# against the real library
MARGEN_INCLUDE_DIR=/path/to/include MARGEN_LIB_DIR=/path/to/lib ./build.sh
# or with node-gyp
MARGEN_INCLUDE_DIR=... MARGEN_LIB_DIR=... npx node-gyp rebuild

MARGEN_NODE_ADDON=build/margen.node node app.js
```

`build.sh` needs only a C compiler and writes `build/margen.node`; the library is linked in with an rpath, so Node finds it without `LD_LIBRARY_PATH`. `npm install` builds the addon for Node and does nothing under Bun (`MARGEN_SKIP_ADDON=1` skips it as well).

## Tested

Run against the C test double (`../testdouble`) on every push, in the workflow `.github/workflows/bindings.yml`:

- the **shared conformance suite** (`../conformance`, 34 cases) on **Node 20 with the addon** and on **Bun (latest) with `bun:ffi`**: the same file, `test/conformance.mjs`, runs on both;
- the package's own tests: `test/dom.test.js` on Node, and `test/bun.test.mjs` on Bun (backend selection, the error classes, and a `bun build --compile` program that runs).

On Bun, the same conformance file also runs against the engine's library, `libmargen` (`../conformance/run-engine.sh`), and against the installed npm packages in a clean machine when a release is rehearsed ([docs/DISTRIBUTION.md](../../docs/DISTRIBUTION.md)). Node also runs the shared suite and its thread, promise and cost tests against `libmargen`; the rest of `test/dom.test.js` counts objects in a way that holds only for the test double.

## How it works

| File | What it is |
|---|---|
| `lib/dom.js` | **Generated** from [`../templates/node`](../templates/node). Do not edit. One class per interface; the same file for both backends. |
| `lib/backends/dom_ffi.js` | **Generated** from [`../templates/bun`](../templates/bun). Do not edit. One line per C function: the kind of each parameter and of the result. |
| `lib/backends/bun.js` | Hand-written. Reads that table and calls the library with `bun:ffi`: strings, handles, errors, callbacks, dictionaries and unions. |
| `lib/backends/node.js`, `addon/` | The Node backend. `addon/addon.c` and `addon/node_runtime.[ch]` are hand-written; `addon/dom_addon.c` is **generated** (templates `node/addon.*`). `addon/napi_compat.h` declares the few Node-API functions used, for machines that have the `node` binary but not Node's headers. |
| `lib/backends/index.js` | Chooses the backend. |
| `lib/runtime.js`, `lib/errors.js`, `lib/index.js` | Hand-written. Loading, the base class of every wrapper, one error class per `DOMException` name. |
| `test/` | Tests. `testdouble_addon.c` is test-only support and is never shipped. |
| `bench/` | The per-call cost benchmark (`../bench.py`). |

Why Bun needs a little more than a table of functions: `bun:ffi` has no structs passed or returned by value, and the ABI passes strings as two-word structs. Strings go in as two integer arguments, which is how the platform conventions pass such a struct, and a string coming back is read as its address plus its length from `margen_last_string_length()`. The reasoning is in `docs/DECISIONS.md` and `docs/BINDINGS.md` (sections 3 and 21).

## How the web platform maps to JavaScript

There is almost nothing to learn: names are the web platform's.

| Web platform | JavaScript |
|---|---|
| `element.appendChild(node)` | the same |
| `element.id = "x"` | the same: attributes are accessor properties |
| `node.firstChild` is `null` | `node.firstChild === null` |
| `DOMString` | string (UTF-8 across the boundary; any value is converted to text like a browser does, a lone surrogate becomes U+FFFD) |
| `add(DOMString... tokens)` | `add(...tokens)` |
| a dictionary such as `EventInit` | a plain object: `{ bubbles: true }`; members left out take the IDL default |
| a union such as `(AddEventListenerOptions or boolean)` | pass either |
| a callback or listener | a function, or `new EventListener(fn)` |
| `throw new DOMException(...)` | an `error.name === 'InvalidCharacterError'` that is also `instanceof InvalidCharacterError` and `DomException`; `error.code` is the legacy number |
| WebIDL `TypeError` and `RangeError` | JavaScript's own |
| `Element` extends `Node` | `class Element extends Node`, so `instanceof` works and inherited members are available |
| `dyn_into` / casting down | `Element.downcast(node)` returns an `Element` or `null` |
| comparing two objects with `===` | two wrappers of one engine object are different JavaScript objects; use `a.equals(b)` |

`SyntaxError` and `TimeoutError` are properties of the package; they do not hide JavaScript's own unless you destructure them into a variable of the same name.

## Rules to know

- **Any thread, and promises.** Call the API from any JavaScript thread: the engine has a thread of its own and a call is handed to it and waits for the result (a few microseconds, see [bindings/README.md](../README.md#on-and-off-the-document-thread)). Every JavaScript thread, the main one or a worker, may load the package and use documents of its own. A document cannot be shared between workers: a wrapper belongs to the thread that made it, and there is no way to pass one to another. A wrapper that JavaScript collects is released at once. Every operation has a promise variant (`await element.setAttributeAsync("a", "b")`) and `runAsync(() => ...)` runs several calls in one turn. A promise variant runs its call in a later turn of the event loop, in the order the calls were started, so timers and other promises run between them; it does not run the engine in parallel with your JavaScript (the call itself still blocks the thread while it waits). A listener runs on the thread whose call caused it. `drainReleaseQueue()` remains only for a program that queued releases itself.
- **Handles are references.** Each wrapper owns one reference to an engine object and releases it when JavaScript collects the wrapper. That happens some time after you drop the last name for it, not at once; call `global.gc()` (`node --expose-gc`) or `Bun.gc(true)` in tests that count objects.
- **Listeners and loops.** The engine keeps a listener's function alive until the listener dies, and a listener lives while its target does. A function that reaches its own target makes a loop that neither the JavaScript collector nor the engine can see, so neither is ever freed. JavaScript gives all closures made in one function the same scope object: a listener created in a function also keeps alive every variable that *any other* closure of that function mentions. Create listeners in a small function of their own, and hold the target through a `WeakRef` inside the listener, as the tests do.
- **Geometry (Bun).** In a window with `engines: [new Style(), new Layout()]`, elements have `getBoundingClientRect()`, `getClientRects()`, and an `HTMLElement` also `offsetTop`, `offsetWidth` and the rest. Without `Layout` they throw `NotSupportedError`, which says what to add ([docs/STUBS.md](../../docs/STUBS.md) lists what the engine cannot lay out yet).
- **Exceptions in callbacks** are reported through `setCallbackErrorHandler(fn)` (default: `console.error`) and do not reach the engine; the next listener still runs, as in a browser.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.

## Running the tests

```sh
sh test/run.sh          # both runtimes that are installed
sh test/run.sh node
sh test/run.sh bun
```

The script builds the test double (a few hundred lines of C that stand in for the real library; it needs `cc`), and for Node the addon and the test-only addon, then runs the tests and checks the conformance report. The tests also check that no object or string is leaked.

`sh bench/bench.sh` prints what a call costs on each runtime ([`../bench.py`](../bench.py) runs every language).
