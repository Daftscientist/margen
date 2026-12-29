# Script tests of the DOM and HTML: what "another answer" means

Groups 300 to 346 of the [conformance gap list](../conformance-gaps.md#script-tests-of-the-dom-and-html). Opened by the package `script-gaps-dom` on 2026-12-23.

The [script tests](../../TESTING.md#running-a-page-under-bun) are sorted by the message of the failure. The largest cause, "The engine gave another answer than the test expects", does not say what to do. This page does, for `dom/`, `html/syntax/`, `html/dom/`, `html/semantics/`, `domparsing/` and `shadow-dom/`: every such failure is in one group, and each group has one owner. The failures with another message, in the first four of these directories and `domparsing/`, are in [script-dom-members.md](script-dom-members.md).

## The groups

Counted again on 2026-12-29, after the package `window-tasks`. "Days left" is a guess at the work to finish the group; "-" means that there is nothing to do here.

<!-- script-groups:begin -->
| Group | What | Whose | Tests failing | Days left |
|---|---|---|---|---|
| [300](#300) | A window's document did not count as active: focus, popovers, forms | engine | 5 | 1 |
| [301](#301) | The window's document has WebCore's bare settings: no date, time, colour, month and week inputs | engine | 0 | - |
| [302](#302) | `popover="hint"` is switched off | engine | 2 | 0.2 |
| [303](#303) | `<template shadowrootmode>` in a window's HTML makes no shadow tree | engine | 4 | 0.2 |
| [304](#304) | Tasks and rendering updates of the engine: `toggle`, `slotchange`, transient observers, focus on what is hidden | C interface | 4 | 1 |
| [305](#305) | Single defects | engine | 5 | 2 |
| [306](#306) | A click activated more than one element of its path | engine | 1 | 1 |
| [310](#310) | Event handlers, the window as an event target, `window.event` | test layer | 7 | 0.5 |
| [311](#311) | Names and conversions of JavaScript bindings | test layer | 3 | 0.5 |
| [312](#312) | Limits of the layer: lone surrogates, other realms, page variants | test layer | 33 | - |
| [321](#321) | `event.composedPath()` | C interface | 0 | - |
| [322](#322) | `document.someName` | C interface | 0 | - |
| [323](#323) | Event classes and `createEvent()` for them: `view` and `TouchEvent` are left out | left out on purpose | 42 | - |
| [324](#324) | Single members: `relList` of MathML elements and `files` of an input are left out | left out on purpose | 2 | - |
| [330](#330) | Elements Margen leaves out: media, frames, plug-ins, `<canvas>`, `<marquee>`; the source of scripts | left out on purpose | 1,839 | - |
| [331](#331) | Loading and running: images, style sheets, scripts, cookies, navigation | left out on purpose | 347 | - |
| [332](#332) | Needs layout or rendering | layout | 210 | - |
| [333](#333) | Needs simulated keys and mouse, or WPT's server | test layer | 3 | - |
| [334](#334) | Decoding bytes, HTTP headers, and parsing with scripts switched on | left out on purpose | 29 | - |
| [335](#335) | Events of devices, messages, storage and touch | left out on purpose | 22 | - |
| [336](#336) | `<dialog>` and the Fullscreen API | left out on purpose | 36 | - |
| [340](#340) | ARIA attributes reflected as enumerations | not in WebKit 2.54.3 | 1,160 | - |
| [341](#341) | Customizable `<select>` | not in WebKit 2.54.3 | 75 | - |
| [342](#342) | Drafts: reference targets, interest invokers, heading offsets, reading flow, focus groups | not in WebKit 2.54.3 | 148 | - |
| [343](#343) | Streaming and positional HTML insertion | not in WebKit 2.54.3 | 28 | - |
| [344](#344) | Observables | not in WebKit 2.54.3 | 5 | - |
| [345](#345) | Smaller features and newer text of the standard | not in WebKit 2.54.3 | 126 | - |
| [346](#346) | Attributes of processing instructions | not in WebKit 2.54.3 | 1 | - |
| | **All** | | **4,137** | |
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

Fixed on 2026-12-25: an input that becomes a file input forgets what was typed; `valueAsNumber` takes NaN and refuses infinity as the standard says; an option in a disabled `<optgroup>` is not selected by default; a `<select>` with groups falls back to its first option and not to the one after it; and an image that leaves a form also leaves the form's names.

What is left, 5 tests. Two need a click on a hidden `<input>` inside a `<label>` to act as a click on the label. In the other 3 it is the placeholder option of a required `<select>`, when text changes that is deeper inside the option (`<option><b><i>`). An option hears of changes of its own children only, and to look for an option above every text that changes would cost every page.

### 301

**The window's document has WebCore's bare settings.** `Settings::create()` leaves date, time, colour, month and week inputs, `<datalist>` and form validation messages off; WebKitGTK turns them on. Such an input behaved as a text input. **Done:** `createWindowSettings()` in `crates/margen/shim/window.cpp` turns them on, and since 2026-12-25 also `alpha` and `colorspace` of `<input type=color>`.

### 302

**`popover="hint"` is a setting that WebKit has off.** **Done:** the window turns it on. The 2 tests that are left need the newest part of the standard: a hint belongs to the `auto` popover it was opened over (its "hint stack parent"), and closes with it. WebKit 2.54.3 closes hints by their place in the document only.

### 303

**`<template shadowrootmode>` in the HTML given to a `Window` stays a template.** The window parsed its HTML without the policy that a page has. **Done:** it makes a shadow tree now. Many tests of shadow trees failed only because their page is written that way. The 4 tests that are left look at the tree from a script between two pieces of the page; a window parses its HTML at once, and scripts run after it.

### 305

**Single defects**, each with its own cause. Fixed: white space in `<meta http-equiv=content-language>`, `[id=""]` in selectors, `dir=auto` through slots, `dataset` beside attributes with a namespace, `importNode()` of a doctype, and comments and processing instructions inside a doctype's brackets. `dir=auto` through several shadow trees when a slot is removed was fixed on 2026-12-25.

What is left, 5 tests that could not run before 2026-12-29: `relatedTarget` after an event with no listener, and before a click acts (3 tests), and `slotchange` of a slot that loses its node to `assign()` of a slot in another tree (2 tests).

### 306

**A click activated more than one element of its path.** The standard picks the nearest element that has an activation behaviour, before the event is dispatched, and only that one acts. WebKit let every element on the way up look at the event, so a checkbox around a submit button was ticked as well. `EventDispatcher.cpp` picks one element now. The rest of the page's tests need a link that navigates ([group 331](#331)) or the `toggle` event ([group 304](#304)). One test is left: a click event that does not bubble still submits the form when it is dispatched on an element inside a button.

## The test layer

### 310

**Event handlers and the window as an event target.** The layer now has handler attributes and properties (`onclick`), the window at the end of an event's path, `window.event`, and errors in listeners reported to `window.onerror`. What is left are events on objects of Bun, such as `AbortSignal`, the browser's own `DOMContentLoaded`, and `window.event` in two cases with shadow trees and moved nodes.

### 311

**Names and conversions.** Names of `dataset`, forms, collections and attribute maps, `null` and `undefined` for strings, `[PutForwards]`, the length of methods, required dictionary members. What is left: named properties on an object whose prototype is a collection, and `dataset` of MathML elements, which the C interface has on HTML and SVG elements only.

### 312

**Limits of the layer.** Strings cross the C interface as UTF-8, which cannot hold half of a surrogate pair. Objects of another realm need a frame. A page with variants (`?mode=closed`) is opened once, without its query. Scripts run after the whole page is parsed, so a script cannot see the page half read. The time of an event (`timeStamp`) is 0, because the clock of a window belongs to the program.

### 333

**Needs simulated input or WPT's server.** `testdriver.js` sends real keys and clicks, and a few pages are filled in by the server.

## The C interface

These were for the package that completes the C interface.

### 304

**Tasks and microtasks of the engine.** WebKit queues the `toggle` and `slotchange` events and the delivery of mutation records on its run loop. Done on 2026-12-29: `run_tasks()` on the window runs what waits (`margen_window_run_tasks` in C), and so do `advance()` and the loading functions. The layer calls it where a browser's event loop would, and no longer delivers mutation records itself. The plan is [window-tasks.md](../window-tasks.md). Nothing makes a rendering update yet, in which the standard takes the focus from an element that was hidden or disabled.

### 321

**`event.composedPath()`.** Done on 2026-12-29. The path ends at the document; the layer adds the window, which is JavaScript's there.

### 322

**`document.someName`**, the named properties of a document. Done on 2026-12-29: `named_item()` of the `HTMLDocument` (`namedItem` in C and Bun), from the engine's `HTMLDocument::namedItem`. The layer makes it `document.someName`.

### 323

**Classes of events.** Done on 2026-12-29: `UIEvent`, `MouseEvent`, `WheelEvent`, `KeyboardEvent`, `FocusEvent`, `CompositionEvent` and `CommandEvent` have constructors in `libmargen`, as `Event`, `ToggleEvent`, `SubmitEvent` and `FormDataEvent` had. `TouchEvent` is left out: WebKit builds it only for touch platforms ([DECISIONS.md](../../DECISIONS.md)). So are `view` and `initMouseEvent()` with its relatives, whose type is the script engine's window.

### 324

**Single members.** Done on 2026-12-29: reading the entries of a `FormData`, the element lists of ARIA attributes, `valueAsDate`, and a button's command. Left out by decision ([DECISIONS.md](../../DECISIONS.md)): `files` of an input, because `File` is not in the interface, and `relList` and `dataset` of MathML elements, for which the interface has no class. SVG elements have theirs since the SVG interfaces are in the API (2026-12-29).

## Layout

### 332

**`innerText`, scrolling and focus that depend on boxes.** A `Window` has no layout, so `innerText` is `textContent`, as the standard says for an element that is not rendered, and an element with `display: none` can have the focus. These pass when a window lays out its document.

## Left out on purpose

### 330

**Elements Margen does not create:** `<iframe>`, `<object>`, `<embed>`, `<video>`, `<audio>`, `<track>`, `<frame>`, `<frameset>`, `<marquee>`, `<param>` and the size of `<canvas>`; and `src` of `<script>`. Nearly all are checks of attributes in `html/dom/reflection-*.html`.

### 331

**Loading and running.** Images have no size because nothing loads them; style sheets, scripts, cookies and navigation belong to the program.

### 334

**Decoding bytes, and `<noscript>`.** A window takes text, so `<meta charset>` changes nothing, and it has no HTTP headers. A program that has bytes decodes them first; in Rust, `markdom::parse_html_bytes` finds the encoding as the standard says. The parser reads `<noscript>` as with scripts off.

### 335

**Events of devices, messages, storage and touch.** `createEvent("StorageEvent")` and others: their classes belong to browser features that are not built.

### 336

**`<dialog>` and the Fullscreen API.** The class `HTMLDialogElement` was removed in M7 ([DECISIONS.md](../../DECISIONS.md)), so `<dialog>` is an unknown element without `open`, `show()`, `showModal()` and `close()`, and `method=dialog` closes nothing. The Fullscreen API is not compiled in. Only the failures with "another answer" are counted here. Most tests of dialogs fail with "`showModal` is not a function" and are counted as "Not in the C interface" in [`script-causes.tsv`](../../../tests/wpt/script-causes.tsv), which goes by the message; for them the engine has nothing to offer either.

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

8,077 failures became 4,268, and 4,200 after `document-crates` (2026-12-25), 9 of them with a cause in the engine. In all script tests 6,158 more pass (206,482 to 212,640), because the fixes also help the pages of `css/`, `svg/` and `pointerevents/`; 74 more pages were enrolled. Four tests went from PASS to FAIL, all of which had passed for the wrong reason ([KI-20, KI-22 and KI-23](../../KNOWN-ISSUES.md)).

| Done in | What |
|---|---|
| The engine (`domtree`, `markdom`) | Groups 300 and 306, and the single defects of 305 |
| The window (`margen`) | Its settings and its parser policy: groups 301, 302 and 303 |
| `fontcore` | The crash of KI-21 |
| The test layer | Groups 310 and 311 |
| The C interface | Groups 304 and 321 to 324 (2026-12-29, [window-tasks](../window-tasks.md)) |

With [window-tasks](../window-tasks.md) (2026-12-29), 4,572 more script tests pass (262,454 to 267,026 of 329,454, before the SVG DOM joined), and none stopped passing. Of the groups here, 304 and 321 to 324 went from 192 tests to 48, and 44 of those are left out by decision. The number of all failures fell less, to 4,137, because pages now get past a constructor or an event that was missing, and other tests of theirs fail. Three pages are no longer enrolled, because none of their tests comes to a result, and none passed before: `form-double-submit-requestsubmit.html` waits for a form to load a frame, `eventbase-after-removal.html` for an SVG animation that a click starts, and `a.rel-noopener-policy.html` for a link that opens a window.

**Next, by tests per day of work:** the single defects of the engine (groups 300, 305 and 306), and the rendering update that takes the focus from what is hidden or disabled (group 304). Most of what is left, 3,861 tests, is left out on purpose or not in WebKit 2.54.3.
