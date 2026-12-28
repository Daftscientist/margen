# paintlist

**WebKit's drawing vocabulary with no rasteriser: record drawing calls as a display list, dump it, replay it into any renderer.**

[![Pipeline 4 of 4 · Paint](https://img.shields.io/badge/pipeline-4_of_4_%C2%B7_Paint-B6DE39?labelColor=181B17)](../../README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › Style › Layout › **Paint** (the list your renderer, or [`pixpaint`](../pixpaint/README.md), draws). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

When WebKit paints, it calls a `GraphicsContext`: fill this rectangle, stroke this path, draw these glyphs, draw this image, clip, save and restore. A context either draws (the Skia one, in [`pixpaint`](../pixpaint/README.md)) or records: the recorder turns each call into an item of a `DisplayList`, with the state changes the call depends on recorded first. A list can be dumped as text and replayed into any other context, so a GPU renderer, a terminal renderer or a remote viewer can draw it with its own backend. Every answer comes from the engine's own code, so a list recorded here is the list WebKit records when it paints.

This crate holds that vocabulary and nothing that rasterises. Turning a list into pixels is a paint backend's job; the engine asks the installed backend for the few things only a rasteriser knows: whether a point is inside a path, image buffers, prepared glyph runs, the platform's form controls. The engine's null backend answers them without one. Stop here when you want to record or inspect what a page would draw and do the drawing yourself.

## Example

Record a red rectangle and read the list back as item names. A plain colour change is recorded as a compact item, then the fill. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p paintlist` runs it.

```rust
use paintlist::{GraphicsContext, Recorder};
use gfxtypes::Rect;
paintlist::install_null_backend();
let mut recorder = Recorder::new(100.0, 100.0);
recorder.set_fill_color([255, 0, 0, 255]);
recorder.fill_rect(Rect::new(10.0, 10.0, 20.0, 20.0));
let list = recorder.take();
// A plain colour change is recorded as the compact inline item, then the fill.
assert_eq!(list.item_names(), ["set-inline-fill-color", "fill-rect"]);
```

```bash
cargo test -p paintlist
```

## What it takes and gives

| Takes | Gives |
|---|---|
| Drawing calls on a recorder: state, transforms, clips, rectangles, paths, gradients, images, glyphs | A display list: its items by name, each item as the engine prints it, the whole list as text |
| A display list and another context | The list replayed into it, item by item, or drawn as the engine draws a nested list |
| Path elements | The path's elements as the engine walks them, its bounds, its text form |
| Pixels (blue, green, red, alpha) | A drawable image with its size, alpha and single colour |
| A window or an element, with the painters of [`paintcompose`](../paintcompose/README.md) installed | The display list of what it shows, and the size of the picture: `record(window_or_element)` of the [public API](../../docs/BINDINGS.md#the-public-api-decided-2026-12-21) |

## What works today, and what is planned

**Works today** (the first part, tested on its own):

- Recording rectangles, colour and full state changes, transforms (in the C++ API also a projection, for content seen in perspective, and the two steps of a backdrop filter: copy what is drawn so far, and draw the filtered copy), clips and saved states, paths, gradients (linear, radial, conic), glyphs and images, and dumping a list as text.
- Replaying a list into another context, including a nested list and a context that sends every call to two others.
- Paths, answered without a rasteriser for lines and curves.
- Drawing text: a string shaped with a font of `fontcore` (the `textshape` backend installed) is recorded as glyphs and replayed after the font's handles are gone.
- Images: a PNG decoded by `imgcodec` becomes a drawable image, recorded by reference.
- Pixels: replay into [`pixpaint`](../pixpaint/README.md)'s Skia surface draws the list.
- `record(window_or_element)`, as far as this crate goes: the interface a page painter implements (`PagePainter`), the C function and the Rust wrapper. Painting a page is the work of the crate above, [`paintcompose`](../paintcompose/README.md), which installs itself as the page painter. In the whole engine it is installed, and a recorded window is the engine's own picture pixel for pixel. In a program built from the crates nothing installs one yet, and `record` answers `RecordError::NoPagePainter`.

**Planned:**

- Recording a page in a program built from the crates. It waits for [`paintcompose`](../paintcompose/README.md) to build on its own, and for the `Window` of the [`margen`](../margen/README.md) crate to get its `Layout` engine, which is where `record` becomes a call in Rust, C, C++, Python and Bun. Simple pages (blocks, text, floats, borders, positioned boxes) go through [`boxpaint`](../boxpaint/README.md) today: [`examples/html-to-png`](../../examples/html-to-png/README.md) records its drawing commands into a display list.
- The Rust API for form controls, filters and image buffers. The models and the filter graph are here and image buffers record lists, but the Rust API does not offer them yet. Their painting is `pixpaint`'s.
- Drawable images straight from decoded frames, and colour spaces read from image profiles, which need a backend.
- Paths made of rectangles, rounded rectangles, ellipses and arcs, which need a backend to be walked, transformed or hit-tested.

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("paintlist"); the plan is in [docs/plans/paintlist.md](../../docs/plans/paintlist.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `GraphicsContext` | The drawing calls: `save`, `restore`, `translate`, `scale`, `rotate`, `set_fill_color`, `set_fill_gradient`, `set_stroke_color`, `set_stroke_thickness`, `set_alpha`, `fill_rect` (and `_with_color`, `_with_gradient`), `stroke_rect`, `clear_rect`, `fill_path`, `stroke_path`, `clip_rect`, `clip_path`, `draw_image`, `draw_glyphs`, `draw_display_list` |
| `Recorder` | A context that records; `take()` gives the list so far |
| `Bifurcated` | A context that sends every call to two others |
| `DisplayList` | `len`, `item_name`, `item_names`, `item_text`, `to_text(TextOptions)`, `replay(context)` |
| `Path`, `PathElement` | Building (`move_to`, `line_to`, `quad_to`, `cubic_to`, `close`, `add_rect`, `add_ellipse_in_rect`, `transform`) and reading (`elements`, `bounding_rect`, `fast_bounding_rect`, `contains`, `to_text`) |
| `Gradient`, `Spread` | Linear, radial and conic gradients with colour stops |
| `Image` | A drawable image from pixels (`from_bgra`), with `size`, `has_alpha`, `single_color` |
| `PaintFont` | A font to draw glyphs of, of a font cascade (`TextPainting::primary_paint_font`, on `fontcore::FontCascade`) |
| `install_null_backend`, `has_backend` | The engine's null paint backend, which replay needs when no rasteriser is installed |
| `record`, `Recording`, `RecordError`, `has_page_painter` | A window or an element painted into a display list by the installed page painter, with the size of the picture in CSS pixels. `record` is `unsafe`: it takes the engine's handle of the window or element (`sys::margen_paintlist_target`, the pointer every handle of the web API holds), which this crate cannot check. Without a page painter the handle is not read and the answer is `RecordError::NoPagePainter`; something that has no picture (a null handle, a text node, an element with `display: none`) gives `RecordError::NotPaintable` |

**Threading.** Every native call runs on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares. The handles can move between threads.

Replaying needs a paint backend installed (the null one will do): without one the Rust API panics with a message.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`gfxtypes`](../internal/gfxtypes/README.md) (geometry, colours, colour spaces, transforms, paths, filter operations, the drawing value enums and `PaintFont`), [`webdata`](../internal/webdata/README.md), [`resload`](../support/resload/README.md) (`SharedBuffer` and `ImageObserver`), [`fontcore`](../support/fontcore/README.md) (the font cascades whose text it draws: `FontCascade::drawText` is compiled here), [`textshape`](../support/textshape/README.md) and [`imgcodec`](../support/imgcodec/README.md) (their test builds only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | No system library is needed beyond WTF's. |

No Skia, font, decoder, DOM, style or rendering header is on the include path.

## Inside: the C++ it compiles

`build.rs` compiles `native/sources.txt` and `shim/paintlist_ffi.cpp` with the include roots of `resload`, `webdata`, `gfxtypes` and `margen-wtf` only.

| Area | Engine code |
|---|---|
| The context | `GraphicsContext` (abstract), `GraphicsContextState`, `NullGraphicsContext`, `BifurcatedGraphicsContext`, `GraphicsStyle`, `SourceBrush`, `SourceImage` |
| The display list | `DisplayList::DisplayList`, its items (`DisplayListItems`), `Recorder` and `RecorderImpl`, `ImageBufferDisplayListBackend` |
| Paths | `PathUtilities`. `Path`, `PathImpl`, `PathStream`, `PathTraversalState` and the segments are `gfxtypes`': paths are values, and the backend's platform path is installed there (`PathBackend.h`) when a paint backend is |
| Paint sources | `Gradient`, `GradientColorStops`, `Pattern`, `GeneratedImage` and its kinds |
| Images | `Image` (abstract), `NativeImage` (a handle over a `NativeImageBackend`), `ImageBuffer` and its backend interface, `PixelBuffer` and the portable pixel conversions |
| Filters | The `FilterEffect` graph (`FEBlend` to `FETurbulence`, the light sources, `SourceGraphic`, `SourceAlpha`); appliers come from the backend. The filter operation list a CSS `filter` value becomes (`FilterOperation`, `FilterOperations`) and the blur outset arithmetic are `gfxtypes`' |
| Form controls | The `ControlPart` models and `ControlFactory`, which asks the backend for the platform's controls |
| The backend registry | `PaintBackend`, `NullPaintBackend`, `PreparedGlyphRun`, `NativeImageBackend` |
| The page painter | `PagePainter`: the interface through which a crate above paints a window or an element into a context, `installPagePainter` and `recordPage`. The target is the engine's `EventTarget`, declared and never included, so no DOM header comes in |


The C functions that Rust calls in the C++ are declared once, in [include/margen/paintlist.h](include/margen/paintlist.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo test -p paintlist
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

- `tests/display_list.rs`: rectangles, colour and full state changes, transforms, clips and saved states, paths (elements, bounds, transforms, recorded as values), gradients (linear, radial, conic) and a checked-in dump ([tests/data/display_list.txt](tests/data/display_list.txt)).
- `tests/text.rs`: a string shaped through the `textshape` backend with the Ahem test font ([tests/data/Ahem.ttf](tests/data/Ahem.ttf), the same file as `textshape`'s), drawn as glyphs, recorded with its font and replayed after the font's handles are gone.
- `tests/image.rs`: a PNG decoded by `imgcodec` becomes a drawable image; drawing it records it by reference.
- `tests/replay.rs`: a replayed list records the same items; a nested list stays one item; a bifurcated context records into both contexts.
- `tests/backend.rs` and `tests/no_backend.rs`: paths answer without a rasteriser, the null backend installs once, and replay without a backend is refused with a message.
- `tests/no_page_painter.rs`: without the painters, `record` says that a page painter is missing and names the crate to add.
- `tests/boundary.rs`: every file is recorded once, includes stay in this crate and the crates below it, and the linked test program holds no Skia, font, decoder, DOM, style or rendering code.

The example above runs as a documentation test. Turning the lists into pixels (a Skia raster surface, checked pixel by pixel) is tested with the Skia backend, in [`pixpaint`](../pixpaint/README.md).

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, CC0 for some, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
