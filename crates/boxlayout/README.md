# boxlayout

**WebKit's layout algorithms: where every box and every line of text goes in a viewport you choose.**

[![Pipeline 3 of 4 · Layout](https://img.shields.io/badge/pipeline-3_of_4_%C2%B7_Layout-B6DE39?labelColor=181B17)](../../README.md)
[![Status: parts 1 and 2 work](https://img.shields.io/badge/status-parts_1_and_2_work-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › Style › **Layout** › Paint (it reads the styles from [`cssstyle`](../cssstyle/README.md)). See the [pipeline graphic](../../README.md) at the top of the main README.

Layout turns computed style into geometry: how wide each box is, where it goes, how its margins collapse with its neighbours', where lines of text break and how floats push them aside. WebKit has two layout engines. The older one is written into the renderer classes; the newer one, the layout formatting contexts, works on its own tree of layout boxes and does inline layout for every page today. This crate holds the newer one, the same C++ the browser runs: the block, inline, table and grid formatting contexts, floats, the layout box tree and the inline display geometry.

The browser builds its layout boxes from the render tree. The `rendertree` crate builds that tree on its own, but the layout code of its renderers is still outside the crates, so this crate builds the layout boxes straight from the DOM and each element's computed style, following the render tree's rules for the boxes it supports, and lays them out from the initial containing block. No painting, page or window. Stop here when you want box geometry for your own renderer: games, terminals, GPU interfaces.

## Example

Lay out two blocks in an 800 by 600 viewport and read their positions: the 20px and 30px margins between the boxes collapse into 30px, and `width: 50%` is half of the space inside the body. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p boxlayout` runs it.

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

Text is measured with the fonts of [`fontcore`](../support/fontcore/README.md), which read font files through the font backend your program installs: `textshape::install()` for the fonts on the machine. Without a backend every font is empty and text has no width. A `Layout` describes the document as it was when laid out; lay it out again after a change.

## What works today, and what is planned

The whole engine lays out flex, grid, tables, multi-column, positioned and replaced elements today, with WebKit's own code run through the render tree; the engine job measures it against the WPT `css-flexbox`, `css-grid`, `css-tables`, `css-multicol` and `css-position` tests and the matching LayoutTests ([tests/wpt](../../tests/wpt/README.md), [tests/layouttests](../../tests/layouttests/README.md)). This crate, used on its own without a render tree, lays out the parts below.

**Works today** (parts 1 and 2, tested on their own):

- Block containers (`block`, `flow-root`, and `list-item` without its marker), with margin collapsing, padding, borders, `box-sizing`, minimum and maximum sizes, auto margins and heights.
- Inline layout: line breaking and wrapping, white space and `pre`, `<br>`, `text-align`, inline boxes with padding, borders and margins across lines, and inline-blocks.
- Floats: left and right, clearance, lines beside floats, block formatting context roots.
- Positioning: relative, absolute and fixed. Insets and percentages against the containing block, the static position, shrink-to-fit widths, auto margins that center, positioned boxes inside positioned boxes. Fixed boxes are placed against the viewport, or against a transformed ancestor.
- Tables: rows, row groups (the header group first, the footer group last), cells with `colspan` and `rowspan`, column widths from `<col>`, `border-spacing`, auto margins, `vertical-align` of cell content (top, middle, bottom, baseline), and the anonymous table, row and cell boxes around table parts in the wrong place.
- Replaced elements whose size needs no file: `<canvas>` (its `width` and `height` attributes, and their ratio), `<iframe>` (300 by 150), and `<img>` when both its width and height are given.
- `display: none` and `display: contents`.
- The geometry elements report to script (CSSOM View): `getClientRects()`, `getBoundingClientRect()`, `offsetParent` and `offsetLeft`, `offsetTop`, `offsetWidth`, `offsetHeight`, `clientLeft`, `clientTop`, `clientWidth`, `clientHeight`, `scrollWidth` and `scrollHeight`, computed as WebKit computes them, through `Layout::client_rects` and `Layout::element_metrics`. Nothing is scrolled, so `scrollLeft` and `scrollTop` are 0. In a [`margen::Window`](../margen/README.md) with the `Style` and `Layout` engines, `element.getBoundingClientRect()` and the rest are answered from this crate, in every language Margen supports. The C functions and the Rust wrappers of those members are in this crate too (`boxlayout::web::cssom_view`, `margen/cssom_view.h`).

**Planned.** A document that needs any of these gets `LayoutError::Unsupported` with the element named, instead of a wrong layout:

- Flex, grid, multi-column and ruby without the render tree. WebKit's flex formatting context is not in this crate yet, and its grid formatting context covers only the simplest grids.
- Table captions, inline tables, a table inside an inline box, and more than one column group.
- Images whose size comes from the file, media, form controls and embedded content (`<img>` without both sizes, `<video>`, `<input>`, `<select>` and so on), which need image sizes from `imgcodec` and control metrics from the theme.
- Sticky positioning, shadow trees, a block inside an inline box.
- Generated content (`::before`, `::after`) and list markers, which come when `stylecompose` builds the boxes.
- `text-transform` and incremental layout (every call lays out the whole document).
- Vertical writing modes and right-to-left text: not tested yet, and the line placement is only right for left-to-right text.

In the geometry for script, scrollbars take no space and transforms are not applied. Collapsed table borders (`border-collapse: collapse`) are not tested yet.

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("boxlayout" and "boxlayout, part 2"); the parts that follow are in [docs/plans/boxlayout.md](../../docs/plans/boxlayout.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `layout(&Document) -> Result<Layout, LayoutError>` | Lays the document out in its viewport. |
| `Layout::box_geometry(&Node) -> Option<BoxGeometry>` | The border box (`Rect`), margins, borders and padding (`Edges`) of the box an element generates; `content_box()` and `margin_box()` derive the other boxes. |
| `Layout::fragments(&Node) -> Vec<Fragment>` | The pieces of a text node or an inline box on the lines, with their line index and, for text, their character range. |
| `Layout::lines(&Node) -> Vec<Rect>` | The line boxes of a block that holds inline content. |
| `Layout::client_rects(&Node) -> Vec<Rect>` | `getClientRects()` of an element: one border box per line for an inline box, otherwise one. |
| `Layout::element_metrics(&Node) -> Option<ElementMetrics>` | The geometry an element reports to script: `bounding_client_rect`, `offset_parent` and the `offset_*`, `client_*` and `scroll_*` values, rounded as the engine rounds them. |
| `LayoutError` | `NoViewport`, or `Unsupported(what)`. |

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`cssstyle`](../cssstyle/README.md), [`svgdom`](../svgdom/README.md) (the layout box and display geometry headers), [`cssparse`](../cssparse/README.md), [`resload`](../support/resload/README.md), [`fontcore`](../support/fontcore/README.md), [`markdom`](../markdom/README.md) and [`textshape`](../support/textshape/README.md) (their test builds only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Inside: the C++ it compiles

69 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `layout/formattingContexts/inline/` | 26 | Inline layout: inline items, line building and breaking, line box geometry, the display content, text measuring and ruby; and `InlineFormattingContextAdapter`, which runs an inline formatting context where the block formatting context asks for one |
| `layout/formattingContexts/block/` | 8 | Block layout: the block formatting context, its geometry, quirks and margin collapsing, and the table wrapper |
| `layout/formattingContexts/table/`, `grid/` | 14 | The table and grid formatting contexts (the box builder builds tables; grids are compiled but not built yet) |
| `layout/formattingContexts/`, `layout/floats/` | 6 | The formatting context base and its geometry and quirks; float placement |
| `layout/`, `layout/layouttree/`, `layout/integration/` | 11 | The layout state and context, units, phases, the layout box tree, and the integration utilities the inline formatting context calls |
| `layout/rendererfree/` | 1 | `RendererFreeDocumentLayout`: layout boxes from the DOM and computed style, laid out from the initial containing block, and the geometry elements report to script |
| `platform/text/`, `rendering/` | 3 | Hyphenation (English, with the TeX patterns), the base text direction of a string, and the breakable positions of text: used only by layout |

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

Tests lay out parsed HTML with style sheets in an 800 x 600 viewport, with the Ahem test font ([tests/data](tests/data/README.md)) installed through a private fontconfig configuration, so every character is a square one em wide and text widths are exact:
[tests/block.rs](tests/block.rs) (stacking, sibling, parent and child, empty-block and negative margin collapsing, padding and borders, auto, fixed and percentage widths, `box-sizing`, min and max widths, auto margins, heights, relative positioning, `display: none` and `contents`, and the errors),
[tests/inline.rs](tests/inline.rs) (wrapping, white space, `pre`, `<br>`, `text-align`, inline boxes with padding, borders and margins, inline boxes across lines, taller text, inline-blocks and shrink-to-fit, anonymous blocks),
[tests/floats.rs](tests/floats.rs) (left and right floats, floats that do not fit, lines beside floats, a float in the middle of text, clearance, block formatting context roots, shrink-to-fit floats, floats from an earlier block),
[tests/positioned.rs](tests/positioned.rs) (insets against a positioned ancestor, right and bottom, stretching between insets, auto margins, shrink-to-fit, percentages, the static position, the initial containing block, fixed boxes and transformed ancestors, nested positioned boxes),
[tests/table.rs](tests/table.rs) (the cell grid, column widths from content, spacing and padding, centered tables, spans, header and footer groups, anonymous tables, missing cells, vertical alignment, `<col>` widths, and the errors),
[tests/replaced.rs](tests/replaced.rs) (canvas sizes and ratio, iframes, images with both sizes) and
[tests/metrics.rs](tests/metrics.rs) (client rects of blocks and inline boxes, offset parents and offsets, `<body>` and table rules, fixed boxes, the root element's client and scroll sizes, scroll sizes with overflowing, clipped and positioned descendants, elements without a box).

The example above runs as a documentation test.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, CC0 for some, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
