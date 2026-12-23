# axtree

**WebKit's accessibility tree: what a document is to a screen reader, a test or an automation tool.**

[![Extra · beside Layout](https://img.shields.io/badge/pipeline-extra_%C2%B7_beside_Layout-B6DE39?labelColor=181B17)](../../README.md)
[![Status: builds, walks and updates a document's tree](https://img.shields.io/badge/status-builds%2C_walks_and_updates_a_tree-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-owns)

The accessibility tree says what the things on a page are, not how they look: this is a button called "Buy", that is a heading of level 2, this checkbox is checked. It is made from the DOM, the ARIA attributes and the render tree ([`rendertree`](../rendertree/README.md)), and it is smaller than either: what is hidden, decorative or says nothing of its own is left out.

The crate builds and runs on its own: give it a document with a render tree, and there is no page, layout engine or window in the program. Passing the tree on to a platform's accessibility API (AT-SPI, UI Automation, NSAccessibility) is not its work: that is an adapter in your program.

## Example

Build the tree of a document, ask about its objects, change the document and bring the tree up to date:

```rust
use axtree::{AccessibilityTree, State};
use domtree::Document;
use rendertree::RenderTree;

let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
markdom::parse_html_document(&doc, "<!DOCTYPE html><h1>Fruit</h1>
    <label><input type=checkbox checked> Ripe only</label> <button hidden>Buy</button>").unwrap();

let render = RenderTree::build(&doc).unwrap();
let tree = AccessibilityTree::build(&doc).unwrap();
let find = |selector| doc.node().query_selector(selector).unwrap().unwrap();

let title = tree.object(&find("h1")).unwrap();
assert_eq!((title.role().as_str(), title.name().as_str()), ("heading", "Fruit"));
let ripe = tree.object(&find("input")).unwrap();
assert_eq!((ripe.role().as_str(), ripe.name().as_str()), ("checkbox", "Ripe only"));
assert!(ripe.states().contains(State::Checked));

// The hidden button has no object until the document shows it.
assert!(tree.object(&find("button")).is_none());
find("button").remove_attribute("hidden").unwrap();
render.update();
tree.update();
assert_eq!(tree.object(&find("button")).unwrap().name(), "Buy");
```

```bash
cargo test -p axtree
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A document with a render tree | Its accessibility tree: the objects, their parents and children in reading order |
| An object of the tree | Its role, name, description, value, text, states, range, heading level and node |
| An edit of the document, followed by `RenderTree::update()` and `AccessibilityTree::update()` | The same tree brought up to date. The object of a node that is still displayed stays the same object |
| A laid-out document (in the whole engine today) | The rectangle of every object |

## What works today, and what is planned

**Works today, on its own** (`cargo test -p axtree`):

- **The tree of a document without a page**: roles from HTML elements and from `role`, names by the accessible name computation (labels, `aria-label`, `aria-labelledby`, `alt`, content, `title`), descriptions, values and ranges, 29 states, heading levels, and the text of an object.
- **What is left out**: elements that are not displayed, `aria-hidden`, images with an empty `alt`, and plain containers.
- **Changes**: nodes added and removed, elements shown and hidden, attributes, text and the value of a field. The document records what changed; `update()` takes it up.
- **Any order of dropping**: the render tree, the document and the accessibility tree can go in any order. An object that is no longer in the tree answers `None` or empty.
- **The boundary**: [tests/boundary.rs](tests/boundary.rs) fails when another crate includes one of the tree's headers, when the tree asks which platform it is on or uses a second thread, or when a file is missing from the crate's records.

**Works today, in the whole engine only:**

| What | Why not here |
|---|---|
| `Object::bounds()` | A rectangle comes from layout. The layout of the render tree is in no crate yet: it runs in the whole engine ([`rendertree`](../rendertree/README.md#what-works-today-and-what-is-planned)). Here `bounds()` is `None` |
| Whether an object is on screen (`State::Showing`), the text of a list item's marker, and leaving out images and canvases of a pixel or less | They also come from layout. Everything else in the tree is the same: both tests build one page and expect the same objects |
| The tree of a document that a page shows: focus, selection, frames, scrolling to an object, editing | The page runtime answers these. A document without a page gets WebKit's answers for a document without a frame |
| The AT-SPI bridge for Linux | It is a platform adapter, in `webkit/Source/WebCore/accessibility/atspi`, and is installed by the program |

The engine job runs `margen_axtree_plumbing`, this crate's test on the whole engine ([native/Source/Margen/axtree_plumbing.cpp](native/Source/Margen/axtree_plumbing.cpp)). It checks the same things with a real layout, and the bounds.

**Not yet:**

- **A tree from a `Window`.** The public API is the web's, from one `Window` ([docs/BINDINGS.md](../../docs/BINDINGS.md#the-public-api-decided-2026-12-21)). The Rust API here takes a `domtree` document; a function that takes a window, and the other languages, come with the layout engine on the `Window`.
- **Notifications.** The tree follows the document at `update()`; the crate does not tell your program which objects changed. In the engine a platform bridge hears them (`AXPlatformBridge.h`).
- **Acting on objects** (press, set a value, scroll to) from Rust. Do it on the node: `Object::node()`.
- What was left out on purpose is in [docs/STUBS.md](../../docs/STUBS.md) ("axtree"), and the plan in [docs/plans/axtree.md](../../docs/plans/axtree.md).

## Rust API

| Item | What it does |
|---|---|
| `AccessibilityTree::build(&Document)` | The tree of a document as it is now. `NoRenderTree` if the document has no render tree, `HasPage` if a page shows it, `HasTree` if it has an accessibility tree already. |
| `update()` | Brings the tree up to date with everything that changed. Update the render tree first: it decides what is displayed. |
| `root()`, `object(&node)`, `outline()` | The object of the document itself, of a node (`None` when the tree leaves it out), and the tree as text. |
| `Object::role()`, `kind()` | The ARIA role (`"button"`), and the engine's finer name (`"PopUpButton"`). |
| `name()`, `description()`, `value()`, `text()` | What it is called, what else is said about it, what it holds, and the text it shows. A run of text has no object of its own: it belongs to the object it is in. |
| `states() -> States` | The set of `State`: `Checked`, `Focusable`, `Expanded`, `Required` and so on. |
| `range()`, `heading_level()` | The value and limits of a slider or progress bar; the level of a heading. |
| `bounds() -> Option<Rect>` | Where it is in the document, in CSS pixels, with any text that sticks out of its box. `None` without a layout. |
| `node()`, `parent()`, `children()` | The node it stands for, and its place in the tree. |
| `exists()` | Whether the object is in the tree now: its node was not removed or hidden. A handle to one that is not is safe to use. |

Trees and objects can be used from any thread: every native call runs on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)). The API is built on the C functions of [include/margen/axtree.h](include/margen/axtree.h) (`margen_ax_*`).

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md) (WTF), [`cssparse`](../cssparse/README.md) (the CSS model), [`domtree`](../domtree/README.md) (the DOM), [`markdom`](../markdom/README.md) and [`svgdom`](../svgdom/README.md) (the HTML and SVG elements), [`cssstyle`](../cssstyle/README.md) (computed style), [`animtimeline`](../animtimeline/README.md), [`rendertree`](../rendertree/README.md) (what is displayed, and the text of it), [`fontcore`](../support/fontcore/README.md) and [`resload`](../support/resload/README.md) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). |

## Inside: the C++ it owns

92 C++ files, about 34,000 lines, under [native/Source](native/Source), at the paths they have in WebKit:

| Files in `WebCore/accessibility/` | What |
|---|---|
| `AXObjectCache` | The tree's cache: makes and removes objects, and turns changes of the document into changes of the tree |
| `AXCoreObject`, `AccessibilityObject`, `AccessibilityNodeObject`, `AccessibilityRenderObject` | An object: role, name, description, value, states, children |
| `AccessibilityObjectInclusion` | What the tree leaves out or keeps beyond the general rules, as WebKitGTK does it for AT-SPI |
| `Accessibility*` (menus, sliders, spin buttons, tables, SVG, MathML, scroll views) | Kinds of object with rules of their own |
| `AXTextMarker`, `AXSearchManager`, `AXStitch*` | Positions in text, search, and text that is split over several elements |
| `AXObjectProperties` | The name, description, text and states as they are given to the outside: used by the AT-SPI bridge and by the Rust API |
| `AXDocumentTree`, `AXDetachedRuntimeHost` | The tree of a document without a page, and the answers to what a page would be asked |
| `AXPlatformBridge` | The interface a platform's bridge implements, and the calls that tell the bridge what changed |
| `AXTreeDump` | The tree as text, as `margen_drive` prints it |

`Margen/axtree_plumbing.cpp` is the test on the whole engine. [native/sources.txt](native/sources.txt) lists the 41 translation units; this crate's build and the engine job compile all of them. [native/forwarding.tsv](native/forwarding.tsv) names every header, and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK. The code under `native/` is this crate's own source: edit it here.

The crate defines nothing in place of another crate's code. Two operations need the page runtime and are called through an interface that the whole engine fills (`AccessibilityPageFreeOperations` in `domtree`): scrolling an object into view, and extending a selection to the end of its line. The Rust API calls neither.

The C functions that Rust calls are declared once, in [include/margen/axtree.h](include/margen/axtree.h). The compiler checks the C++ against that header, and the Rust declarations are generated from it ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo test -p axtree
```

Setup (clang 20 and the development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build). The first build also compiles the crates below this one. The test on the whole engine is run by the engine job: `scripts/margen-engine` ([docs/TESTING.md](../../docs/TESTING.md)).

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
