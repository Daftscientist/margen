# Script tests of the DOM and HTML: tests that do not reach the engine

Groups 425 to 431 of the [conformance gap list](../conformance-gaps.md#script-tests-of-the-dom-and-html). Opened by the package `document-crates` on 2026-12-28.

[script-dom-html.md](script-dom-html.md) sorts the [script tests](../../TESTING.md#running-a-page-under-bun) in which the engine gave another answer than the test expects. In `dom/`, `domparsing/`, `html/syntax/` and `html/dom/` more tests fail for a simpler reason: they stop at something that is not there, before the engine is asked. This page puts every one of those into one group, with the cause and whose it is. Many belong to a group that script-dom-html.md already describes; the numbers there do not include the tests here.

## The groups

<!-- groups:begin -->
| Group | What | Whose | Tests failing |
|---|---|---|---|
| 322 | [`document.someName`](script-dom-html.md#322) | C interface | 51 |
| 323 | [Event classes and `createEvent()` for them](script-dom-html.md#323) | `pagerun`, which compiles the UI events | 125 |
| 330 | [Elements Margen leaves out](script-dom-html.md#330): their attributes | left out on purpose | 2,270 |
| 331 | [Loading and running](script-dom-html.md#331): pages that wait for a file or a script | left out on purpose | 105 |
| 332 | [Needs layout or rendering](script-dom-html.md#332): scrolling, mostly | layout | 56 |
| 333 | [Needs simulated keys and mouse, or WPT's server](script-dom-html.md#333) | test layer | 78 |
| 343 | [Streaming and positional HTML insertion](script-dom-html.md#343) | not in WebKit 2.54.3 | 1,949 |
| 344 | [Observables](script-dom-html.md#344) | not in WebKit 2.54.3 | 92 |
| 345 | [Smaller features and newer text of the standard](script-dom-html.md#345) | not in WebKit 2.54.3 | 40 |
| 346 | [Attributes of processing instructions](script-dom-html.md#346) | not in WebKit 2.54.3 | 890 |
| 425 | [`getSelection()`](#425) | `pagerun`, which compiles the selection | 2,825 |
| 426 | [`DOMParser`, `XMLSerializer` and XPath](#426) | left out on purpose | 122 |
| 427 | [Documents in frames and other windows](#427) | left out on purpose | 1,193 |
| 428 | [`createValueRange()`](#428) | not in WebKit 2.54.3 | 170 |
| 429 | [Switched off by a setting: `moveBefore()`, `enterkeyhint`, `switch`, `download`](#429) | `crate-settings` | 352 |
| 430 | [`customElements`](#430) | left out on purpose | 8 |
| 431 | [Single members](#431) | C interface | 64 |
| | **All** | | **10,390** |
<!-- groups:end -->

The table is made by [script-document-groups.py](script-document-groups.py) (area `dom`) from the results of the engine workflow (artifact `script-test-results`). Run it again with a newer result and `--write`; it fails when a failure is in no group. `--list 425` prints the tests of a group.

No test here fails because the parser or the tree of the document gave a wrong answer. The largest step is to compile the selection into a crate, which is planned with `pagerun`.

### 425

**`getSelection()`.** The tests change the tree and look at what happens to the selection. The interface is generated (`margen/selection.h`), but its code (`DOMSelection`, `FrameSelection`) belongs to WebKit's page, which no crate compiles yet; `pagerun` will ([STUBS.md](../../STUBS.md#bindings-on-the-real-engine-2026-12-22), "Groups no crate compiles").

### 426

**`DOMParser`, `XMLSerializer` and XPath.** WebKit's classes were taken out with the script engine in November 2026. The first two are short ways to do what Margen offers by another name: a `Window` parses HTML, XHTML and XML, as `markdom` does in Rust, and `outerHTML` writes a tree. XPath is a query language of its own; Margen has selectors. Left out on purpose ([DECISIONS.md](../../DECISIONS.md)).

### 427

**Documents in frames and other windows.** The page loads a file into an `<iframe>`, or opens a window, and works on the document in it. Margen has no frames ([group 330](script-dom-html.md#330)). For `createElement()` and `createElementNS()` the same tests pass on the page's own document.

### 428

**`createValueRange()`.** A range inside the text of an `<input>` or `<textarea>` (`OpaqueRange`). It is a proposal, and not in WebKit 2.54.3.

### 429

**Switched off by a setting.** The engine has the feature and a setting turns it off: `moveBefore()`, `enterkeyhint`, `<input switch>`, and `download` of links. WebKit itself has `moveBefore()` off. Which features a `Window` has is one list for all crates, and the package `crate-settings` owns it.

### 430

**`customElements`.** A program cannot define elements. An element with such a name is a plain `HTMLElement`. Left out when the script engine was taken out ([DECISIONS.md](../../DECISIONS.md#2026-11-20-m7-dom-page-html-and-svg-compile-fix-decisions)).

### 431

**Single members** that the engine has and the C interface does not: the constructor and `initCustomEvent()` of `CustomEvent`, `composedPath()`, the event handlers `onwebkitanimationstart` and its relatives, `style` of SVG elements, `Document.parseHTMLUnsafe()`, lists of elements of ARIA attributes, and `document.cookie`, which belongs to the page. `usvstring-reflection.https.html` also asks for interfaces of the network (`EventSource`, `StorageEvent`), which Margen leaves out.
