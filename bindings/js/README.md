# margen for JavaScript (Bun first, Node too)

The web platform's own APIs (`Document`, `Element`, `CSSStyleSheet`, `Event` and friends), with the same names and behaviour, for programs written in JavaScript or TypeScript on **Bun**. The package, `margen`, also has a small first part of the DOM for **Node**.

| | Bun | Node |
|---|---|---|
| How it reaches the library | `bun:ffi` calls the C functions directly | a Node-API addon (written in C) calls them |
| What it has | **the whole web API**, some 2,350 functions of 267 interfaces, with `getComputedStyle`, the geometry of elements, animations and loading | the `Window` and about 20 members of the DOM |
| Anything to compile | **no** | the addon, once (`build.sh` or `node-gyp`) |
| Works in a `bun build --compile` executable | **yes** | not applicable |
| Chosen | when running under Bun | otherwise |

Bun is a supported language; Node is not yet (see [the supported languages](../../docs/BINDINGS.md#supported-languages-decided-2026-12-21)): its backend is kept building and tested, and is not promised.

The choice is made when the library loads. `MARGEN_BACKEND=bun` or `MARGEN_BACKEND=node` overrides it (Bun can also load the addon, which the tests use to compare the two).

## Using it with Bun

```js
import { Window } from 'margen';
import { Style } from 'margen/cssstyle';

const window = new Window({
  html: '<!doctype html><style>.card { width: 50% }</style><article class=card><h1>Hello</h1></article>',
  width: 800, height: 600,
  engines: [new Style()],            // leave out for the DOM only
});
const card = window.document.querySelector('.card');
card.classList.add('active');
card.style.color = 'teal';
console.log(card.textContent, window.getComputedStyle(card).width);

card.addEventListener('click', (event) => {
  console.log(event.type, 'on', event.currentTarget.tagName);
}, { once: true });
card.click();
```

[`examples/bun`](../../examples/bun) has five programs to copy from. TypeScript finds the types in the package: every class, dictionary and enumeration of the web API has one, in the shapes of TypeScript's own `lib.dom.d.ts`.

```sh
MARGEN_LIBRARY=/path/to/libmargen.so bun app.js
bun build --compile app.js --outfile app     # one executable; give it MARGEN_LIBRARY when it runs
```

A release publishes `margen` with the engine for each platform in a second package (`@margen/margen-linux-x64`), which npm installs for you (`bun add margen`, [docs/INSTALL.md](../../docs/INSTALL.md#bun)), and the package finds it itself. For a library you built, tell the package where it is with `MARGEN_LIBRARY`, or call `load('/path/to/libmargen.so')` once before anything else. Nothing else is needed: no addon, no build step.

## Using it with Node

The code is the same for the members that Node has (`createElement`, `appendChild`, attributes, `classList`, events), but Node is not a supported language and the published package has no addon. Build the addon once from a checkout, then tell the package where it is (`MARGEN_NODE_ADDON`, or `load('/path/to/margen.node')`):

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

On Bun, the same conformance file also runs against the engine's library, `libmargen` (`../conformance/run-engine.sh`), with the second suite, which covers selectors, text, the tree, styles and the CSS object model (`test/web-conformance.mjs`), and the tests of the whole API (`test/web.test.mjs`). When a release is rehearsed, the installed npm packages run the suite in a clean machine ([docs/DISTRIBUTION.md](../../docs/DISTRIBUTION.md)). Node also runs the shared suite and its thread, promise and cost tests against `libmargen`; the rest of `test/dom.test.js` counts objects in a way that holds only for the test double.

[`../types/check.sh`](../types/check.sh) checks the types with `tsc`, on a program that uses each kind of member.

## How it works

`lib/index.js` chooses the runtime. The two share `errors.js`, `engines.js`, `css_properties.js` and `prebuilt.js` (which finds the library that a release brings).

| File | What it is |
|---|---|
| `lib/bun/web.js`, `lib/web.d.ts` | **Generated** by [`margen-bindgen`](../../crates/internal/margen-bindgen/README.md). Do not edit. One class per interface, and their types. |
| `lib/bun/abi.js` | **Generated.** The C functions, with the kind of each parameter and of the result, and the layout of each struct. A function is looked up in the library when it is first called. |
| `lib/cssstyle.js`, `cssstyle.d.ts` | **Generated.** The CSS object model alone, with the `Style` engine: `margen/cssstyle`. |
| `lib/css_properties.js`, `.d.ts` | **Generated** by [`../templates/css_properties.py`](../templates). The CSS properties as attributes: `style.backgroundColor`. |
| `lib/bun/library.js`, `runtime.js`, `window.js` | Hand-written. The calls of `bun:ffi`: strings, structs and errors; then objects, callbacks, dictionaries and unions; then the `Window`. |
| `lib/index.d.ts` | Hand-written. The types of the `Window`, the errors and the functions of the package. |
| `lib/node/dom.js`, `addon/dom_addon.c` | **Generated** from [`../templates/node`](../templates/node). The part of the DOM that Node has, as classes and as the addon's C functions. |
| `lib/node/`, `addon/` | The rest is the hand-written Node backend. `addon/napi_compat.h` declares the few Node-API functions used, for machines that have the `node` binary but not Node's headers. |
| `test/` | Tests. `testdouble_addon.c` is test-only support and is never shipped. |
| `bench/` | The per-call cost benchmark (`../bench.py`). |

Why Bun needs more than a table of functions: `bun:ffi` has no structs passed or returned by value, and the ABI passes strings as two-word structs. Strings go in as two integer arguments, which is how the platform conventions pass such a struct. For what comes back, the package hands Bun's own C compiler a few lines of C when it loads (`HELPERS` in `lib/bun/library.js`): they read a string in one call, and ask what class a node has in the hand-over of the call that returned it. This takes a few milliseconds once, needs no compiler on the machine, and works in a compiled executable. The reasoning is in `docs/DECISIONS.md` and `docs/BINDINGS.md` (sections 3 and 21).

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
| a callback or listener | a function, or an object with the method `handleEvent` |
| `throw new DOMException(...)` | an `error.name === 'InvalidCharacterError'` that is also `instanceof InvalidCharacterError` and the package's `DOMException`; `error.code` is the legacy number |
| WebIDL `TypeError` and `RangeError` | JavaScript's own |
| `Element` extends `Node` | `class Element extends Node`, so `instanceof` works and inherited members are available |
| `new Range()`, `CSS.supports('color', 'red')` | the document comes first, because there is no current page: `new Range(document)`, `CSS.supports(document, 'color', 'red')` |
| an `<a>` is an `HTMLAnchorElement` | the same: every object has the class of its own interface. `HTMLAnchorElement.downcast(node)` returns it with that type, or `null` |
| comparing two objects with `===` | the same: an object has one wrapper (on Node it has several; use `a.equals(b)`) |
| `list[0]`, `for (const node of list)`, `[...list]` | the same; `list.namedItem('q')` instead of `list.q` |

`SyntaxError` and `TimeoutError` are properties of the package; they do not hide JavaScript's own unless you destructure them into a variable of the same name.

## Rules to know

- **Any thread, and promises.** Call the API from any JavaScript thread: the engine has a thread of its own and a call is handed to it and waits for the result (a few microseconds, see [bindings/README.md](../README.md#on-and-off-the-document-thread)). Every JavaScript thread, the main one or a worker, may load the package and use documents of its own. A document cannot be shared between workers: a wrapper belongs to the thread that made it, and there is no way to pass one to another. A wrapper that JavaScript collects is released at once, by a call from its own thread, because its listeners must be freed there. Under Bun, start workers one after another: Bun itself may crash when several of them use a member for the first time at the same moment ([KI-50](../../docs/KNOWN-ISSUES.md)). Every operation has a promise variant (`await element.setAttributeAsync("a", "b")`) and `runAsync(() => ...)` runs several calls in one turn. A promise variant runs its call in a later turn of the event loop, in the order the calls were started, so timers and other promises run between them; it does not run the engine in parallel with your JavaScript (the call itself still blocks the thread while it waits). A listener runs on the thread whose call caused it. `drainReleaseQueue()` remains only for a program that queued releases itself.
- **Handles are references.** Each wrapper owns one reference to an engine object and releases it when JavaScript collects the wrapper. That happens some time after you drop the last name for it, not at once; call `global.gc()` (`node --expose-gc`) or `Bun.gc(true)` in tests that count objects.
- **Listeners and loops.** The engine keeps a listener's function alive until the listener dies, and a listener lives while its target does. A function that reaches its own target makes a loop that neither the JavaScript collector nor the engine can see, so neither is ever freed. JavaScript gives all closures made in one function the same scope object: a listener created in a function also keeps alive every variable that *any other* closure of that function mentions. Create listeners in a small function of their own, and hold the target through a `WeakRef` inside the listener, as the tests do.
- **Geometry (Bun).** In a window with `engines: [new Style(), new Layout()]`, elements have `getBoundingClientRect()`, `getClientRects()`, and an `HTMLElement` also `offsetTop`, `offsetWidth` and the rest. Without `Layout` they throw `NotSupportedError`, which says what to add ([docs/STUBS.md](../../docs/STUBS.md) lists what the engine cannot lay out yet).
- **Animations (Bun).** In a window with `engines: [new Style(), new Animations()]`, CSS animations, transitions, `element.animate()` and `getAnimations()` run on a clock that `window.advance(ms)` moves; it stands still otherwise. Keyframes have the web's shapes: a list of objects, or one object of lists. `animation.ready` and `animation.finished` are promises, settled by `advance()` and by the calls that end an animation, so do not wait for `finished` before you have advanced to the end. Without `Animations` the calls throw `NotSupportedError`, which says what to add ([docs/STUBS.md](../../docs/STUBS.md#the-animations-engine-on-the-window-2026-12-24) lists what is not there yet).
- **Loading (Bun).** In a window with `engines: [new Style(), new Load(hook)]`, your function `hook` answers for the page's style sheets, fonts and images, and `await window.loaded()` waits for them ([docs/LOADING.md](../../docs/LOADING.md)). Under Node, `Load` throws `NotSupportedError`.
- **Exceptions in callbacks** are reported through `setCallbackErrorHandler(fn)` (default: `console.error`) and do not reach the engine; the next listener still runs, as in a browser.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.

## What a call costs in Bun

Nanoseconds for one call on the real engine without the hand-over to its thread (GitHub-hosted runner, AMD EPYC 9V74, Bun 1.1.38, 2026-12-24; now is commit `fbeb137e4`, before is `6e9ad648e`). The engine's own work, which C pays too, is in the first column:

| Call | In C | Bun now | Bun before |
|---|---:|---:|---:|
| `node.nodeType` | 9 | 29 | 43 |
| `element.tagName` | 45 | 110 | 301 |
| `element.getAttribute("class")` | 129 | 336 | 705 |
| `element.setAttribute("title", "hello, world")` | 133 | 269 | 489 |
| `element.firstChild` | 18 | 101 | 157 |
| `document.querySelector("p")` | 103 | 308 | 526 |
| `document.createElement("p")` | 97 | 927 | 1,507 |
| an event with one listener | 111 | 618 | 1,059 |

In your program the hand-over comes on top of every call: 4 to 9 microseconds on that machine. There is no `batch` in JavaScript, so prefer one call that does much (`innerHTML`, `querySelectorAll`) to many small ones. Making an element took four hand-overs and now takes two, one to make it and one to release it after a garbage collection: 8 microseconds instead of 22. All the measurements, and where the time goes, are in [bindings/README.md](../README.md#cost-of-a-call).

## Running the tests

```sh
sh test/run.sh          # both runtimes that are installed
sh test/run.sh node
sh test/run.sh bun
```

The script builds the test double (a few hundred lines of C that stand in for the real library; it needs `cc`), and for Node the addon and the test-only addon, then runs the tests and checks the conformance report. The tests also check that no object or string is leaked.

`sh bench/bench.sh` prints what a call costs on each runtime ([`../bench.py`](../bench.py) runs every language).
