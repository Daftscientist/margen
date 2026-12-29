# The crates

Every crate you can use, what goes in and what comes out, and which ones to combine for a job. [STATUS.md](STATUS.md) says how far each one is.

Margen is a pipeline. Pick the step you want to stop at; the crates before it come in through Cargo. Each crate compiles its own slice of WebKit's C++ ([how](ARCHITECTURE.md)), and nothing does network or file I/O: when a crate needs bytes (a stylesheet, an image, a font) it asks your code.

## 1. HTML into a document

| Crate | Takes | Gives |
|---|---|---|
| [`htmlparse`](../crates/htmlparse/README.md) | HTML text | HTML tokens (the spec tokenizer) |
| [`markdom`](../crates/markdom/README.md) | HTML or XML text | A document, built exactly as a browser builds it |
| [`domtree`](../crates/domtree/README.md) | API calls | The DOM: nodes, attributes, selectors, mutation, serialization, CSSOM objects |
| [`svgdom`](../crates/svgdom/README.md) | SVG markup | SVG elements with parsed attributes, and the SVG DOM |

## 2. CSS into computed styles

| Crate | Takes | Gives |
|---|---|---|
| [`cssparse`](../crates/cssparse/README.md) | CSS text | A parsed stylesheet; serialization back to CSS |
| [`cssstyle`](../crates/cssstyle/README.md) | A document, its CSS, and the screen: viewport, zoom, pixel ratio, colour scheme, media type | The computed style of every element |
| [`animtimeline`](../crates/animtimeline/README.md) | Computed styles and a time | Animated values. A `Window` with the `Animations` engine runs it |
| [`stylecompose`](../crates/stylecompose/README.md) | A document in which something changed | Style and the box tree brought up to date together, for what changed only. Works on its own, from Rust, and under `boxlayout`, which lays out while it resolves style |

## 3. Styles into boxes

| Crate | Takes | Gives |
|---|---|---|
| [`rendertree`](../crates/rendertree/README.md) | DOM and computed styles | The tree of boxes to lay out: built, walked and updated on its own, from Rust; `boxlayout` lays it out |
| [`boxlayout`](../crates/boxlayout/README.md) | A document with computed styles and a viewport size | Positions and sizes of boxes and text lines, and the geometry elements report to script: block, inline, flex, grid, table and column layout, positioned and replaced elements, form controls and SVG |

## 4. Boxes into pixels

| Crate | Takes | Gives |
|---|---|---|
| [`boxpaint`](../crates/boxpaint/README.md) | Laid-out boxes with the style that painting reads | Drawing commands in CSS painting order, as plain data |
| [`paintcompose`](../crates/paintcompose/README.md) | A laid-out window, or one element of it | A display list with everything a browser paints. Runs in the whole engine today; on its own once the headers it includes have a crate |
| [`paintlist`](../crates/paintlist/README.md) | Drawing calls (shapes, paths, text runs, images) | A recorded display list, for your own renderer or `pixpaint` |
| [`pixpaint`](../crates/pixpaint/README.md) | A display list | Pixels (Skia, on the CPU) |

## Extras

| Crate | Takes | Gives |
|---|---|---|
| [`docshot`](../crates/docshot/README.md) | A laid-out document | A snapshot of DOM, boxes, styles and text as JSON or FlatBuffers. Today the format and codec exist; capturing a live document comes later |
| `pagerun` (planned) | A laid-out document and your input events | A live page: events, focus, selection, editing, forms, scrolling, observers. No windows of its own |
| [`axtree`](../crates/axtree/README.md) | A document with a render tree | The accessibility tree: roles, names, values and states, for a test, a tool, or a platform bridge in your program. Bounds are in the whole engine only today: the crate does not read a layout yet |
| [`loader`](../crates/loader/README.md) | A page that names other files, and your load hook | Its style sheets, fonts and images, fetched your way, with limits and record and replay. A `Window` takes it as its `Load` engine |
| [`load-files`](../crates/adapters/load-files/README.md) | A folder | A ready-made load hook that answers from it |

## The web API

| Crate | Takes | Gives |
|---|---|---|
| [`margen`](../crates/margen/README.md) | HTML, a base URL, the settings of a browser window and the engines you list | A `Window` with the web's own API (the DOM, the HTML elements, computed styles, the geometry of elements, animations) in Rust, and `libmargen`, the one C library that C, C++, Python and Bun load. The `Style`, `Layout`, `Animations` and `Load` engines work; the output functions are planned |

Several of these do only the first part of their job so far; the [Status](STATUS.md) table says which.

The crates the steps share live in [`crates/support/`](../crates/support/README.md) (fonts and text, image decoding, resource loading) and the plumbing in [`crates/internal/`](../crates/internal/README.md) (WebKit's base library, shared tables, Skia, build and binding tools). You never need to name them: they come in with the crates above.

## Combining them

| Goal | Crates |
|---|---|
| Parse HTML into a DOM | `markdom` (pulls in `domtree`, `htmlparse`, `cssparse`) |
| Parse CSS | `cssparse` |
| Computed styles, no layout | `markdom` + `cssstyle` |
| Box geometry for your own renderer | `markdom` + `cssstyle` + `boxlayout` (which builds the render tree with `rendertree` and keeps it up to date with `stylecompose`) |
| HTML to PNG | Simple pages today: `markdom` + `cssstyle` + `boxlayout` + `boxpaint` + `paintlist` + `pixpaint`, joined in [`examples/html-to-png`](../examples/html-to-png/README.md). Every page: + `rendertree`, `stylecompose` and `paintcompose`, once `paintcompose` builds on its own; `boxlayout` lays out the render tree already |
| The web API from your language | `margen`: the `Window`, the DOM, the HTML elements, computed styles, positions and sizes, and animations, in Rust or through `libmargen` from C, C++, Python and Bun |
| An interactive UI driven from your language | + `pagerun`, `axtree`, and the bindings |
| 2D drawing library | `paintlist` + `pixpaint` (+ `textshape`) |

[`examples/html-to-png`](../examples/html-to-png/README.md) is the HTML to PNG row as a program you can run, and [the examples](../examples/README.md) show the web API row in every language.

## Web APIs in any language

On top of the crates, Margen exposes the standard web APIs through a C ABI, so you can call them from Rust, C, C++, Python and JavaScript on Bun (the supported languages), or from anything else that can call C. The DOM, the HTML elements, the CSS object model, element geometry and Web Animations run on the engine today, through the [`margen`](../crates/margen/README.md) crate's `Window` and its shared library, `libmargen`; the other groups below wait for the crates that own their code.

The API surface is generated from WebKit's own WebIDL files, the same files that define these APIs for JavaScript in Safari. So `getBoundingClientRect`, `classList.add` or `new MutationObserver(callback)` have the same meaning, arguments and behaviour; only the spelling follows each language's conventions.

```
WebIDL (webkit/Source/WebCore/**/*.idl)
   │  generator
   ▼
C ABI (stable, handle-based)  ──►  Rust · C++ · Python · Bun · …
```

Every interface has a page on [the docs site](https://daftscientist.github.io/margen/), for each supported language. It says on every member whether it works today: the `Window` with its `Style`, `Layout` and `Animations` engines does, the output functions do not yet. A `Window` does not lay out flexbox, grid or columns yet.

The API in a binding comes from the crates you link, so a program that links only the DOM crates gets only the DOM API. The table is in order of priority: the first seven are essential, the next five recommended, and Canvas optional.

| API | What it gives you | Comes from |
|---|---|---|
| CSSOM | Reading and changing styles and stylesheets | `domtree`, `cssstyle` |
| CSSOM View | Layout sizes, positions and scrolling | `boxlayout`, `pagerun` |
| HTML DOM | Input values, buttons, forms and element behaviour | `markdom` |
| UI Events | Keyboard, mouse and focus events | `pagerun` |
| Pointer Events | Mouse, touch and pen input | `pagerun` |
| Selection API | Text selection and carets | `pagerun` |
| Accessibility | The tree that screen readers and other assistive tools read, for a host to pass on to its platform | `axtree` |
| Mutation Observer | Detecting document changes | `domtree` |
| Resize Observer | Detecting element size changes | `pagerun` |
| Intersection Observer | Detecting element visibility | `pagerun` |
| Web Animations | Controlling animations from code | `animtimeline` |
| Drag and Drop | Dragging elements and data | `pagerun` |
| Canvas | Drawing from code | planned, on `paintlist` / `pixpaint` |

The IDL for all of these except Canvas is still in the tree. Canvas was removed when the engine was stripped down to HTML and CSS (see [architecture](ARCHITECTURE.md#where-the-code-comes-from)) and comes back later.
