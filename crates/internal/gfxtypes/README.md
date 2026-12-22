# gfxtypes

WebKit's graphics value types: geometry, colours, transforms, paths, filter operations and the parameters of filter effects, gradient colour stops, easing curves and SVG aspect-ratio fitting.

An internal crate: plumbing that the pipeline crates share. Nobody needs to pick it directly.

## What it is

Before anything is laid out or drawn, WebKit describes it in a handful of small value types: a rectangle for a box, a layout unit (a 1/64 pixel fixed-point number) for positions, a colour in one of the CSS colour spaces, a transform matrix, a path, a CSS `filter` list, the colour stops of a gradient, the parameters an SVG filter primitive parses (`FilterEffectValues.h`). The paint layer's resources (filter effects among them) derive from this crate's `RenderingResource`, which is what the SVG DOM keeps them as. The CSS parser produces them, the DOM stores them, layout computes with them and painting consumes them. This crate holds those types and nothing that uses them; it runs the engine's own code. A path's platform form (a Skia path, with `pixpaint`) is installed by the paint backend through `PathBackend.h`; without one a path keeps its segments. The filter effects that draw a `filter` list are `paintlist`'s.

| Takes | Gives |
|---|---|
| Rectangles, points, layout units | Unions, intersections, hit tests, pixel-snapped and enclosing rectangles, region bands |
| A colour and a colour space | Its components in another colour space; its CSS text; luminance and contrast; compositing; interpolation |
| A sequence of transforms | The composed matrix, its inverse, mapped points, and the interpolated matrix between two transform lists |
| Path segments | The exact and the fast bounding rectangle |
| An easing curve or spring and a time | The progress value |
| A `preserveAspectRatio`, a view box and a viewport | The view box transform |

Colour space objects for image buffers and CSS colour parsing are not here: they stay in [`cssparse`](../../cssparse/README.md) and `webkit/` for now ([docs/DECISIONS.md](../../../docs/DECISIONS.md), "gfxtypes, the graphics value types crate").

## Rust API

In [src/lib.rs](src/lib.rs): `Point`, `Rect`, `IntRect`, `LayoutUnit`, `LayoutRect`, `Quad`, `Region`, `Color`, `ColorSpace`, `AffineTransform`, `Matrix3D`, `PathBuilder`, `UnitBezier`, `Spring`, `PreserveAspectRatio`. It is a window onto the engine for tests and tools; the crates above use the C++ types directly.

```rust
use gfxtypes::{Color, ColorSpace, Rect};
let a = Rect::new(0.0, 0.0, 10.0, 10.0);
assert_eq!(a.unite(&Rect::new(5.0, 5.0, 10.0, 10.0)), Rect::new(0.0, 0.0, 15.0, 15.0));
assert_eq!(Color::rgba(255, 0, 0, 255).to_css(), "rgb(255, 0, 0)");
let lab = Color::WHITE.to_space(ColorSpace::Lab);
assert!((lab[0] - 100.0).abs() < 1e-3);
```

## Crates it pulls in

Only [`margen-wtf`](../margen-wtf/README.md). [tests/boundary.rs](tests/boundary.rs) checks that every header the native code includes is this crate's or `margen-wtf`'s: no Skia, fonts, images or DOM.

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here.

## Build and test

```bash
cargo test -p gfxtypes
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). The expected values come from the specifications (CSS Color 4 conversions, WCAG contrast, CSS easing), from hand calculation, or from the engine's own text dump formats.
