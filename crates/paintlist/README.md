# paintlist

WebKit's drawing vocabulary with no rasteriser: the abstract `GraphicsContext` and its state, paths, gradients, patterns, drawable images as handles, the filter effect graph, the form control models, and the display list that records drawing calls and replays them into any context. Every answer comes from the engine's own code, so a list recorded here is the list WebKit records when it paints.

## What it is

When WebKit paints, it calls a `GraphicsContext`: fill this rectangle, stroke this path, draw these glyphs, draw this image, clip, save and restore. A context either draws (the Skia one, in `pixpaint`) or records: `DisplayList::RecorderImpl` turns each call into an item of a `DisplayList`, with the state changes the call depends on recorded first. A list can be dumped as text and replayed into any other context, so a GPU renderer, a terminal renderer or a remote viewer can draw it with its own backend.

This crate holds that vocabulary and nothing that rasterises. Turning a list into pixels is a paint backend's job; the engine asks the installed backend (`PaintBackend`) for the few things only a rasteriser knows: whether a point is inside a path, image buffers, prepared glyph runs, the platform's form controls. The engine's null backend (`installNullPaintBackend`) answers them without one. Fonts come from the font layer above (`textshape`), whose `Font` is the `PaintFont` a context draws glyphs of; decoded images come from the image layer (`imgcodec`) and become drawable through a `NativeImageBackend`.

| Area | Engine code |
|---|---|
| The context | `GraphicsContext` (abstract), `GraphicsContextState`, `NullGraphicsContext`, `BifurcatedGraphicsContext`, `GraphicsStyle`, `SourceBrush`, `SourceImage` |
| The display list | `DisplayList::DisplayList`, its items (`DisplayListItems`), `Recorder` and `RecorderImpl`, `ImageBufferDisplayListBackend` |
| Paths | `Path`, `PathImpl`, `PathStream`, `PathTraversalState`, `PathUtilities` (the segments are `gfxtypes`') |
| Paint sources | `Gradient`, `GradientColorStops`, `Pattern`, `GeneratedImage` and its kinds |
| Images | `Image` (abstract), `NativeImage` (a handle over a `NativeImageBackend`), `ImageBuffer` and its backend interface, `PixelBuffer` and the portable pixel conversions |
| Filters | The `FilterEffect` graph (`FEBlend` to `FETurbulence`, the light sources, `SourceGraphic`, `SourceAlpha`); appliers come from the backend |
| Form controls | The `ControlPart` models and `ControlFactory`, which asks the backend for the platform's controls |
| The backend registry | `PaintBackend`, `NullPaintBackend`, `PreparedGlyphRun`, `NativeImageBackend` |

It depends on `resload` (`SharedBuffer` and `ImageObserver`), `webdata`, `gfxtypes` (geometry, colours, colour spaces, transforms, path segments, the drawing value enums and `PaintFont`) and `margen-wtf`. No Skia, font, decoder, DOM, style or rendering header is on its include path.

## What it takes and gives

| Takes | Gives |
|---|---|
| Drawing calls on a recorder: state, transforms, clips, rectangles, paths, gradients, images, glyphs | A display list: its items by name, each item as the engine prints it, the whole list as text |
| A display list and another context | The list replayed into it, item by item, or drawn as the engine draws a nested list |
| Path elements | The path's elements as the engine walks them, its bounds, its text form |
| Pixels (blue, green, red, alpha) | A drawable image with its size, alpha and single colour |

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
| `PaintFont` | A font to draw glyphs of, handed out by the font layer (`textshape::FontCascade::primary_paint_font`) |
| `install_null_backend`, `has_backend` | The engine's null paint backend, which replay needs when no rasteriser is installed |

```rust
use gfxtypes::Rect;
use paintlist::{GraphicsContext, Recorder, TextOptions};
let mut recorder = Recorder::new(100.0, 100.0);
recorder.set_fill_color([255, 0, 0, 255]);
recorder.fill_rect(Rect::new(10.0, 10.0, 20.0, 20.0));
let list = recorder.take();
println!("{}", list.to_text(TextOptions::default()));
```

**Threading.** Every native call runs on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares. The handles can move between threads.

## Building

`build.rs` compiles `native/sources.txt` and `shim/paintlist_ffi.cpp` with the include roots of `resload`, `webdata`, `gfxtypes` and `margen-wtf` only. No system library is needed beyond WTF's.

## Tests

- `tests/display_list.rs`: rectangles, colour and full state changes, transforms, clips and saved states, paths (elements, bounds, transforms, recorded as values), gradients (linear, radial, conic) and a checked-in dump ([tests/data/display_list.txt](tests/data/display_list.txt)).
- `tests/text.rs`: a string shaped by `textshape` with the Ahem test font ([tests/data/Ahem.ttf](tests/data/Ahem.ttf), the same file as `textshape`'s), drawn as glyphs, recorded with its font and replayed after the font's handles are gone.
- `tests/image.rs`: a PNG decoded by `imgcodec` becomes a drawable image; drawing it records it by reference.
- `tests/replay.rs`: a replayed list records the same items; a nested list stays one item; a bifurcated context records into both contexts.
- `tests/backend.rs` and `tests/no_backend.rs`: paths answer without a rasteriser, the null backend installs once, and replay without a backend is refused with a message.
- `tests/boundary.rs`: every file is recorded once, includes stay in this crate and the crates below it, and the linked test program holds no Skia, font, decoder, DOM, style or rendering code.

Turning the lists into pixels (a Skia raster surface, checked pixel by pixel) is tested with the Skia backend, in `pixpaint`.
