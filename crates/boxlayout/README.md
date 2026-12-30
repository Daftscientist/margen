# boxlayout

**WebKit's layout: where every box and every line of text goes in a viewport you choose.**

[![Pipeline 3 of 4 · Layout](https://img.shields.io/badge/pipeline-3_of_4_%C2%B7_Layout-B6DE39?labelColor=181B17)](../../README.md)
[![Status: works on its own](https://img.shields.io/badge/status-works_on_its_own-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › Style › **Layout** › Paint (it reads the styles from [`cssstyle`](../cssstyle/README.md) and lays out the tree of [`rendertree`](../rendertree/README.md)). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

Layout turns computed style into geometry: how wide each box is, where it goes, how its margins collapse with its neighbours', where lines of text break and how floats push them aside, how a flex container shares its space and a grid sizes its tracks. This crate is the C++ that does it in WebKit, and nothing else: no painting, page or window. Stop here when you want box geometry for your own renderer: games, terminals, GPU interfaces.

There are two ways to use it, with the same geometry API:

- **`TreeLayout`** lays out the way a browser does. It builds the document's render tree, keeps it and its styles up to date with [`stylecompose`](../stylecompose/README.md), and lays it out with the layout code of WebKit's renderers. After the document changes, `update()` styles and lays out again only what the change touches.
- **`layout()`** lays out a document without a render tree, straight from the DOM and computed style. It covers simpler documents: blocks, inline content, floats, positioned boxes and tables.

## Example

Share a row between two flex items, then change one of them. This is the documentation example of `TreeLayout` in [src/tree.rs](src/tree.rs), so `cargo test -p boxlayout` runs it.

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
markdom::parse_html_document(&doc, "<!DOCTYPE html><style>body { margin: 0; display: flex } \
    #a { flex: 1 } #b { flex: 3; height: 40px }</style><div id=a></div><div id=b></div>").unwrap();
let mut layout = boxlayout::TreeLayout::build(&doc).unwrap();
let a = doc.node().query_selector("#a").unwrap().unwrap();
// A quarter of the row, stretched to its height.
let rect = layout.box_geometry(&a).unwrap().border_box;
assert_eq!((rect.width, rect.height), (200.0, 40.0));

// After a change, update() brings the tree up to date and lays out what changed.
a.set_attribute("style", "flex: 3").unwrap();
layout.update().unwrap();
assert_eq!(layout.box_geometry(&a).unwrap().border_box.width, 400.0);
```

Without a render tree: lay out two blocks in an 800 by 600 viewport and read their positions: the 20px and 30px margins between the boxes collapse into 30px, and `width: 50%` is half of the space inside the body. This is the documentation example in [src/lib.rs](src/lib.rs).

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
markdom::parse_html_document(&doc, "<!DOCTYPE html><style>body { margin: 8px } \
    #a { height: 50px; margin-bottom: 20px; padding: 5px; border: 2px solid } \
    #b { width: 50%; height: 10px; margin-top: 30px }</style><div id=a></div><div id=b></div>").unwrap();
let layout = boxlayout::layout(&doc).unwrap();
let a = layout.box_geometry(&doc.node().query_selector("#a").unwrap().unwrap()).unwrap();
// The body's 8px margin, then the box: 800 - 2 * 8 wide, 50px tall plus padding and borders.
assert_eq!((a.border_box.x, a.border_box.y, a.border_box.width, a.border_box.height), (8.0, 8.0, 784.0, 64.0));
let b = layout.box_geometry(&doc.node().query_selector("#b").unwrap().unwrap()).unwrap();
// The 20px and 30px margins between the boxes collapse into 30px.
assert_eq!((b.border_box.y, b.border_box.width), (8.0 + 64.0 + 30.0, 392.0));
```

```bash
cargo test -p boxlayout
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A document with computed style ([`cssstyle`](../cssstyle/README.md)) and a viewport size (`cssstyle::set_viewport`) | The border box, margins, borders and padding of the box each element generates, in CSS pixels from the top left of the viewport |
| | The pieces of each text node and inline box on each line (with the range of characters for text) |
| | The line boxes of each block that holds inline content |
| | The geometry each element reports to script: client rects, the bounding rectangle, the offset parent and offsets, the client and scroll sizes |

Text is measured with the fonts of [`fontcore`](../support/fontcore/README.md), which read font files through the font backend your program installs: `textshape::install()` for the [bundled fonts](../../docs/FONTS.md). Without a backend every font is empty and text has no width. After a change to the document, call `TreeLayout::update()`, or `layout()` again. Until then, a `Layout` from `layout()` describes the document as it was. A `TreeLayout` describes it as it was only as long as its boxes are still there: once the change has taken a box away or marked one for layout, it gives no geometry at all until `update()`.

## What works today, and what is planned

**`TreeLayout` works today** for everything the render tree has:

- Block and inline layout, floats, line breaking, `text-transform`, right-to-left text and vertical writing modes, ruby, `::before`, `::after`, `::first-letter`, `::first-line` and list markers.
- Flexbox (also the older `-webkit-box`), grid with subgrid, tables with captions and collapsed borders, inline tables, and columns with spanning elements.
- Relative, absolute, fixed and sticky positioning; scroll containers, whose scrollbars take space where the style gives them a size.
- Replaced elements, form controls with the sizes of WebKit's Adwaita theme, shadow trees, and inline SVG.
- Size container queries (`@container (width > 400px)`, `cqw`) and anchor positioning (`anchor()`, `position-area`, `position-try-fallbacks`): style and layout are repeated until both agree.
- Updates: a changed attribute, style, text or viewport, and nodes that come and go. Only what changed is styled again.
- The geometry elements report to script, with transforms applied.

CSS transitions and animations have no clock here, so a style changes at once.

The tests compare it with the whole engine, line by line, on 443 pages of WebKit's own flexbox, grid, table, multi-column and replaced-element tests ([tests/data/render-trees](tests/data/render-trees/README.md)).

In a [`margen::Window`](../margen/README.md) with the `Style` and `Layout` engines, `element.getBoundingClientRect()` and the rest are answered from a `TreeLayout` that the window keeps, in every language Margen supports. The C functions and the Rust wrappers of those members are in this crate too (`boxlayout::web::cssom_view`, `margen/cssom_view.h`).

It reports `LayoutError::Unsupported`, naming the element, for what needs another part of the engine while it runs:

- A floating box whose `shape-outside` is an image: the shape comes from the painter. Other shapes work.
- `content-visibility: auto`: only a page knows what is on the screen, and so whose content is left out. (`content-visibility: hidden` works: the element is laid out as if it were empty, and its content has no geometry.)

The crate loads no images itself, so an `<img>` has the size its style and attributes give it, unless the program that owns the document loads images, as a `Window` with the `Load` engine does. The viewport has no scrollbars and nothing is scrolled. Margen has no `<canvas>`, `<iframe>`, `<video>` or plugins; they show their fallback content.

**`layout()` works today** for block containers with margin collapsing, inline content, floats, relative, absolute and fixed positioning, tables without captions, `<canvas>`, `<iframe>`, `<img>` with both sizes given, `display: none` and `display: contents`. Anything else (flex, grid, columns, captions, inline tables, form controls, sticky positioning, `content-visibility`, shadow trees, a block inside an inline box) is reported as `LayoutError::Unsupported`, and so are elements nested so deep that the stack would run out. No document ends the program: [tests/any_document.rs](tests/any_document.rs) lays out 3,000 made at random. Every call lays out the whole document.

**Planned.** A viewport that scrolls, with scrollbars and scroll positions; and [`boxpaint`](../boxpaint/README.md) and the examples on `TreeLayout`, after which `layout()` can go.

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("boxlayout", parts 1 to 3); what follows is in [docs/plans/boxlayout.md](../../docs/plans/boxlayout.md).

## Rust API

[src/tree.rs](src/tree.rs) has `TreeLayout`, [src/lib.rs](src/lib.rs) the rest.

| Item | What it does |
|---|---|
| `TreeLayout::build(&Document) -> Result<TreeLayout, LayoutError>` | Builds the document's render tree and lays it out in its viewport. It has all the functions of `Layout`. |
| `TreeLayout::attach(&Document) -> Result<TreeLayout, LayoutError>` | Builds the tree without laying it out, for a program that keeps the tree also while the document has content that cannot be laid out. |
| `TreeLayout::update(&mut self) -> Result<(), LayoutError>` | Brings the styles, the tree and the layout up to date with the document and the viewport: what changed, and nothing else. |
| `TreeLayout::composer(&self) -> &Composer` | The style composer, to walk the renderers and to count the work of an update. |
| `TreeLayout::dump(&self) -> String` | The tree with all positions, lines and layers as text, in the format of WebKit's render tree dumps. |
| `layout(&Document) -> Result<Layout, LayoutError>` | Lays the document out without a render tree. |
| `Layout::box_geometry(&Node) -> Option<BoxGeometry>` | The border box (`Rect`), margins, borders and padding (`Edges`) of the box an element generates; `content_box()` and `margin_box()` derive the other boxes. |
| `Layout::fragments(&Node) -> Vec<Fragment>` | The pieces of a text node or an inline box on the lines, with their line index and, for text, their character range. |
| `Layout::lines(&Node) -> Vec<Rect>` | The line boxes of a block that holds inline content. |
| `Layout::client_rects(&Node) -> Vec<Rect>` | `getClientRects()` of an element: one border box per line for an inline box, otherwise one. |
| `Layout::element_metrics(&Node) -> Option<ElementMetrics>` | The geometry an element reports to script: `bounding_client_rect`, `offset_parent` and the `offset_*`, `client_*` and `scroll_*` values, rounded as the engine rounds them. |
| `LayoutError` | `NoViewport`, `HasRenderTree` (the document already has a render tree), or `Unsupported(what)`. |

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`cssstyle`](../cssstyle/README.md), [`rendertree`](../rendertree/README.md), [`stylecompose`](../stylecompose/README.md) (Rust only, and with it [`animtimeline`](../animtimeline/README.md)), [`svgdom`](../svgdom/README.md) (the layout box and display geometry headers), [`cssparse`](../cssparse/README.md), [`resload`](../support/resload/README.md), [`fontcore`](../support/fontcore/README.md), [`markdom`](../markdom/README.md) and [`margen-abi`](../internal/margen-abi/README.md) (the HTML elements and the C conventions under the web API of element geometry), and [`textshape`](../support/textshape/README.md) (test builds only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Inside: the C++ it compiles

193 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `layout/algorithms/g5/` | 80 | The layout half of every renderer: blocks, inline boxes, flexbox, grid, tables, columns, replaced elements, form controls, layers and scroll containers, SVG. Each directory is a family of renderers and installs itself into the render tree's stage contract |
| `rendering/` | 32 | What only layout uses of WebKit's rendering code: table column widths, grid track sizing and masonry, line clamping, text box trimming, `shape-outside`, the older line layout that SVG text uses |
| `layout/formattingContexts/inline/` | 26 | Inline layout: inline items, line building and breaking, line box geometry, the display content, text measuring and ruby; and `InlineFormattingContextAdapter`, which runs an inline formatting context where the block formatting context asks for one |
| `layout/formattingContexts/block/` | 8 | Block layout: the block formatting context, its geometry, quirks and margin collapsing, and the table wrapper |
| `layout/formattingContexts/table/`, `grid/`, `flex/` | 16 | The table, grid and flex formatting contexts |
| `layout/formattingContexts/`, `layout/floats/` | 6 | The formatting context base and its geometry and quirks; float placement |
| `layout/`, `layout/layouttree/`, `layout/integration/` | 22 | The layout state and context, units, phases, the layout box tree, and the integration that runs the formatting contexts for renderers |
| `layout/rendertree/` | 1 | `RenderTreeDocumentLayout`: what `TreeLayout` is made of |
| `layout/rendererfree/` | 1 | `RendererFreeDocumentLayout`: what `layout()` is made of |
| `platform/text/` | 2 | Hyphenation (English, with the TeX patterns) and the base text direction of a string: used only by layout |

Plus [shim/boxlayout_ffi.cpp](shim/boxlayout_ffi.cpp), the bridge between Rust and C++.

The headers of the layout box tree and of the inline display geometry (`LayoutBox.h`, `InlineDisplayBox.h` and a few more) are in `svgdom`, the lowest crate that includes them; this crate reaches them through its include roots.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

As in `domtree`, setting `MARGEN_NATIVE_ONLY` to a path substring compiles only the matching files, as a quick compile check.

The C functions that Rust calls in the C++ are declared once, in [include/margen/boxlayout.h](include/margen/boxlayout.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo build -p boxlayout   # compiles
cargo test -p boxlayout    # links and passes
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests lay out parsed HTML with style sheets in an 800 x 600 viewport, with the bundled Ahem test font ([tests/data](tests/data/README.md)) picked by name, so every character is a square one em wide and text widths are exact:
[tests/block.rs](tests/block.rs) (stacking, sibling, parent and child, empty-block and negative margin collapsing, padding and borders, auto, fixed and percentage widths, `box-sizing`, min and max widths, auto margins, heights, relative positioning, `display: none` and `contents`, and the errors),
[tests/inline.rs](tests/inline.rs) (wrapping, white space, `pre`, `<br>`, `text-align`, inline boxes with padding, borders and margins, inline boxes across lines, taller text, inline-blocks and shrink-to-fit, anonymous blocks),
[tests/floats.rs](tests/floats.rs) (left and right floats, floats that do not fit, lines beside floats, a float in the middle of text, clearance, block formatting context roots, shrink-to-fit floats, floats from an earlier block),
[tests/positioned.rs](tests/positioned.rs) (insets against a positioned ancestor, right and bottom, stretching between insets, auto margins, shrink-to-fit, percentages, the static position, the initial containing block, fixed boxes and transformed ancestors, nested positioned boxes),
[tests/table.rs](tests/table.rs) (the cell grid, column widths from content, spacing and padding, centered tables, spans, header and footer groups, anonymous tables, missing cells, vertical alignment, `<col>` widths, and the errors),
[tests/replaced.rs](tests/replaced.rs) (canvas sizes and ratio, iframes, images with both sizes),
[tests/once_aborted.rs](tests/once_aborted.rs) (boxes that once ended the program in `layout()`),
[tests/metrics.rs](tests/metrics.rs) (client rects of blocks and inline boxes, offset parents and offsets, `<body>` and table rules, fixed boxes, the root element's client and scroll sizes, scroll sizes with overflowing, clipped and positioned descendants, elements without a box),
[tests/render_trees.rs](tests/render_trees.rs) (`TreeLayout` compared with the whole engine, first layouts and updates),
[tests/composed_layout.rs](tests/composed_layout.rs) (size container queries, anchor positioning, updates of every kind compared with a new layout, and how much an update styles again) and
[tests/tree_layout.rs](tests/tree_layout.rs) (`TreeLayout`: the errors, generated content, ruby, shapes, sticky boxes, right-to-left and vertical text, transforms, very long lists of values for gap rules).

The tests of `layout()` lay out each document with `TreeLayout` too, and check that both give the same boxes, lines and metrics.

The examples above run as documentation tests.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, CC0 for some, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
