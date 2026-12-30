# rendertree

**WebKit's render tree: the tree of boxes the engine builds from the DOM and computed style, and the contract through which layout and painting plug into it.**

[![Pipeline 3 of 4 · Layout](https://img.shields.io/badge/pipeline-3_of_4_%C2%B7_Layout-B6DE39?labelColor=181B17)](../../README.md)
[![Status: builds, walks and updates a document's tree](https://img.shields.io/badge/status-builds%2C_walks_and_updates_a_tree-536F0A?labelColor=181B17)](#what-works)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-owns)

Where it sits: Document › Style › **Layout** › Paint, between computed style ([`cssstyle`](../cssstyle/README.md)) and the layout engine ([`boxlayout`](../boxlayout/README.md)). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

A render tree is the tree of boxes the engine builds from the DOM and computed style: a block for a `<div>`, an inline for a `<span>`, a text box for each text node, a table with its sections, rows and cells, a list item with its marker, a form control, an SVG shape. Where the DOM and the box model disagree, the tree adds boxes of its own (an anonymous block around text next to a block, the missing row and cell of a table). The tree does not lay itself out or paint itself: other parts of the engine do that (layout, painting, compositing, invalidation, form-control metrics), and each plugs into a tree through one switchboard, WebKit's `RenderStageServices`, the stage contract.

This crate owns both: the renderer classes (`RenderObject`, `RenderElement`, `RenderBox`, `RenderBlockFlow`, `RenderInline`, `RenderText`, the table, list, flex, grid, replaced, form-control and SVG renderers and the rest), the tree builder that creates and edits them, the renderer factory, hit testing, selection geometry, the render tree dump, and the stage contract. Each renderer holds only its tree half: what a renderer is, its place in the tree, its node and style, its state flags and the geometry layout published to it. The layout and paint halves were split out family by family and belong to the layout engine and the painters ([docs/STUBS.md](../../docs/STUBS.md), the "G5" sections).

The crate builds and runs on its own: give it a document and it makes the tree, with no page, layout engine or painter in the program.

## Example

Build the tree of a document, walk it, change the document and bring the tree up to date:

```rust
use domtree::Document;
use rendertree::{RenderKind, RenderTree};

let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
markdom::parse_html_document(&doc, "<!DOCTYPE html><style>li { color: green }</style>
    <ul><li>One<li hidden>Two</ul>").unwrap();

let tree = RenderTree::build(&doc).unwrap();
let list = doc.node().query_selector("ul").unwrap().unwrap();
let item = tree.renderer(&list).unwrap().children().remove(0);
assert_eq!(item.kind(), Some(RenderKind::ListItem));
assert_eq!(item.style("color").unwrap(), "rgb(0, 128, 0)");

// The second item is hidden, so it has no renderer until the document shows it.
let second = doc.node().query_selector("[hidden]").unwrap().unwrap();
assert!(tree.renderer(&second).is_none());
second.remove_attribute("hidden").unwrap();
tree.update();
assert!(tree.renderer(&second).is_some());

print!("{}", tree.outline());
```

`outline()` writes the tree as text. For this document it includes:

```text
BlockFlow ul
  ListItem li
    ListMarker ::marker
    Text "One"
```

```bash
cargo test -p rendertree
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A DOM node and its computed style | A renderer of the right class: the factory chooses it from the element and its `display` (block, inline, list item, table part, flex, grid, replaced, form control, SVG) |
| An edit of the DOM, followed by `RenderTree::update()`, or by an update of the style composer ([`stylecompose`](../stylecompose/README.md)), which redoes only what the edit touched | The tree edited in place: renderers created, restyled or destroyed, anonymous blocks and table parts added or removed, generated content and list markers |
| Stage clients (layout, paint, compositing, invalidation, control metrics) | Per-tree stage services: which stages are present, in what state, bound to which renderers. With no stage client the tree can still be built, edited and read |
| A laid-out tree | Hit tests, selection and caret rectangles, and the render tree dump (`RenderTreeAsText`) |

## What works

**On its own** (`cargo test -p rendertree`):

- **The tree of a document.** `RenderTree::build` makes every renderer the engine makes: blocks, inlines, text, lists and markers, tables and the parts CSS adds to them, flex and grid containers, multi-column flows, form controls with their inner parts, images, frames, ruby, generated content and both kinds of SVG renderer. Each has its computed style.
- **Following the document.** `RenderTree::update` takes up nodes that were added, moved or removed, and changes of text, attributes, style sheets and viewport. A renderer that still fits its element stays, with the new style or text; anonymous boxes, table parts, list markers, first letters and the spaces between words follow. The tree after a change is the tree of a new document with the same content, apart from four leftovers that change nothing on the page (an anonymous block alone in its container, a floating or positioned box first in an anonymous block instead of just before it, white space that does not show, and the kind of a text whose first letter had a box): `stylecompose` checks it with more than 2,300 series of random edits, 650 of them with counters that go up and down, and with 95 pages of WebKit's own tests ([parity.rs](../stylecompose/tests/parity.rs)).
- **The text a page shows.** For a document that a layout engine lays out, `Element.innerText` and the other text of a range leave out what is not displayed, and carets go where the lines are. A document without layout keeps the DOM's answers, also when both kinds are in one program ([shim/document_editing_services.cpp](shim/document_editing_services.cpp)).
- **No stage installed.** All of this runs without layout, paint or compositing: a tree that is only built, read and edited has nothing to tell them.
- **The stage contract**, the module [`stage`](src/stage.rs). One slot per stage. A tree context can exist with any stage missing: asking for a missing stage returns a status such as `MissingLayout`, never a crash. Renderer bindings, layout attachments (told exactly once when they must go), typed families whose handles start working when the family arrives and stop when the stage they depend on is detached, and one stage running at a time. The rules are strict on purpose: a stage that was used cannot be swapped for another one later, and shutting a tree down is idempotent.
- **The boundary.** [tests/boundary.rs](tests/boundary.rs) fails when a crate below the render tree includes one of its headers, when the render tree includes a header that is neither its own nor a lower crate's, or when a file is missing from the crate's records. [unclaimed-headers.tsv](unclaimed-headers.tsv) and [upper-headers.tsv](upper-headers.tsv), the lists of exceptions, are empty.

**With the layout engine** ([`boxlayout`](../boxlayout/README.md), which `cargo test -p rendertree` builds for this one test):

- **Scrolling.** In a tree that `boxlayout` laid out, boxes and form controls scroll with the web's own members (`scrollTop`, `scrollTo()`, `scrollIntoView()`), with no page around the document ([tests/scrolling.rs](tests/scrolling.rs)). Scroll and view timelines of [`animtimeline`](../animtimeline/README.md) follow them. The viewport itself does not scroll.

**In the whole engine.** The engine job builds the crate's files with the rest of the engine and runs `margen_g5_plumbing`, the crate's engine test ([native/Source/Margen/g5_plumbing.cpp](native/Source/Margen/g5_plumbing.cpp) and the two files next to it):

| What | Checked |
|---|---|
| **Real pages give WebKit's render tree.** 95 pages of WebKit's own LayoutTests are loaded from their bytes, two of them in Japanese encodings, at 800 by 600 and dumped; for each, the renderer tree (every renderer's class and flags, its node, its z-index, the layers and the nesting) equals the one in the dump WebKitGTK expects. The geometry in the dumps is not compared: it is layout's answer and depends on the fonts | 95 of 95 match ([native/Source/Margen/render-tree-dumps](native/Source/Margen/render-tree-dumps/README.md)) |
| **Editing the tree needs no layout.** A page is edited through the DOM (a block inserted into an inline, an element hidden, one removed, a list item added, an inline made a block); the style update alone rebuilds the tree while layout is still pending, every element's renderer carries its computed style, and the tree and then its dump equal those of a fresh page with the final markup | `checkTreeMutationWithoutLayout` |
| **A tree without a layout engine.** Text renderers attached and edited in a context that never had a layout client answer every query that reaches layout with "none" or the truthful empty answer instead of failing; asking for layout says `MissingLayout` | `checkTreeOnlyTextAttachment` and the families' checks |
| **The stage contract on a live page.** Renderers join their document's services as they are created and leave them when destroyed; each renderer family (blocks, layers, grid, flex, tables, controls, text and inline, lines, SVG) forwards its layout and paint calls to the installed clients, and to fakes in the tests | `margen_g5_plumbing` |

**Left to other crates**, by decision ([docs/DECISIONS.md](../../docs/DECISIONS.md), "What the render tree does not do, and why"):

- **Animations, transitions and updates that visit only what changed.** `RenderTree::update()` gives the tree the style of the cascade and looks at the whole document. A program that needs more uses the style composer, [`stylecompose`](../stylecompose/README.md), which keeps the same kind of tree up to date.
- **Geometry.** Renderers have no size or position here. [`boxlayout`](../boxlayout/README.md) computes them: its `TreeLayout` builds the tree of a document and lays it out, and its function `boxes(window)` is how a program with a `Window` gets the boxes ([docs/BINDINGS.md](../../docs/BINDINGS.md#the-public-api-decided-2026-12-21)). This crate's API takes a `domtree` document.

Every limit the crate ever had, with its cause and what became of it, is in [docs/plans/rendertree-complete.md](../../docs/plans/rendertree-complete.md).

## Rust API

The tree ([src/tree.rs](src/tree.rs)):

| Item | What it does |
|---|---|
| `RenderTree::build(&Document)` | The tree of a document as it is now. `NoViewport` if the document has no viewport ([`cssstyle::set_viewport`](../cssstyle/README.md)), `HasRenderTree` if it has a tree already. |
| `update()` | Brings the tree up to date with everything that changed in the document. Handles to renderers that still fit stay valid. |
| `root()`, `renderer(&node) -> Option<Renderer>`, `outline()` | The renderer of the document itself, of a node, and the tree as text. |
| `Renderer::of(&node) -> Option<Renderer>` | The renderer of a node in whichever tree its document has, also one that the style composer ([`stylecompose`](../stylecompose/README.md)) keeps. |
| `Renderer::outline()` | The renderer and everything below it as text. |
| `Renderer::kind() -> Option<RenderKind>` | What it is: `BlockFlow`, `Inline`, `Text`, `TableCell`, `ListMarker`, `SvgPath` and so on. |
| `node()`, `pseudo_element()`, `is_anonymous()` | What it was made for: a node, a pseudo-element of one, or nothing (a box CSS requires). |
| `parent()`, `children()`, `is_inline()`, `text()` | Its place in the tree and its text. |
| `style(property) -> Result<String, StyleError>` | The computed value of a CSS property, as `getComputedStyle()` writes it. |
| `first_line_style(property)` | The same for the part of the box on the first line of its block, where `::first-line` applies. |
| `exists()` | Whether the renderer is still in the tree. A handle to one that is gone is safe to use: it answers `None` or empty. |

`RenderTree` and `Renderer` can be used from any thread; dropping the tree destroys its renderers and leaves the document as it was. Both are built on the C functions of [include/margen/rendertree.h](include/margen/rendertree.h) (`margen_render_tree_*`, `margen_render_object_*`).

The stage contract, in the module `rendertree::stage` ([src/stage.rs](src/stage.rs)), for a layout engine or painter that plugs in to a tree:

| Item | What it does |
|---|---|
| `StageServices::new()` | A bare tree context (`RenderStageServices::create()`): nothing installed, nothing bound. A reference-counted handle; `clone` shares it. |
| `install_layout`, `install_paint`, `install_compositing`, `install_invalidation`, `install_control_metrics` | Install a stage client (any `StageClient`). `Busy` if the slot is taken, the stage was already used, or a stage is running. |
| `require(kind)`, `was_detached(kind)` | Whether a stage can run now (`Ok`, `Missing*` or `Detached`); whether it was installed and then detached. Asking is not use. |
| `detach_service(kind)` | Detach a stage: tell its client and families about every bound renderer, revoke gated family handles, destroy layout attachments. |
| `attach_renderer`, `detach_renderer` | Bind and unbind a renderer. |
| `attach_layout`, `layout_attachment`, `detach_layout` | Give a bound renderer a layout attachment (recording into an `AttachmentProbe`), read it, destroy it. |
| `execute(kind) -> ExecutionScope`, `is_executing`, `run_layout(renderer)` | Run a stage for the life of a scope; call the layout client as the tree does. |
| `install_probe_family(gate)`, `probe_family() -> FamilyHandle` | A counting typed family, optionally gated on a stage, and a cached handle to it (`is_usable`, `visit`). |
| `install_lifecycle_family(&LifecycleProbe, kind)` | A family that counts the renderer detaches it hears. |
| `shutdown()`, `is_active()`, `downgrade() -> WeakServices` | End the tree (idempotent); a weak reference that clears when the services are destroyed. |
| `Renderer`, `Document` | The opaque identities. `bound_services()` is the native lookup. Dropping a renderer unbinds it, as a destroyed renderer does. |
| `TreeScope`, `RendererBinding` | Bind a document or a renderer for a scope (`RenderTreeStageScope`, `RenderStageRendererBinding`). |
| `Status`, `StageKind` | Mirror WebKit's `RenderStageStatus` and `RenderStageKind` value for value. |
| `StageClient`, `CountingClient`, `Counter` | Receive a stage's callbacks (`layout`, `will_detach_renderer`), on the engine thread; a client that counts them in shared counters. |
| `AttachmentProbe`, `AttachmentEvent` | Record what happens to a layout attachment: `WillDetach { renderer_bound }`, then `Destroyed`. |
| `integrated::{set_installer, create, attach, detach}` | The engine's own path: a registered installer fills each new tree, and renderers join their document's tree as they are created. |

**Threading.** Every native call runs on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares, as the render tree runs on WebKit's main thread next to the DOM. Stage client callbacks and the integrated installer are called there, inside the call that triggers them, so a `StageClient` must be `Send` (`CountingClient` counts with atomics). No handle of `stage` is `Send` or `Sync`: use each from the thread that created it.

**Aborts.** Breaking a native rule aborts the process, as WebKit's `RELEASE_ASSERT` does, rather than returning an error: detaching a renderer or an attachment while a stage is running, or dropping a `Document` while a tree still names it. A panic inside a `StageClient` callback also aborts, because it would unwind through C++.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md) (WTF), [`cssparse`](../cssparse/README.md) (the CSS model), [`domtree`](../domtree/README.md) (the DOM), [`svgdom`](../svgdom/README.md) (SVG elements and the headers of the render objects), [`cssstyle`](../cssstyle/README.md) (computed style), [`animtimeline`](../animtimeline/README.md) (a renderer that goes away tells the animations of its element), [`fontcore`](../support/fontcore/README.md) and [`resload`](../support/resload/README.md) (the fonts and images of a style). In the tests also [`markdom`](../markdom/README.md) (the HTML parser) and, for the test of scrolling, [`boxlayout`](../boxlayout/README.md) and [`textshape`](../support/textshape/README.md) (layout and its fonts) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | That of `margen-wtf` (ICU). |

## Inside: the C++ it owns

573 C++ files, about 131,000 lines, under [native/Source](native/Source), at the paths they have in WebKit:

| Where | What |
|---|---|
| `WebCore/rendering/` | The renderers and their tree halves, the render layer's tree state, hit testing, selection, the render tree dump |
| `WebCore/rendering/updating/` | The tree builder (`RenderTreeBuilder` and its parts for blocks, inlines, lists, tables, ruby, multi-column, form controls, SVG, first letter, generated content), teardown and the renderer factory |
| `WebCore/rendering/svg/` | The SVG renderers of both engines (layer-based and legacy) |
| `WebCore/rendering/editing/` | The part of the editing model that reads the render tree: `VisiblePosition`, `VisibleUnits`, `TextIterator` (the text of a range as it is displayed) |
| `WebCore/rendering/gaps/` | The rules in the gaps of a container (CSS Gap Decorations): `GapRuleGeometry`, which turns tracks, flex lines or lanes and their items into pieces of rules with nothing but the C++ standard library, and `RenderGapRules`, which gives it the computed style and keeps the result for the painter |
| `WebCore/rendering/stage/` | The stage contract (`RenderStageServices.cpp`) and the typed family interfaces of each renderer family |
| `WebCore/layout/integration/inline/` | What a tree reads from a block's lines: the line and box iterators |
| `WebCore/platform/` | The scroll model WebKit keeps with the platform code: scroll views and areas, scrollbars and their controller, scroll animation and snapping, sticky and fixed position constraints |
| `Margen/` | The engine test, built by the engine job as `margen_g5_plumbing`, and the LayoutTests pages it compares |

[native/sources.txt](native/sources.txt) lists the 267 translation units; the crate's own build and the engine job compile all of them. The crate's build adds the bridge between Rust and C++ in [shim/](shim): the C functions, and the tree of a document that no browser shows ([standalone_render_tree.cpp](shim/standalone_render_tree.cpp)), which asks the engine's renderer factory and tree builder for every renderer. `MARGEN_NATIVE_ONLY=<text>` compiles only the translation units whose path contains the text. [native/forwarding.tsv](native/forwarding.tsv) names every header (`WebCore/RenderBox.h`), and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3 and whether it is unchanged.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate, the lowest one that needs it; headers that belong to a lower crate are reached through that crate's include roots. So 97 of the render tree's headers, among them `RenderObject.h`, `RenderElement.h`, `RenderBox.h`, `RenderBlockFlow.h`, `RenderText.h`, `RenderView.h` and two of the stage contract's (`RenderStageServices.h`, `LayoutAttachment.h`), are `svgdom`'s: the SVG elements include them, and `svgdom` is below. Their `.cpp` files are here.

The branches of WebKit's other ports (iOS, macOS, Cocoa, Windows) were removed from the moved files, so the crate is built in the one configuration Margen has.

The C functions that Rust calls in the C++ are declared once, in [include/margen/rendertree.h](include/margen/rendertree.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo test -p rendertree
```

Setup (clang 20 and the development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build). The first build also compiles the crates below this one. In the whole engine the tree is built and tested by the engine job: `scripts/margen-engine` ([docs/TESTING.md](../../docs/TESTING.md)).

Tests: [tests/tree.rs](tests/tree.rs) builds, walks and updates trees: the kinds of renderer, anonymous boxes, generated content, edits, and 52 documents with one feature each that are built, updated, hidden, shown and torn down. [tests/boundary.rs](tests/boundary.rs) checks the crate's records and its boundary (above). [tests/stage.rs](tests/stage.rs) has one test per group of rules: missing stages, reinstall after use, late slot fill, revocation on detach, detach and nested execution while running, attachment teardown, idempotent shutdown, scope and binding lookups, lifecycle families, weak references, and integrated attach without an installer. [tests/integrated.rs](tests/integrated.rs) runs in its own process, because a registered installer lasts for the whole process. [tests/scrolling.rs](tests/scrolling.rs) scrolls boxes, with and without scrollbars, and form controls of documents that `boxlayout` laid out. [tests/list_markers.rs](tests/list_markers.rs) reads the numbers of list markers after a change in such documents. The examples above run as documentation tests.

Every test program except `tests/scrolling.rs` and `tests/list_markers.rs`, which need the layout engine, links this crate and the crates below it and nothing else, so a renderer that called the layout engine, a painter, the compositor or the page directly, instead of through a stage, would fail to link.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
