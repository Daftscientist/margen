# boxpaint

**What a laid-out page draws, and in which order: boxes in, drawing commands out, in CSS painting order.**

[![Pipeline step 4 of 4: Paint](https://img.shields.io/badge/pipeline-4_of_4_%C2%B7_Paint-B6DE39?labelColor=181B17)](../../README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Pure Rust](https://img.shields.io/badge/pure-Rust-353C2D?labelColor=181B17)](#build-and-test)

Where it sits: Document › Style › Layout › **Paint** (the step before the pixels). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

Painting a page has two halves. One knows CSS: which box is in front of which, where a background stops, how a border's corners join, which boxes an `overflow: hidden` cuts. The other knows pixels: how to fill a rectangle or draw a glyph. This crate is the first half, as a function from plain data to plain data:

```text
BoxTree  ──  paint(&tree, &options)  ──▶  Vec<PaintItem>
```

Nothing in it knows about the DOM, a style engine, a layout engine, fonts or a graphics library. The program around it fills a `BoxTree` from whatever laid the page out and hands each `PaintItem` to whatever draws. In Margen that is [`boxlayout`](../boxlayout/README.md) on one side and [`paintlist`](../paintlist/README.md) on the other; [`examples/html-to-png`](../../examples/html-to-png/README.md) joins them.

It is the first crate of Margen that is new code and not WebKit's: safe Rust, `core` and `alloc` only (no `std`, no `unsafe`, no dependencies), licensed `MIT OR Apache-2.0`.

Stop here when you want the drawing commands of a page for your own renderer: a GPU renderer, a terminal, a game.

## Example

A paragraph with a yellow background, a red border and one line of text. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p boxpaint` runs it.

```rust
use boxpaint::{paint, BorderSide, BoxTree, Color, Edges, PaintBox, PaintItem, PaintOptions, Rect, TextFragment};

let canvas = Rect::new(0.0, 0.0, 300.0, 100.0);
let mut tree = BoxTree::new(canvas, PaintBox::block(canvas));

// A paragraph with a yellow background and a red border, holding one line of text.
let mut paragraph = PaintBox::block(Rect::new(10.0, 10.0, 280.0, 30.0));
paragraph.background = Color::rgb(255, 255, 0);
paragraph.border = Edges::all(BorderSide::solid(2.0, Color::rgb(255, 0, 0)));
let paragraph = tree.append(tree.root(), paragraph);
let line = TextFragment { rect: Rect::new(12.0, 12.0, 100.0, 20.0), baseline: 28.0, line: 0 };
let text = tree.append(paragraph, PaintBox::text(vec![line], Color::BLACK, 16.0));

let items = paint(&tree, &PaintOptions::default());
// The background first, then the four sides of the border, then the text on top.
assert_eq!(items.len(), 6);
assert_eq!(items[0], PaintItem::Rect { rect: Rect::new(10.0, 10.0, 280.0, 30.0), color: Color::rgb(255, 255, 0) });
assert!(matches!(items[5], PaintItem::Text { text: id, fragment: 0, .. } if id == text));
```

```bash
cargo test -p boxpaint
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A tree of boxes (`BoxTree`): block boxes and inline-blocks with a border box, inline boxes with one piece per line, text with its runs per line | A list of `PaintItem`s, in the order they are drawn: rectangles, four-cornered shapes (for border joins), ellipses (for dots), text runs, and pairs that open and close a clip or an opacity group |
| For each box, the style that painting reads: background colour and clip, the four border sides, padding, position, float, `z-index`, opacity, overflow clipping, visibility, text colour and decoration | Coordinates in the same CSS pixels as the input, with edges moved onto whole device pixels |
| The size of the picture and the device pixel ratio | |

A text item names the run (box and index) and where its baseline starts; the caller, who has the characters and the font, draws it.

## What works today, and what is planned

**Works today** (the first part, tested on its own):

| CSS | How |
|---|---|
| Painting order (CSS 2 appendix E) | Per stacking context: its own background and border, descendants with negative `z-index`, backgrounds and borders of blocks in the flow, floats, then inline content line by line (inline boxes' backgrounds and borders, then text), positioned descendants and those with `z-index: 0` in tree order, descendants with positive `z-index` |
| Stacking contexts | Made by a positioned box with a `z-index` and by `opacity` below 1; a float, an inline-block and a positioned box with `z-index: auto` are painted as a whole without being one |
| The canvas background | The root element's background, or the body's when the root has none, covers the whole picture |
| `background-color`, `background-clip` | Border box, padding box or content box |
| Borders | `solid`, `double`, `dashed`, `dotted`, `groove`, `ridge`, `inset`, `outset`; sides of different colour or style join diagonally; an inline box that breaks over lines has no side border where it continues |
| Text runs and `text-decoration-line` | `underline` and `overline` under the text, `line-through` over it; a decoration is drawn on the text of all descendants in the decorating box's colour, and stops at floats, positioned boxes and inline-blocks |
| `overflow` other than `visible` | Clips descendants to the padding box, except positioned descendants whose containing block is outside the clipping box |
| `opacity` | An opacity group around the stacking context |
| `visibility: hidden` | The box draws nothing; its visible descendants still do |
| Device pixels | Box edges and border widths are snapped to whole device pixels so that edges are sharp at any scale; a border never vanishes below one device pixel |

**Planned:** background images and gradients, rounded corners (`border-radius`), `box-shadow`, `outline`, `text-shadow`, decoration styles other than a solid line (`wavy`, `dashed`...), list markers, images and form controls, transforms, filters, `clip-path`, masks, `mix-blend-mode`, and scrolling (an `overflow: scroll` box is clipped at its start position). All of these are painted by [`paintcompose`](../paintcompose/README.md), WebKit's own painters, which today run in the whole engine only. Each is listed with its owner in [docs/STUBS.md](../../docs/STUBS.md).

**Next to WebKit's painters.** `paintcompose` passes this painter's reference pages on the whole engine (the six pages of [`examples/html-to-png`](../../examples/html-to-png/README.md) set in the Ahem font, with the checks of that example's tests). They differ in two places, where CSS leaves the choice to the engine. The shades of `groove`, `ridge`, `inset` and `outset` borders are the border colour and two thirds of it here (a black border looks flat); WebKit lightens and darkens the colour by a third of full brightness. Underlines and overlines are drawn straight through here; WebKit stops them short of the letters they would cross (`text-decoration-skip-ink: auto`). When `paintcompose` builds on its own (it waits for `rendertree` to build the renderers on its own), the example paints with it and this crate is retired, with its tests kept ([docs/DECISIONS.md](../../docs/DECISIONS.md), "2026-12-22: paintcompose is a crate now"). Until then this crate is how a program built from the crates paints.

## Rust API

| Item | What it does |
|---|---|
| `paint(&tree, &options)` | The drawing commands of a tree, in painting order |
| `PaintOptions` | The device pixel ratio |
| `BoxTree` | The input: `new(canvas, root_box)`, `append(parent, box)`, `set_body(id)` |
| `PaintBox` | One box: its `BoxKind` and its painting style; `PaintBox::block`, `inline_block`, `inline`, `text` start one with nothing to paint |
| `BoxKind` | `Block`, `InlineBlock`, `Inline` (pieces per line, `InlineFragment`) or `Text` (runs per line, `TextFragment`) |
| `BorderSide`, `BorderStyle`, `BackgroundClip`, `Position`, `TextDecoration` | The style values |
| `PaintItem` | The output: `Rect`, `Quad`, `Ellipse`, `Text`, `PushClip`/`PopClip`, `PushOpacity`/`PopOpacity` |
| `Rect`, `Point`, `Edges`, `Color` | Geometry and colour as plain numbers |

## Crates it pulls in

None. `boxpaint` has no dependencies, not even other Margen crates, so a program that only wants painting order links no engine code. The program that uses it joins it to the crates around it ([`examples/html-to-png`](../../examples/html-to-png/README.md)).

## How it was written

The decision record ([docs/DECISIONS.md](../../docs/DECISIONS.md), 2026-12-21) says new code is safe Rust and names Servo's display list builder as the reference for this painter. Three sources were compared:

| Source | What it would bring | Why not taken as code |
|---|---|---|
| WebKit's painters (`RenderBlock::paint`, `RenderLayer::paintLayer`, `BorderPainter`, `InlineBoxPainter`...) | Every CSS painting feature, as browsers ship it | They are methods of the render tree and its layers, which this path leaves out on purpose (`boxlayout` lays out without it). They are the [`paintcompose`](../paintcompose/README.md) crate, which paints a page that has a render tree |
| Servo's display list builder (`layout/display_list/`, MPL-2.0) | A painter written against a fragment tree, close to this crate's shape | It walks Servo's own fragment tree and style structs and emits WebRender display items; taking a file means taking those types too, or rewriting every line that touches them. No file could be ported as it is |
| New code from the CSS specifications | Exactly the input and output this crate needs, no dependencies | Chosen. Servo's builder is the reference for the structure only, as its design is publicly described: one pass per stacking context that sorts children into the sections of appendix E, and a clip chain kept apart from the stacking order. None of its source was copied, or open while this crate was written |

So **no file was ported**: there is no MPL-2.0, LGPL or BSD code in this crate, and nothing to record under ported files. The behaviour follows CSS 2.2 appendix E (painting order), CSS Backgrounds and Borders 3 (backgrounds, borders, the canvas background), CSS Text Decoration 3 (which boxes a decoration covers) and CSS Overflow 3 (what a clip covers).

## Build and test

```bash
cargo test -p boxpaint
```

The crate has no native code, so it builds and tests in a second on any machine, and it builds for a target with no operating system (`cargo build -p boxpaint --target thumbv7em-none-eabihf`). Unit tests cover the geometry and the borders; [tests/order.rs](tests/order.rs) the painting order and stacking, [tests/inline.rs](tests/inline.rs) lines, inline boxes and text decoration, [tests/clip.rs](tests/clip.rs) clipping and opacity groups. The crate is tested end to end, against pixels, by [`examples/html-to-png`](../../examples/html-to-png/README.md).

## License

`MIT OR Apache-2.0` ([LICENSE-MIT](LICENSE-MIT), [LICENSE-APACHE](LICENSE-APACHE)), as the decision record sets for new, independently implemented crates.
