# pixpaint

WebKit's Skia paint backend: the code that turns drawing calls into pixels on the CPU. It is the rasteriser behind [`paintlist`](../paintlist/README.md): a display list recorded there can be replayed into a raster surface here, and the same drawing calls that record a list draw pixels.

## What it is

`paintlist` holds the drawing vocabulary (`GraphicsContext`, paths, gradients, patterns, images as handles, the filter graph, the form control models, the display list) and asks an installed paint backend (`PaintBackend`) for what only a rasteriser knows. This crate is that backend for Skia, as WebKitGTK uses it, in the CPU-only configuration:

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

It depends on `paintlist` (with `resload`, `webdata` and `gfxtypes` below it), `textshape` (glyph runs are drawn from its `Font`, and the raster surfaces take its font render options), `imgcodec` (only the decoded frame type, which the backend wraps as an image), `margen-skia` and `margen-wtf`. No GPU, compositing, DOM, style, rendering or page code is on its include path: the GPU half of WebKit's Skia code (accelerated buffers, the painting engine, compositing layers) stays outside it.

## What it takes and gives

| Takes | Gives |
|---|---|
| Drawing calls, or a recorded display list | Pixels in a raster surface: red, green, blue, alpha, read back from the image buffer |
| Pixels decoded by an image decoder (blue, green, red, alpha) | An image the Skia context draws |
| A text run painted by `textshape`, or glyphs of a `textshape` font | The glyphs drawn |

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `install`, `is_installed` | Installs the Skia backend as the process's paint backend (it also installs itself when the program starts); whether it is the installed one |
| `Surface` | A raster surface (`new(width, height)`) that is a `paintlist::GraphicsContext`: draw into it, or replay a list into it; `size`, `pixels`, `pixel` |
| `image_from_bgra` | An image the backend draws, from decoded pixels |

```rust
use gfxtypes::Rect;
use paintlist::{GraphicsContext, Recorder};
let mut recorder = Recorder::new(20.0, 20.0);
recorder.fill_rect_with_color(Rect::new(5.0, 5.0, 10.0, 10.0), [255, 0, 0, 255]);
let list = recorder.take();
let mut surface = pixpaint::Surface::new(20, 20).unwrap();
list.replay(&mut surface);
assert_eq!(surface.pixel(10, 10), [255, 0, 0, 255]);
```

Images a host wraps itself with `paintlist::Image::from_bgra` are not drawn by the Skia context, which draws only its own backend's images; make them with `image_from_bgra`.

**Threading.** Every native call runs on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares.

## Building

`build.rs` compiles `native/sources.txt` and `shim/pixpaint_ffi.cpp` with the include roots of `imgcodec`, `textshape`, `paintlist`, `gfxtypes` and `margen-wtf` and the headers `margen-skia` publishes. `MARGEN_NATIVE_ONLY=<substring>` compiles only the matching translation units, for a quick compile check.

## Tests

- `tests/raster.rs`: display lists recorded with `paintlist` and replayed into a surface, checked pixel by pixel: filled and stroked rectangles, a filled and a stroked path, a linear gradient (sampled along its length), transforms (translation, scale, rotation), rectangle and path clips, direct drawing against replay, and a nested list. One scene is written to `target/tmp/pixpaint/scene.png` for people to look at; no test compares it.
- `tests/image.rs`: a PNG decoded by `imgcodec` drawn three times its size and at its own size, pixel for pixel against the decoded frame.
- `tests/text.rs`: the Ahem test font ([tests/data/Ahem.ttf](tests/data/Ahem.ttf)), whose glyphs are solid boxes, drawn from glyphs recorded in a list, drawn directly under a transform, and painted as a text run by `textshape`; every pixel of the surface is checked.
- `tests/backend.rs`: installing twice changes nothing, the null backend cannot replace the Skia one, and paths are answered by Skia (an ellipse is hit-tested and walked as curves).
- `tests/boundary.rs`: every file is recorded once, includes stay in this crate and the crates below it, and a drawing program links the backend but no GPU, compositing, decoder, DOM, style, rendering or page code.

The test data is described in [tests/data/README.md](tests/data/README.md).
