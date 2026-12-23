# Script tests of the DOM and HTML: what "another answer" means

Groups 300 to 346 of the [conformance gap list](../conformance-gaps.md#script-tests-of-the-dom-and-html). Opened by the package `script-gaps-dom` on 2026-12-23.

The [script tests](../../TESTING.md#running-a-page-under-bun) are sorted by the message of the failure. The largest cause, "The engine gave another answer than the test expects", does not say what to do. This page does, for `dom/`, `html/syntax/`, `html/dom/`, `html/semantics/`, `domparsing/` and `shadow-dom/`: every such failure is in one group, and each group has one owner.

## The groups

The first number is `main` before the package, the second is after it. "Days left" is a guess at the work to finish the group; "-" means that there is nothing to do here.

<!-- script-groups:begin -->
| Group | What | Whose | Failed before | Tests failing | Days left |
|---|---|---|---|---|---|
| [300](#300) | A window's document did not count as active: focus, popovers, forms | engine | 301 | 52 | 1 |
| [301](#301) | The window's document has WebCore's bare settings: no date, time, colour, month and week inputs | engine | 708 | 705 | 0.5 |
| [302](#302) | `popover="hint"` is switched off | engine | 2,100 | 772 | 0.2 |
| [303](#303) | `<template shadowrootmode>` in a window's HTML makes no shadow tree | engine | 58 | 50 | 0.2 |
| [304](#304) | Tasks and microtasks of the engine do not run: `toggle`, `slotchange`, transient observers | C interface | 57 | 60 | 2 |
| [305](#305) | Single defects | engine | 43 | 14 | 2 |
| [306](#306) | A click activates more than one element of its path | engine | 121 | 51 | 1 |
| [310](#310) | Event handlers, the window as an event target, `window.event` | test layer | 48 | 5 | 0.5 |
| [311](#311) | Names and conversions of JavaScript bindings | test layer | 374 | 4 | 0.5 |
| [312](#312) | Limits of the layer: lone surrogates, other realms, page variants | test layer | 20 | 20 | - |
| [321](#321) | `event.composedPath()` | C interface | 24 | 24 | 0.5 |
| [322](#322) | `document.someName` | C interface | 42 | 42 | 0.5 |
| [323](#323) | Event classes and `createEvent()` for them | C interface | 19 | 9 | 1 |
| [324](#324) | `FormData` to read, element reflection of ARIA, `HTMLDialogElement` and other members | C interface | 48 | 46 | 2 |
| [330](#330) | Elements Margen leaves out: media, frames, plug-ins, `<canvas>`, `<marquee>`; the source of scripts | left out on purpose | 1,816 | 1,812 | - |
| [331](#331) | Loading and running: images, style sheets, scripts, cookies, navigation | left out on purpose | 312 | 295 | - |
| [332](#332) | Needs layout or rendering | layout | 206 | 211 | - |
| [333](#333) | Needs simulated keys and mouse, or WPT's server | test layer | 2 | 2 | - |
| [334](#334) | Decoding bytes, and parsing with scripts switched on | left out on purpose | 18 | 18 | - |
| [335](#335) | Events of devices, messages, storage and touch | left out on purpose | 22 | 22 | - |
| [340](#340) | ARIA attributes reflected as enumerations | not in WebKit 2.54.3 | 1,180 | 1,160 | - |
| [341](#341) | Customizable `<select>` | not in WebKit 2.54.3 | 101 | 96 | - |
| [342](#342) | Drafts: reference targets, interest invokers, heading offsets, reading flow, focus groups | not in WebKit 2.54.3 | 297 | 194 | - |
| [343](#343) | Streaming and positional HTML insertion | not in WebKit 2.54.3 | 28 | 28 | - |
| [344](#344) | Observables | not in WebKit 2.54.3 | 5 | 5 | - |
| [345](#345) | Smaller features and newer text of the standard | not in WebKit 2.54.3 | 126 | 125 | - |
| [346](#346) | Attributes of processing instructions | not in WebKit 2.54.3 | 1 | 1 | - |
| | **All** | | **8,077** | **5,823** | |
<!-- script-groups:end -->

"Whose" says who can make the tests pass:

- **engine**: WebKit's C++ in the crates, or how `margen` sets it up.
- **test layer**: [`scripts/verify/wpt-bun`](../../../scripts/verify/wpt-bun), which does the work of a browser's JavaScript bindings under Bun.
- **C interface**: the engine can do it and `libmargen` has no function for it. The layer does not imitate these ([DECISIONS.md](../../DECISIONS.md#2026-12-23-what-the-script-test-layer-supplies-and-what-it-leaves-failing)).
- **layout**: needs a window that lays out its document.
- **left out on purpose**: [ARCHITECTURE.md](../../ARCHITECTURE.md) or [STUBS.md](../../STUBS.md) says that Margen does not do it.
- **not in WebKit 2.54.3**: WebKit does not have the feature, or an older version of it.

A failure is assigned by its page, its name and its message, with the rules in [`script-groups.py`](../../../scripts/verify/wpt-bun/script-groups.py). The rules were written after reading the pages and the code behind them. A new failure on a known page lands in that page's group, so read it before you believe the group. To count again, take `wpt/bun-pages.jsonl` from the artifact `script-test-results` of an [engine run](../../../.github/workflows/engine.yml):

```sh
python3 scripts/verify/wpt-bun/script-groups.py RESULT/wpt/bun-pages.jsonl             # the table
python3 scripts/verify/wpt-bun/script-groups.py RESULT/wpt/bun-pages.jsonl --list 305  # the tests of a group
```

Failures with another cause ("Not in the C interface", "Switched off by a setting" and so on) are not here; they are counted in [`script-causes.tsv`](../../../tests/wpt/script-causes.tsv).

## Defects of the engine

### 300

**A window's document did not count as active.** It has no browser behind it, and WebKit took that for a page in the background: `focus()`, popovers, `invalid` events and form submission did nothing. `Document::isTopLevelWithoutHost()` now says that it is a page of its own ([DECISIONS.md](../../DECISIONS.md#2026-12-23-a-document-without-a-browser-acts-as-a-top-level-page)). The same work fixed command events, labels, `<select>` reset and validity, and the named items of forms.

What is left: `button-type.html` reads a `commandfor` property that no draft has any more, and two popover tests need the Fullscreen API, which is left out.

### 301

**The window's document has WebCore's bare settings.** `Settings::create()` leaves date, time, colour, month and week inputs, `<datalist>` and form validation messages off; WebKitGTK turns them on. Such an input behaves as a text input. The fix is a short list of settings in `crates/margen/shim/window.cpp`, which is another package's file, so it is in the patch of this package ([Result](#result)).

### 302

**`popover="hint"` is a setting that WebKit has off.** The feature is complete in WebKit 2.54.3 and in the standard. The same patch turns it on.

### 303

**`<template shadowrootmode>` in the HTML given to a `Window` stays a template.** The window parses its HTML without the policy that a page has. The same patch passes it. Many tests of shadow trees fail only because their page is written that way.

### 305

**Single defects**, each with its own cause. Fixed: white space in `<meta http-equiv=content-language>`, `[id=""]` in selectors, `dir=auto` through slots, `dataset` beside attributes with a namespace, `importNode()` of a doctype, and comments and processing instructions inside a doctype's brackets.

### 306

**A click activates more than one element of its path.** The standard picks the nearest element that has an activation behaviour, and only that one acts. WebKit lets every element on the way up look at the event. A checkbox around a submit button is therefore ticked as well. About 18 of the tests are this; the rest also need a link to navigate or the `toggle` task of [group 304](#304). The change is in `EventDispatcher.cpp` and in the default event handler of every element that acts on a click, so it needs its own package and a check against the LayoutTests.

## The test layer

### 310

**Event handlers and the window as an event target.** The layer now has handler attributes and properties (`onclick`), the window at the end of an event's path, `window.event`, and errors in listeners reported to `window.onerror`. What is left are events on objects of Bun, such as `AbortSignal`, and the browser's own `DOMContentLoaded`.

### 311

**Names and conversions.** Names of `dataset`, forms, collections and attribute maps, `null` and `undefined` for strings, `[PutForwards]`, the length of methods, required dictionary members.

### 312

**Limits of the layer.** Strings cross the C interface as UTF-8, which cannot hold half of a surrogate pair. Objects of another realm need a frame. A page with variants (`?mode=closed`) is opened once, without its query.

### 333

**Needs simulated input or WPT's server.** `testdriver.js` sends real keys and clicks, and a few pages are filled in by the server.

## Not in the C interface

These are for the package that completes the C interface.

### 304

**Tasks and microtasks of the engine do not run.** WebKit queues the `toggle` and `slotchange` events and the delivery of mutation records on its run loop, and `libmargen` has no function that runs it. A call such as `margen_window_run_tasks()` would fix this group, and every program that waits for these events. The layer delivers mutation records itself, with `takeRecords()`.

### 321

**`event.composedPath()`.** The interface has no function for it because it returns a list of event targets.

### 322

**`document.someName`**, the named properties of a document. The engine has `HTMLDocument::namedItem`.

### 323

**Classes of events.** `Event`, `ToggleEvent`, `SubmitEvent` and `FormDataEvent` have constructors in `libmargen`. `UIEvent`, `MouseEvent`, `WheelEvent`, `KeyboardEvent` and `TouchEvent` do not.

### 324

**Single members:** reading the entries of a `FormData`, `HTMLDialogElement.open`, lists of elements of ARIA attributes, `files` of an input, `relList` and `dataset` of SVG and MathML elements.

## Layout

### 332

**`innerText`, scrolling and focus that depend on boxes.** A `Window` has no layout, so `innerText` is `textContent`, as the standard says for an element that is not rendered, and an element with `display: none` can have the focus. These pass when a window lays out its document.

## Left out on purpose

### 330

**Elements Margen does not create:** `<iframe>`, `<object>`, `<embed>`, `<video>`, `<audio>`, `<track>`, `<frame>`, `<frameset>`, `<marquee>`, `<param>` and the size of `<canvas>`; and `src` of `<script>`. Nearly all are checks of attributes in `html/dom/reflection-*.html`.

### 331

**Loading and running.** Images have no size because nothing loads them; style sheets, scripts, cookies and navigation belong to the program.

### 334

**Decoding bytes, and `<noscript>`.** A window takes text, so `<meta charset>` changes nothing. The parser reads `<noscript>` as with scripts off.

### 335

**Events of devices, messages, storage and touch.** `createEvent("StorageEvent")` and others: their classes belong to browser features that are not built.

## Not in WebKit 2.54.3

### 340

**ARIA attributes as enumerations.** A draft: `ariaChecked` returns only known values. WebKit reflects them as plain strings, as `aria-attribute-reflection.html` expects, and that page passes. A browser cannot pass both.

### 341

**Customizable `<select>`.** WebKit has a part of it behind a setting.

### 342

**Drafts:** reference targets, interest invokers, heading offsets, reading flow, focus groups, `Range.expand()` at shadow hosts, menu elements and partial updates of a document.

### 343

**Streaming and positional HTML insertion** (`streamAppendHTML()`, `afterHTML()`).

### 344

**Observables** (`target.when()`).

### 345

**Smaller features and newer text of the standard:** `hreflang` and `type` of `<area>`, more values of `link.as`, the `v` flag of `pattern`, addresses with international domains in `type=email`, `defaultIndeterminate`, `shadowrootadoptedstylesheets`, and members that the standard removed and WebKit keeps (`document.xmlEncoding`).

### 346

**Attributes of processing instructions** (`getAttribute()` and the rest). New in the DOM standard. One test is here; the page's other failures are counted as "Not in the C interface", because the method is missing.

## Result

