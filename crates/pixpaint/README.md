# pixpaint

**WebKit's Skia paint backend: turns display lists and drawing calls into pixels on the CPU.**

[![Pipeline 4 of 4 · Paint](https://img.shields.io/badge/pipeline-4_of_4_%C2%B7_Paint-B6DE39?labelColor=181B17)](../../README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › Style › Layout › **Paint** (the last step: pixels). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

[`paintlist`](../paintlist/README.md) holds the drawing vocabulary (`GraphicsContext`, paths, gradients, patterns, images as handles, the filter graph, the form control models, the display list) and asks an installed paint backend for what only a rasteriser knows. This crate is that backend for Skia, as WebKitGTK uses it, in the CPU-only configuration. A display list recorded in `paintlist` can be replayed into a raster surface here, and the same drawing calls that record a list draw pixels.

Stop here when you want a picture: draw a list into a surface and read the pixels, or write them to an image file with your own encoder. No GPU, compositing, DOM, style, rendering or page code is involved.

## Example

Record a red square, replay it into a 20 by 20 surface and read two pixels back. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p pixpaint` runs it.

```rust
use gfxtypes::Rect;
use paintlist::{GraphicsContext, Recorder};
let mut recorder = Recorder::new(20.0, 20.0);
recorder.fill_rect_with_color(Rect::new(5.0, 5.0, 10.0, 10.0), [255, 0, 0, 255]);
let list = recorder.take();

let mut surface = pixpaint::Surface::new(20, 20).expect("a 20 x 20 surface");
list.replay(&mut surface);
assert_eq!(surface.pixel(10, 10), [255, 0, 0, 255]);
assert_eq!(surface.pixel(2, 2), [0, 0, 0, 0]);
```

```bash
cargo test -p pixpaint
```

## What it takes and gives

| Takes | Gives |
|---|---|
| Drawing calls, or a recorded display list | Pixels in a raster surface: red, green, blue, alpha, read back from the image buffer |
| Pixels decoded by an image decoder (blue, green, red, alpha) | An image the Skia context draws |
| A text run painted by `textshape`, or glyphs of a `textshape` font | The glyphs drawn |

## What works today, and what is planned

**Works today** (the first part, tested pixel by pixel):

- Filled and stroked rectangles and paths, linear gradients, transforms (translation, scale, rotation), rectangle and path clips, and nested lists, drawn directly or replayed.
- Images: a decoded PNG drawn at three times its size and at its own size.
- Text: glyph runs drawn as solid boxes with the Ahem test font, from a recorded list, directly under a transform, and painted as a text run by `textshape`.

**Planned:**

- Painting every kind of page in a program built from the crates: [`paintcompose`](../paintcompose/README.md), WebKit's own painters, turns a laid-out document into the display list this crate draws. It runs in the whole engine today and builds on its own once `rendertree` builds the renderers on its own. Simple pages (blocks, text, floats, borders, positioned boxes) already reach it through [`boxpaint`](../boxpaint/README.md) and `paintlist` in [`examples/html-to-png`](../../examples/html-to-png/README.md).
- GPU drawing and compositing, which stay outside this crate. An optional `gpu` feature is designed in [docs/plans/pixpaint.md](../../docs/plans/pixpaint.md); an accelerated buffer request gives an unaccelerated one for now.
- Filters, patterns, shadows and form controls: they are compiled and linked, but the Rust API does not offer them and no test checks them yet.
- Radial and conic gradients, colour spaces other than sRGB, drawing in perspective and backdrop filters (a filtered copy of what the surface shows so far) are not yet checked by a pixel test of this crate. The web-platform-tests and `paintcompose`'s test in the whole engine check them.
- Encoding images (PNG, JPEG, WebP): the Skia build has no encoders, so encoding gives nothing. The tests write their PNG with a small writer of their own.

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("pixpaint").

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `install`, `is_installed` | Installs the Skia backend as the process's paint backend (it also installs itself when the program starts); whether it is the installed one |
| `Surface` | A raster surface (`new(width, height)`) that is a `paintlist::GraphicsContext`: draw into it, or replay a list into it; `size`, `pixels`, `pixel` |
| `image_from_bgra` | An image the backend draws, from decoded pixels |

Images a host wraps itself with `paintlist::Image::from_bgra` are not drawn by the Skia context, which draws only its own backend's images; make them with `image_from_bgra`.

**Threading.** Every native call runs on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`paintlist`](../paintlist/README.md) (with [`resload`](../support/resload/README.md), [`webdata`](../internal/webdata/README.md) and [`gfxtypes`](../internal/gfxtypes/README.md) below it), [`textshape`](../support/textshape/README.md) (glyph runs are drawn from the Skia form of a font, `FontSkia.h`, and the raster surfaces take the font render options in Skia's types, `FontRenderOptionsSkia.h`), [`fontcore`](../support/fontcore/README.md), [`imgcodec`](../support/imgcodec/README.md) (only the decoded frame type, which the backend wraps as an image), [`margen-skia`](../internal/margen-skia/README.md), [`margen-wtf`](../internal/margen-wtf/README.md) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

No GPU, compositing, DOM, style, rendering or page code is on the include path: the GPU half of WebKit's Skia code (accelerated buffers, the painting engine, compositing layers) stays outside.

## Inside: the C++ it compiles

`build.rs` compiles `native/sources.txt` and `shim/pixpaint_ffi.cpp` with the include roots of `imgcodec`, `textshape`, `paintlist`, `gfxtypes` and `margen-wtf` and the headers `margen-skia` publishes. `MARGEN_NATIVE_ONLY=<substring>` compiles only the matching translation units, for a quick compile check.

| Area | Engine code |
|---|---|
| The backend | `SkiaPaintBackend`, which installs itself into `paintlist`'s registry (`installSkiaPaintBackend`) |
| The raster context | `GraphicsContextSkia`, drawing on an `SkCanvas` |
| Image buffers | `ImageBufferSkiaBackend`, `ImageBufferSkiaSurfaceBackend`, `ImageBufferSkiaUnacceleratedBackend` |
| Paths, gradients, patterns | `PathSkia`, `GradientSkia`, `PatternSkia` |
| Drawable images | `NativeImageSkia` (an `SkImage` behind a `NativeImage`), `PlatformImage.h`, `ImageUtilities` (image encoding) |
| Conversions | `SkiaConversions` (colours, rectangles, transforms, colour spaces), `ColorSpaceSkia`, `SkiaUtilities` |
| Filters | `FilterEffectApplierFactory`, the Skia appliers (`filters/skia`), the software appliers (`filters/software`, with their NEON variants for ARM) and `ShadowBlur` |
| Form controls | The Adwaita control painters (`adwaita/`), which the backend's `ControlFactory` hands out |
| Glyphs | `FontPaintSkia`: a glyph run of a `Font` drawn as a Skia text blob, and glyph outlines as Skia paths |


The C functions that Rust calls in the C++ are declared once, in [include/margen/pixpaint.h](include/margen/pixpaint.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo test -p pixpaint
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

- `tests/raster.rs`: display lists recorded with `paintlist` and replayed into a surface, checked pixel by pixel: filled and stroked rectangles, a filled and a stroked path, a linear gradient (sampled along its length), transforms (translation, scale, rotation), rectangle and path clips, direct drawing against replay, and a nested list. One scene is written to `target/tmp/pixpaint/scene.png` for people to look at; no test compares it.
- `tests/image.rs`: a PNG decoded by `imgcodec` drawn three times its size and at its own size, pixel for pixel against the decoded frame.
- `tests/text.rs`: the Ahem test font ([tests/data/Ahem.ttf](tests/data/Ahem.ttf)), whose glyphs are solid boxes, drawn from glyphs recorded in a list, drawn directly under a transform, and painted as a text run by `textshape`; every pixel of the surface is checked.
- `tests/backend.rs`: installing twice changes nothing, the null backend cannot replace the Skia one, and paths are answered by Skia (an ellipse is hit-tested and walked as curves).
- `tests/boundary.rs`: every file is recorded once, includes stay in this crate and the crates below it, and a drawing program links the backend but no GPU, compositing, decoder, DOM, style, rendering or page code.

The example above runs as a documentation test. The test data is described in [tests/data/README.md](tests/data/README.md).

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, CC0 for some, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
