# boxlayout

**WebKit's layout algorithms: where every box and every line of text goes in a viewport you choose.**

[![Pipeline 3 of 4 · Layout](https://img.shields.io/badge/pipeline-3_of_4_%C2%B7_Layout-B6DE39?labelColor=181B17)](../../README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › Style › **Layout** › Paint (it reads the styles from [`cssstyle`](../cssstyle/README.md)). See the [pipeline graphic](../../README.md) at the top of the main README.

Layout turns computed style into geometry: how wide each box is, where it goes, how its margins collapse with its neighbours', where lines of text break and how floats push them aside. WebKit has two layout engines. The older one is written into the renderer classes; the newer one, the layout formatting contexts, works on its own tree of layout boxes and does inline layout for every page today. This crate holds the newer one, the same C++ the browser runs: the block, inline, table and grid formatting contexts, floats, the layout box tree and the inline display geometry.

The browser builds its layout boxes from the render tree. That tree is not a crate yet, so this crate builds the layout boxes straight from the DOM and each element's computed style, following the render tree's rules for the boxes it supports, and lays them out from the initial containing block. No painting, page or window. Stop here when you want box geometry for your own renderer: games, terminals, GPU interfaces.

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

Text is measured with the fonts of [`fontcore`](../support/fontcore/README.md), which read font files through the font backend your program installs: `textshape::install()` for the fonts on the machine. Without a backend every font is empty and text has no width. A `Layout` describes the document as it was when laid out; lay it out again after a change.

## What works today, and what is planned

**Works today** (the first part, tested on its own):

- Block containers (`block`, `flow-root`, and `list-item` without its marker), with margin collapsing, padding, borders, `box-sizing`, minimum and maximum sizes, auto margins and heights.
- Inline layout: line breaking and wrapping, white space and `pre`, `<br>`, `text-align`, inline boxes with padding, borders and margins across lines, and inline-blocks.
- Floats: left and right, clearance, lines beside floats, block formatting context roots.
- Relative positioning, `display: none` and `display: contents`.

**Planned.** A document that needs any of these gets `LayoutError::Unsupported` with the element named, instead of a wrong layout:

- Tables, flex, grid and ruby.
- Replaced elements and form controls (`<img>`, `<input>`, `<select>` and so on), which need image sizes from `imgcodec` and control metrics from the theme.
- Fixed and sticky positioning, shadow trees, a block inside an inline box.
- Generated content (`::before`, `::after`) and list markers, which come when `stylecompose` builds the boxes.
- `text-transform` and incremental layout (every call lays out the whole document).
- Vertical writing modes and right-to-left text: not tested yet, and the line placement is only right for left-to-right text.

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("boxlayout"); the parts that follow are in [docs/plans/boxlayout.md](../../docs/plans/boxlayout.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `layout(&Document) -> Result<Layout, LayoutError>` | Lays the document out in its viewport. |
| `Layout::box_geometry(&Node) -> Option<BoxGeometry>` | The border box (`Rect`), margins, borders and padding (`Edges`) of the box an element generates; `content_box()` and `margin_box()` derive the other boxes. |
| `Layout::fragments(&Node) -> Vec<Fragment>` | The pieces of a text node or an inline box on the lines, with their line index and, for text, their character range. |
| `Layout::lines(&Node) -> Vec<Rect>` | The line boxes of a block that holds inline content. |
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
| `layout/formattingContexts/table/`, `grid/` | 14 | The table and grid formatting contexts (compiled; the box builder does not build tables or grids yet) |
| `layout/formattingContexts/`, `layout/floats/` | 6 | The formatting context base and its geometry and quirks; float placement |
| `layout/`, `layout/layouttree/`, `layout/integration/` | 11 | The layout state and context, units, phases, the layout box tree, and the integration utilities the inline formatting context calls |
| `layout/rendererfree/` | 1 | `RendererFreeDocumentLayout`: layout boxes from the DOM and computed style, laid out from the initial containing block |
| `platform/text/`, `rendering/` | 3 | Hyphenation (none in this port), the base text direction of a string, and the breakable positions of text: used only by layout |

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
[tests/inline.rs](tests/inline.rs) (wrapping, white space, `pre`, `<br>`, `text-align`, inline boxes with padding, borders and margins, inline boxes across lines, taller text, inline-blocks and shrink-to-fit, anonymous blocks) and
[tests/floats.rs](tests/floats.rs) (left and right floats, floats that do not fit, lines beside floats, a float in the middle of text, clearance, block formatting context roots, shrink-to-fit floats, floats from an earlier block).

The example above runs as a documentation test.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, CC0 for some, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
