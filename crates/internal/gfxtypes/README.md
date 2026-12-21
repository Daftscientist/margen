# gfxtypes

WebKit's graphics value types: geometry, colours, transforms, path segments, easing curves and SVG aspect-ratio fitting. Every crate that lays out, styles or paints shares these values, so they sit at the bottom of the graphics stack, directly on `margen-wtf`, and run the engine's own code.

## What it is

Before anything is laid out or drawn, WebKit describes it in a handful of small value types: a `FloatRect` for a box, a `LayoutUnit` (a 1/64 pixel fixed-point number) for layout positions, a `Color` in one of the CSS colour spaces, a `TransformationMatrix` for `transform: rotate(...)`, a `PathSegment` for one step of an SVG path. The CSS parser produces them, the DOM stores them, layout computes with them, and the painting crates consume them. This crate holds those types and nothing that uses them.

| Area | Engine types |
|---|---|
| Geometry | `FloatPoint`, `FloatSize`, `FloatRect`, `IntRect`, `DoubleRect`, `FloatQuad`, `FloatRoundedRect`, `FloatPolygon`, `Region`, `LayoutUnit`, `LayoutRect`, `BoxExtent` |
| Colour | `Color`, the colour space types (`SRGBA`, `DisplayP3`, `Lab`, `OKLab`, `XYZA`, ...), conversion, interpolation, blending, luminance, serialization |
| Transforms | `AffineTransform`, `TransformationMatrix`, the CSS transform functions (`TransformOperation` and its subclasses), `TransformState` |
| Paths | `PathSegment` and its data types, `PathElement` |
| Timing | `UnitBezier` (cubic-bezier easing), `SpringSolver` |
| SVG | `PreserveAspectRatio` |
| Vocabulary | `GraphicsTypes` (composite operators, blend modes, line caps), `ImagePaintingOptions`, `RenderingMode`, `PixelFormat`, `ContentsFormat` |

## What it takes and gives

| Takes | Gives |
|---|---|
| Rectangles, points, layout units | Unions, intersections, hit tests, pixel-snapped and enclosing integer rectangles, region bands |
| A colour and a colour space | Its components in another colour space; its CSS, HTML and render-tree text; luminance and contrast; source-over compositing; interpolation in sRGB, linear sRGB, OKLab, Lab or XYZ |
| A canvas composite operation name | The operator and blend mode it means |
| A sequence of transforms | The composed matrix, its inverse, mapped points and rectangles, and the interpolated matrix between two transforms or two CSS transform lists |
| Path segments | The exact and the fast bounding rectangle, and the end point |
| An easing curve or spring and a time | The progress value |
| A `preserveAspectRatio` value, a view box and a viewport | The view box transform, or the source and destination rectangles for an image |

Results are plain Rust values. No engine objects escape the crate.

## Rust API

| Item | What it does |
|---|---|
| `Point`, `Rect`, `IntRect` | Float and integer geometry: `unite`, `intersect`, `contains`, `inflate`, `enclosing_int_rect`, `rounded_int_rect`, `dump`. |
| `LayoutUnit`, `LayoutRect` | Layout's 1/64 pixel numbers, with the engine's saturation and rounding; `LayoutRect::snapped` is the pixel snapping painting uses. |
| `Quad`, `Region`, `IntBoxExtent`, `geometry::rounded_rect_is_renderable` | Quadrilateral hit tests and bounds, region union and subtraction, box extents, whether corner radii fit a rectangle. |
| `Color`, `ColorSpace`, `Interpolation` | `Color::rgba` (8-bit sRGB) or `Color::new(space, components)`; `to_space`, `to_css`, `to_html`, `dump`, `with_alpha`, `luminance`, `contrast_ratio`, `over`, `interpolate`. |
| `parse_composite_operation`, `CompositeOperation` | Canvas `globalCompositeOperation` names. |
| `AffineTransform`, `Matrix3D`, `TransformFunction` | 2D and 3D matrices built and composed by the engine; `transform_list_matrix` and `blend_transform_lists` run CSS transform lists. |
| `PathBuilder`, `Segment` | Path segments and their bounds. |
| `UnitBezier`, `Spring` | Timing functions. |
| `PreserveAspectRatio`, `Align`, `MeetOrSlice` | SVG aspect-ratio fitting. |

```rust
use gfxtypes::{Color, ColorSpace, Rect};

let both = Rect::new(0.0, 0.0, 10.0, 10.0).unite(&Rect::new(5.0, 5.0, 10.0, 10.0));
assert_eq!(both, Rect::new(0.0, 0.0, 15.0, 15.0));
assert_eq!(Color::rgba(0, 0, 255, 128).to_css(), "rgba(0, 0, 255, 0.5)");
let lab = Color::WHITE.to_space(ColorSpace::Lab);
assert!((lab[0] - 100.0).abs() < 0.01);
```

The Rust API is a window onto the engine for tests and tools; the crates above use the C++ types directly.

## What C++ it compiles

67 `.cpp` files, listed in [native/sources.txt](native/sources.txt), all under `native/Source/WebCore/platform/` (`LayoutUnit`, `BoxExtents`, and `graphics/` with its `transforms/` directory), plus the bridge between Rust and C++, [shim/gfxtypes_ffi.cpp](shim/gfxtypes_ffi.cpp).

These files live here and nowhere else, and are edited here. Most came from the unclaimed `webkit/` tree; the rest were moved from the crates that held them before this one existed: `cssparse` (most of the geometry and colour code), `domtree` (`Glyph.h`, `GlyphBufferMembers.h`, `ImageResolution.h`, `IntDegrees.h`), `svgdom` (`DashArray.h`, `FloatSegment.h`, the hash traits, `UnitBezier.h`, `TransformState.h`, `PreserveAspectRatio.cpp`) and `markdom` (`PreserveAspectRatio.h`). [native/forwarding.tsv](native/forwarding.tsv) lists the `<WebCore/X.h>` names other code uses for the headers, and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit.

## Dependencies

Only `margen-wtf`. The test [tests/boundary.rs](tests/boundary.rs) checks that every header the native code includes is this crate's own or margen-wtf's: no Skia, no fonts, no images, no DOM. Includes inside Apple-only blocks (`USE(CG)`, `PLATFORM(COCOA)`) are ignored, since this port never compiles them.

`resload`, `textshape`, `imgcodec` and `cssparse` use this crate; the DOM crates reach the headers through `cssparse`'s include roots, as they do for `webnames`.

## What is not here yet

The colour space *objects* used by image buffers (`DestinationColorSpace`, `PlatformColorSpace` and the pixel buffer formats that carry one) are not here: with Skia they wrap a Skia colour space, and that cut has not been made. They stay in `cssparse` and `webkit/` for now. CSS colour *parsing* (`rgb(...)`, `#fff`, named colours) is the CSS parser's job and lives in `cssparse`; this crate serializes colours but does not parse them. See [docs/DECISIONS.md](../../../docs/DECISIONS.md) ("gfxtypes, the graphics value types crate") and [docs/STUBS.md](../../../docs/STUBS.md).

## Tests

`margen-build gfxtypes` builds and runs them remotely. The expected values come from the specifications (CSS Color 4 sample conversions, WCAG contrast, CSS easing), from hand calculation, or from the engine's text dump formats that layout test results depend on.
