# boxlayout

WebKit's layout algorithms: block layout with margin collapsing, inline layout with line breaking, and floats, laying out a [`domtree`](../domtree/README.md) document styled by [`cssstyle`](../cssstyle/README.md) in a viewport you give. You read back the position and size of every box and of every piece of text on a line. No painting, page or window.

## What it is

Layout turns computed style into geometry: how wide each box is, where it goes, how its margins collapse with its neighbours', where lines of text break and how floats push them aside. WebKit has two layout engines. The older one is written into the renderer classes (`RenderBlockFlow::layoutBlock` and the like); the newer one, the layout formatting contexts ("LFC", `WebCore::Layout`), works on its own tree of layout boxes and does inline layout for every page today. This crate holds the newer one, the same C++ the browser runs: the block, inline, table and grid formatting contexts, floats, the layout box tree and the inline display geometry.

The browser builds its layout boxes from the render tree, which the style composer builds from the DOM. Neither the render tree nor the composer is a crate yet, so this crate builds the layout boxes straight from the DOM and each element's computed style (`RendererFreeDocumentLayout`), following the render tree's rules for the boxes it supports, and lays them out with the formatting contexts from the initial containing block. When `rendertree` and `stylecompose` have the renderers, they build the boxes instead (see [the plan](../../docs/plans/boxlayout.md)).

## What it takes and gives

| Takes | Gives |
|---|---|
| A document with computed style (`cssstyle`) and a viewport size (`cssstyle::set_viewport`) | The border box, margins, borders and padding of the box each element generates, in CSS pixels from the top left of the viewport |
| | The pieces of each text node and inline box on each line (with the range of characters for text) |
| | The line boxes of each block that holds inline content |

Supported: block containers (`block`, `flow-root`, `list-item` without its marker), inline boxes, `inline-block`, line breaks, text, floats, relative positioning, `display: none` and `display: contents`. A document that needs anything else (tables, flex, grid, ruby, replaced elements and form controls, fixed or sticky positioning, shadow trees, a block inside an inline box) gets `LayoutError::Unsupported` with the element named, instead of a wrong layout. Text is measured with the fonts of [`textshape`](../support/textshape/README.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `layout(&Document) -> Result<Layout, LayoutError>` | Lays the document out in its viewport. |
| `Layout::box_geometry(&Node) -> Option<BoxGeometry>` | The border box (`Rect`), margins, borders and padding (`Edges`) of the box an element generates; `content_box()` and `margin_box()` derive the other boxes. |
| `Layout::fragments(&Node) -> Vec<Fragment>` | The pieces of a text node or an inline box on the lines, with their line index and, for text, their character range. |
| `Layout::lines(&Node) -> Vec<Rect>` | The line boxes of a block that holds inline content. |
| `LayoutError` | `NoViewport`, or `Unsupported(what)`. |

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
markdom::parse_html_document(&doc, "<!DOCTYPE html><style>#a { height: 50px; margin-bottom: 20px } \
    #b { width: 50%; margin-top: 30px }</style><div id=a></div><div id=b></div>").unwrap();
let layout = boxlayout::layout(&doc).unwrap();
let b = layout.box_geometry(&doc.node().query_selector("#b").unwrap().unwrap()).unwrap();
// The body's 8px margin, #a's 50px, then the larger of the two margins between them.
assert_eq!((b.border_box.y, b.border_box.width), (8.0 + 50.0 + 30.0, 392.0));
```

A `Layout` describes the document as it was when laid out; lay it out again after a change.

## What C++ it compiles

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

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`cssstyle`](../cssstyle/README.md), [`svgdom`](../svgdom/README.md) (the layout box and display geometry headers), [`cssparse`](../cssparse/README.md), [`resload`](../support/resload/README.md), [`textshape`](../support/textshape/README.md), [`markdom`](../markdom/README.md) (its test build only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Build and test

```bash
cargo build -p boxlayout   # compiles
cargo test -p boxlayout    # links and passes
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests lay out parsed HTML with style sheets in an 800 x 600 viewport, with the Ahem test font ([tests/data](tests/data/README.md)) installed through a private fontconfig configuration, so every character is a square one em wide and text widths are exact:
[tests/block.rs](tests/block.rs) (13 tests: stacking, sibling, parent and child, empty-block and negative margin collapsing, padding and borders, auto, fixed and percentage widths, `box-sizing`, min and max widths, auto margins, heights, relative positioning, `display: none` and `contents`, and the errors),
[tests/inline.rs](tests/inline.rs) (10 tests: wrapping, white space, `pre`, `<br>`, `text-align`, inline boxes with padding, borders and margins, inline boxes across lines, taller text, inline-blocks and shrink-to-fit, anonymous blocks) and
[tests/floats.rs](tests/floats.rs) (8 tests: left and right floats, floats that do not fit, lines beside floats, a float in the middle of text, clearance, block formatting context roots, shrink-to-fit floats, floats from an earlier block).

## Status

**First part: builds and passes its tests on its own** (`margen-build boxlayout`, 2026-12-18: 32 tests, 31 in `tests/` and a doctest). What it does not do yet, and why, is in [STUBS.md](../../docs/STUBS.md) ("boxlayout"); the parts that follow are in [docs/plans/boxlayout.md](../../docs/plans/boxlayout.md).
