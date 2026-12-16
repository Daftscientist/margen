# margen for Node

Node bindings for Margen's web APIs: the same `Document`, `Element`, `EventTarget`, `Event` and friends that a web page's script has, with the same names and behaviour, called from Node.

Status: **tested** against the C test double in `../testdouble` (Node 18). Not yet run against the real library, which is still being built. Building with `node-gyp` (`binding.gyp`) is written but untested; `build.sh` is the tested path.

## How it works

A small C addon (Node-API, so one build works with every Node version from 18) calls Margen's C functions (the ABI is described in [docs/BINDINGS.md](../../docs/BINDINGS.md)); JavaScript classes sit on top of it.

| File | What it is |
|---|---|
| `addon/addon.c`, `addon/node_runtime.[ch]` | Hand-written. The addon's entry point; strings, handles, errors and callbacks between JavaScript and C. |
| `addon/dom_addon.c` | **Generated** from the templates in [`../templates/node`](../templates/node). Do not edit. One Node-API function per C function. |
| `addon/napi_compat.h` | Declares the few Node-API functions the addon uses, for machines that have the `node` binary but not Node's headers. With the headers (node-gyp installs them) the real `node_api.h` is used and this file does nothing. |
| `lib/runtime.js`, `lib/errors.js`, `lib/index.js` | Hand-written. Loads the addon, the base class of every wrapper, one error class per `DOMException` name. |
| `lib/dom.js` | **Generated** from the same templates. Do not edit. One class per interface. |
| `test/` | Tests, run against the test double. `testdouble_addon.c` is test-only support and is never shipped. |

## Building

```sh
# against the real library
MARGEN_INCLUDE_DIR=/path/to/include MARGEN_LIB_DIR=/path/to/lib ./build.sh
# or with node-gyp
MARGEN_INCLUDE_DIR=... MARGEN_LIB_DIR=... npx node-gyp rebuild
```

`build.sh` needs only a C compiler. It writes `build/margen.node`. The library itself is linked in, with an rpath, so Node finds it without `LD_LIBRARY_PATH`. Point `MARGEN_NODE_ADDON` at the addon, or call `margen.load("/path/to/margen.node")` once at the start.

## Using it

```js
const margen = require('margen');

const document = new margen.Document();
const div = document.createElement('div');
div.classList.add('card', 'wide');
div.id = 'main';
document.appendChild(div);

div.addEventListener('click', (event) => {
  console.log(event.type, 'on', event.currentTarget);
}, { once: true });
div.dispatchEvent(new margen.Event(document, 'click'));
```

### How the web platform maps to JavaScript

There is almost nothing to learn: names are the web platform's.

| Web platform | Node |
|---|---|
| `element.appendChild(node)` | the same |
| `element.id = "x"` | the same: attributes are accessor properties |
| `node.firstChild` is `null` | `node.firstChild === null` |
| `DOMString` | string (UTF-8 across the boundary; any value is converted to text like a browser does, a lone surrogate becomes U+FFFD) |
| `add(DOMString... tokens)` | `add(...tokens)` |
| a dictionary such as `EventInit` | a plain object: `{ bubbles: true }`; members left out take the IDL default |
| a union such as `(AddEventListenerOptions or boolean)` | pass either |
| a callback or listener | a function, or `new margen.EventListener(fn)` |
| `throw new DOMException(...)` | an `error.name === 'InvalidCharacterError'` that is also `instanceof margen.InvalidCharacterError` and `margen.DomException`; `error.code` is the legacy number |
| WebIDL `TypeError` and `RangeError` | JavaScript's own |
| `Element` extends `Node` | `class Element extends Node`, so `instanceof` works and inherited members are available |
| `dyn_into` / casting down | `margen.Element.downcast(node)` returns an `Element` or `null` |
| comparing two objects with `===` | two wrappers of one engine object are different JavaScript objects; use `a.equals(b)` |

`SyntaxError` and `TimeoutError` are properties of the package (`margen.SyntaxError`); they do not hide JavaScript's own unless you destructure them into a variable of the same name.

## Rules to know

- **One thread.** The thread that loads the addon is the document thread. Call the API only from it; loading the addon on a second thread (a worker) throws. A handle collected on another thread is not released at once but queued; call `margen.drainReleaseQueue()` from your main loop to run the queue.
- **Handles are references.** Each wrapper owns one reference to an engine object and releases it when JavaScript collects the wrapper. That happens some time after you drop the last name for it, not at once; call `global.gc()` (with `node --expose-gc`) in tests that count objects.
- **Listeners and loops.** The engine keeps a listener's function alive until the listener dies, and a listener lives while its target does. A function that reaches its own target makes a loop that neither the JavaScript collector nor the engine can see, so neither is ever freed. Beware that JavaScript gives all closures made in one function the same scope object: a listener created in a function also keeps alive every variable that *any other* closure of that function mentions. Create listeners in a small function of their own, and hold the target through a `WeakRef` inside the listener, as the tests do.
- **Exceptions in callbacks** are reported through `margen.setCallbackErrorHandler(fn)` (default: `console.error`) and do not reach the engine; the next listener still runs, as in a browser.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.

## Running the tests

```sh
cd bindings/node
sh test/run.sh
```

The script builds the test double (a few hundred lines of C that stand in for the real library; it needs `cc`), the addon and the test-only addon, then runs `node --expose-gc --test`. The tests also check that no object or string is leaked.
