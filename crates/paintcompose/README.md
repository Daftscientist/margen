# paintcompose

**WebKit's own painters: a laid-out page, or one element of it, becomes a display list with everything a browser paints.**

[![Pipeline step 4 of 4: Paint](https://img.shields.io/badge/pipeline-4_of_4_%C2%B7_Paint-B6DE39?labelColor=181B17)](../../README.md)
[![Status: runs in the whole engine, not yet on its own](https://img.shields.io/badge/status-runs_in_the_whole_engine-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![C++](https://img.shields.io/badge/C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-owns)

Where it sits: Document › Style › Layout › **Paint**, between the laid-out boxes ([`rendertree`](../rendertree/README.md), [`boxlayout`](../boxlayout/README.md)) and the display list ([`paintlist`](../paintlist/README.md)) that [`pixpaint`](../pixpaint/README.md) or your own renderer draws. The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

Layout says where every box and every line of text is. Painting decides what is drawn there, and in which order. WebKit walks the page layer by layer (stacking contexts, `z-index`, positioned boxes, floats), and for each box draws its background, border, shadows, outline, images, text and text decorations, under the clips, transforms, opacity, blending, masks and filters that apply to it. This crate is that code, taken from WebKit as it is: browsers ship it, so pages look the way they do in a browser.

The painters draw into `paintlist`'s abstract graphics context and never name a rasteriser. Painting into a recorder gives a display list; that is `record(window_or_element)` of the [public API](../../docs/BINDINGS.md#the-public-api-decided-2026-12-21).

> **Not usable on its own yet.** The painters are the paint half of WebKit's renderer classes. [`rendertree`](../rendertree/README.md) compiles and links those classes on its own since rendertree v2, but the painters still include 27 headers that no crate owns, so `cargo build -p paintcompose` compiles none of this crate's C++ and the crate has no Rust API. The code is built, linked and tested as part of the whole engine by the engine job, which every change must keep green ([docs/TESTING.md](../../docs/TESTING.md)). A program built from the crates paints simple pages with [`boxpaint`](../boxpaint/README.md) meanwhile ([`examples/html-to-png`](../../examples/html-to-png/README.md)).

## What it takes and gives

| Takes | Gives |
|---|---|
| A window: a laid-out document and its viewport | The display list of what the window shows, at its scroll position. The picture has the size of the viewport. The window's own scrollbars are not in it; scrollbars of boxes inside the page are |
| An element | The display list of the element alone: its box and what its descendants draw, with nothing of the page behind it. The picture has the size of the element's box together with its positioned descendants, as WebKit sizes an element's image; what is drawn outside that rectangle (a shadow, an outline) is cut off |
| A graphics context of `paintlist` | The same drawing, into any context: a recorder, a rasteriser, your own |

Style and layout are brought up to date before painting, so a list always shows the document as it is now. Something that cannot be painted (a text node, a document, an element with `display: none` or outside a document) gives an error and not an empty list.

## What works today, and what is planned

**Works today, in the whole engine.** The engine job builds this crate's files with the rest of the engine and runs these checks:

| What | Checked by |
|---|---|
| The display list of a window is the engine's own picture: drawn into a bitmap, the list gives the pixels the engine paints directly, pixel for pixel, for every page of the test ² | `margen_paintcompose_plumbing` ¹ |
| Each family paints what its CSS says, checked on pixels whose colour follows from the CSS by arithmetic: backgrounds (colour, `background-clip`, an image layer over a colour, sized and placed), borders and `border-radius` (a circle, a rounded frame), `box-shadow` (offset, spread, inset, blur) and `text-shadow`, linear and radial gradients with hard stops, images (`<img>` scaled, `object-fit`, a repeated background image), transforms (translate, rotate, scale, `transform-origin`, one inside another), clipping (`overflow`, rounded `overflow: hidden`, `clip-path`, `clip`), `opacity` (a box and its child as one group), `mix-blend-mode` and see-through colours, masks, filters (`invert`, `opacity`, `drop-shadow`, `blur`), and text decoration (underline, overline, line-through, their colour and thickness) | `margen_paintcompose_plumbing` ¹ |
| SVG: one drawing (a rect, a stroked path, a gradient, a clip path, a mask, a see-through group, text) in a page, recorded alone as an element, and as an SVG document of its own, checked the same way. In the list it stays shapes and glyphs; only the mask is a picture | `margen_paintcompose_plumbing` ¹ |
| The list holds the drawing in painting order: a background, then the clip of its box, then the text inside; a transparency layer around a see-through box; a gradient, an image and a transform as items of their own | `margen_paintcompose_plumbing` ¹ |
| One element is recorded alone: the picture has its size, the page behind it is not painted, a child placed outside its parent is in the parent's picture, an inline element works, and a change to the document shows in the next recording. A text node, a document, an element with `display: none` and an element outside a document are refused | `margen_paintcompose_plumbing` ¹ |
| A scrolled window records what it shows; an element's picture does not depend on the scroll position | `margen_paintcompose_plumbing` ¹ |
| The six reference pages of `boxpaint` that are set in the Ahem test font (text, boxes, floats, stacking, inline, overflow) pass `boxpaint`'s own checks, at scale 1 and 2. In two places WebKit paints differently, and the check follows WebKit ³ | `margen_paintcompose_plumbing` ¹; [tests/boundary.rs](tests/boundary.rs) keeps the pages equal to [`examples/html-to-png/tests/pages`](../../examples/html-to-png/tests/pages) |
| Layers in space: `perspective`, `transform-style: preserve-3d`, depth order (planes that cross are split), `backface-visibility: hidden` | The reference tests of `css/css-transforms` |
| Masks: images, gradients and `<mask>` elements as mask layers, `mask-clip: no-clip`, `clip-path` on boxes and on inlines | The reference tests of `css/css-masking`. Most of those that still fail are masks and clip paths on SVG elements |
| `backdrop-filter`: what is behind an element is copied, filtered and drawn inside its box. A backdrop reaches back to the nearest ancestor with opacity, a filter, a mask or blending, and the recorded list gives the same picture | `margen_paintcompose_plumbing` ¹ and the reference tests of `css/filter-effects` |
| Outlines with a negative `outline-offset`, down to the middle of the box, and around SVG groups | `margen_paintcompose_plumbing` ¹ and the reference tests of `css/css-ui` |
| Pages paint as their references do | The web-platform-tests in the row "CSS painting and effects" of the [README's table](../../README.md#web-platform-tests-results), which has the current numbers. WebKit's own painting tests (`fast/backgrounds`, `fast/borders`, `fast/box-shadow`, `fast/gradients`, `fast/images`, `css3/filters`, `css3/masking`, `css3/blending` and nine more directories): 264 of 297 pass. A test that passes and stops passing fails the run |
| Pages render the same as before | The feature tests, the rest of the web-platform-tests subset and the other LayoutTests, all of which paint through this code |

¹ This crate's own engine test, [native/Source/Margen/paintcompose_plumbing.cpp](native/Source/Margen/paintcompose_plumbing.cpp).

² One pixel is left out of that comparison on windows whose content scrolls: the engine's direct picture has a stray pixel in the top left corner, drawn after the page's content by the step that paints the window's scrollbars. The list does not have it.

³ The dark and light sides of `groove`, `ridge`, `inset` and `outset` borders (WebKit lightens and darkens the colour by a third; `boxpaint` uses two thirds of it), and underlines and overlines, which WebKit stops short of the letters they would cross (`text-decoration-skip-ink: auto`) where `boxpaint` draws through.

**Works today, in this crate alone.** Only its boundary is tested ([tests/boundary.rs](tests/boundary.rs)): every file is recorded once; no other crate includes a painter header; the painters include nothing but their own headers, headers of the crates below them, and the 27 headers that no crate owns yet ([unclaimed-headers.tsv](unclaimed-headers.tsv)); and no painter includes a header of Skia or Cairo.

**Planned:**

- **Building and linking on its own.** `rendertree` builds the renderer classes on its own now ([docs/plans/rendertree.md](../../docs/plans/rendertree.md)); what is left is an owner for the 27 unowned headers. Then this crate gets a build script like the other C++ crates, depends on `rendertree`, `boxlayout` and `paintlist`, and installs itself as `paintlist`'s page painter when it is linked.
- **The six painter files that are not here yet**: `TextBoxPainter`, `StyledMarkedText`, `GlyphDisplayListCache`, `RenderLayerFilters`, `CSSFilterRenderer` and `SVGTextBoxPainter`. No file of `rendertree` includes their headers any more (rendertree v2), so they can move here; until then the engine job builds them from `webkit/` as before.
- **`record` on the `Window`**, in Rust, C, C++, Python and Bun. The C function is there (`margen_paintlist_record` in `paintlist`) and takes the handles the web API gives; the [`margen`](../margen/README.md) crate's `Window` gets it with its `Layout` engine.
- **Replacing `boxpaint`.** [`examples/html-to-png`](../../examples/html-to-png/README.md) paints with `boxpaint` because it lays out with `boxlayout` and no render tree. When this crate links, the example paints with it, and `boxpaint` is retired with its tests kept.
- **The rest of painting that is still outside the crate**: the form control drawing of `RenderTheme`, custom scrollbars, and the compositor (layer backings, tiles, accelerated animations), which is for hosts that composite on a GPU.

**Not painted yet, or not as the specifications ask:** `border-shape`, parts of `corner-shape` (24 of its 56 tests pass), 3D transforms inside SVG drawings, and parts of `mask` and `clip-path` on SVG elements. The causes, test by test, are groups 126 to 141 of the [conformance gap list](../../docs/plans/conformance-gaps.md).

The precise limits are in [docs/STUBS.md](../../docs/STUBS.md) ("paintcompose" and "Painting gaps"); the plan is in [docs/plans/paintcompose.md](../../docs/plans/paintcompose.md).

## Rust API

None yet. [src/lib.rs](src/lib.rs) holds the crate's description only. The call a program makes is [`paintlist::record`](../paintlist/README.md#rust-api), which asks the page painter this crate installs.

## Crates it pulls in

None today: nothing of it is compiled by Cargo. Its C++ includes headers of [`boxlayout`](../boxlayout/README.md), [`rendertree`](../rendertree/README.md), [`animtimeline`](../animtimeline/README.md), [`cssstyle`](../cssstyle/README.md), [`svgdom`](../svgdom/README.md), [`markdom`](../markdom/README.md), [`domtree`](../domtree/README.md), [`htmlparse`](../htmlparse/README.md), [`cssparse`](../cssparse/README.md), [`paintlist`](../paintlist/README.md), [`imgcodec`](../support/imgcodec/README.md), [`textshape`](../support/textshape/README.md), [`fontcore`](../support/fontcore/README.md), [`resload`](../support/resload/README.md) and the internal crates below them, and those become its dependencies when it builds on its own. It includes nothing of [`pixpaint`](../pixpaint/README.md) or Skia: which rasteriser draws the list is the program's choice.

## Inside: the C++ it owns

89 `.cpp` files and 18 headers under `native/Source/WebCore/`, listed in [native/sources.txt](native/sources.txt), and the engine test under `native/Source/Margen/`:

| Files | What |
|---|---|
| `paint/compose/PageRecorder` | The entry: paints a window or an element the way WebKit paints a snapshot of a page (layers flattened, images decoded before they are drawn), and installs itself as `paintlist`'s page painter |
| `paint/g5/h`, `paint/g5/q` | Layer painting: `RenderLayer::paint`, stacking order, clips, transforms, opacity, filters and masks of a layer, layers in space (`DepthSortedPlanes.h` orders them from back to front), and the scrollbars and resizer of a scrollable box |
| `paint/g5/a1` to `b4`, `f`, `g`, `m`, `t`, `i1`, `modern`, `ud`, `v` | The paint halves of the renderer families: objects and elements, boxes and box decorations, blocks and their floats, flex and grid containers, multi-column sets, tables, inline boxes and lines, and the view. `b3/GapRulePainter` paints the rules in the gaps of grid, flex, grid lanes and multi-column containers, between the background and the items |
| `paint/g5/c`, `paint/g5/e` | List markers, list boxes, the file upload control, scrollbar parts; images, replaced content and embedded views |
| `paint/g5/svg-geo`, `paint/g5/svg-res` | SVG: shapes, images, containers, text, and the paint servers, clippers, maskers, markers and filters |
| `rendering/BackgroundPainter`, `BorderPainter`, `NinePieceImagePainter`, `OutlinePainter` | Backgrounds with their layers, borders with every style and radius, border images, outlines and focus rings |
| `rendering/TextPainter`, `TextDecorationPainter`, `TextPaintStyle`, `InlineBoxPainter`, `EllipsisBoxPainter`, `layout/integration/inline/LayoutIntegrationInlineContentPainter` | Text: glyph runs, shadows, emphasis marks, the colours text is painted in, underlines and the other decoration lines, inline box decorations, the ellipsis of clipped text, and the lines of a block. The painter of one text box (`TextBoxPainter`, and `SVGTextBoxPainter` for SVG text) is one of the six files not here yet |
| `rendering/ImageQualityController`, `TransformPaintScope` | Helpers: image scaling quality, and the scope that applies a box's transform while it is painted |
| `paint/compose/IntegratedCompositing`, `PaintCompositingClient` | The interface through which painting reaches a compositor, and the engine's implementation of it |

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate; headers that belong to a lower crate are reached through that crate. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3: the painters from `rendering/`, and the paint halves from the renderer files they were split out of.

## Build and test

```bash
cargo test -p paintcompose        # the boundary tests; compiles no C++
scripts/margen-engine             # the whole engine with this crate's code, and every check in the table above
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). `scripts/margen-engine` runs on a remote builder; see [docs/TESTING.md](../../docs/TESTING.md).
