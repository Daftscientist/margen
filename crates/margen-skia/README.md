# margen-skia

The Skia graphics library, built once for every Margen crate that draws or measures text. Skia is the rasteriser behind the engine's paint backend and the font backend behind its text: it turns drawing commands into pixels on the CPU, and it loads fonts through fontconfig and FreeType. This crate compiles it from the engine's own copy, with the engine's configuration, and hands its headers and library to the crates above.

It holds no WebCore code. The engine's Skia glue (`SkiaPaintBackend`, `GraphicsContextSkia`, the Skia font files) stays with the crates that own it: the painting crate (`pixpaint`) and the font backend (`textshape`) depend on this one.

## What it builds

The configuration the engine's CMake gives Skia (`Source/ThirdParty/skia/CMakeLists.txt`) in Margen's core profile:

| Part | Built | Why |
|---|---|---|
| Core: canvas, paths, shaders, effects, images, path ops, the SkSL interpreter the CPU path uses | yes | The engine's main source list, read from `add_library(Skia STATIC ...)` |
| CPU raster | yes | Margen draws on the CPU ([ARCHITECTURE.md](../../docs/ARCHITECTURE.md#any-renderer)) |
| GPU (Ganesh, `src/gpu/`) | no | The core profile leaves it out, as the engine does with `MARGEN_PROFILE_CORE` |
| Fonts: fontconfig font manager, FreeType scanner and rasteriser | yes | How the engine finds and loads fonts on Linux |
| OpenType SVG glyphs, the SVG module and the HarfBuzz shaper | yes | `USE_SKIA_OPENTYPE_SVG`, on in the engine |
| PNG and JPEG decoders | yes | In the engine's main list; Skia's PDF writer and `SkImages::DeferredFromEncodedData` use them |
| Image encoders (PNG, JPEG, WebP) | no | The core profile's `USE_SKIA_ENCODERS=OFF`: their entry points return no data ([STUBS.md](../../docs/STUBS.md)) |
| PDF writer | yes | In the engine's main list |

591 translation units go into one static library, `libmargen_skia.a`. The build links fontconfig, FreeType, HarfBuzz, expat, libpng, libjpeg and zlib from the system.

[docs/plans/margen-skia.md](../../docs/plans/margen-skia.md) explains each choice and how the build is cached.

## Where the sources are

The engine's copy of Skia is not in this crate yet. Most of it is in [`webkit/Source/ThirdParty/skia`](../../webkit/Source/ThirdParty/skia), which no crate owns; 65 of its headers are held by `cssparse` and `domtree`, which included them before this crate existed. The build script reads them where they are, as one tree. When the files move here (`native/Source/ThirdParty/skia`), the build script finds them there first and nothing else changes.

## What it gives dependents

| Variable | What it holds |
|---|---|
| `DEP_MARGEN_SKIA_INCLUDE` | Include directories: forwarders for the `<skia/core/SkCanvas.h>` names the engine's code uses, and the source roots for `"include/core/SkCanvas.h"`, which Skia's headers use among themselves |
| `DEP_MARGEN_SKIA_DEFINES` | The definitions code that includes Skia's headers must be compiled with (`SK_R32_SHIFT=16`, `SK_TRIVIAL_ABI`, `SK_RELEASE`, ...); some change the ABI |
| `DEP_MARGEN_SKIA_LIB_DIR` | The directory of `libmargen_skia.a` |

A crate whose C++ uses Skia lists `margen-skia` as a dependency and, in its `build.rs`:

```rust
let mut build = cc::Build::new();
margen_build::use_published_headers(&mut build, "margen_skia");
```

Naming the crate from Rust (`extern crate margen_skia;`) links the library and its system libraries into that crate's tests and programs.

## Rust API

Small on purpose: the painting and font crates use Skia from their own C++. [src/probe.rs](src/probe.rs) runs the built library end to end, for this crate's tests and for a host that wants to check its Skia build.

| Item | What it does |
|---|---|
| `probe::fill_rect(width, height, background, rect, color)` | Draws a rectangle into a raster surface and returns the pixels |
| `probe::measure_glyph(family, size, character)` | Matches a family through fontconfig and measures one glyph: advance, ink bounds, ascent and descent |

```rust
use margen_skia::probe::{fill_rect, Rect, Rgba};

let pixels = fill_rect(4, 4, Rgba(255, 255, 255, 255), Rect { left: 1.0, top: 1.0, right: 3.0, bottom: 3.0 }, Rgba(255, 0, 0, 255)).unwrap();
assert_eq!(pixels.at(1, 1), Rgba(255, 0, 0, 255));
assert_eq!(pixels.at(0, 0), Rgba(255, 255, 255, 255));
```

## Build and test

```bash
scripts/margen-build margen-skia
```

The tests call real Skia through [shim/probe.cpp](shim/probe.cpp), which is compiled the way a dependent compiles (published include directories and definitions only):

- [tests/raster.rs](tests/raster.rs): a rectangle drawn and read back, with exact pixel coverage, fractional edges and source-over blending.
- [tests/fonts.rs](tests/fonts.rs): the Ahem test font ([tests/data](tests/data)) installed through a private fontconfig configuration (`FONTCONFIG_FILE`), matched by family, loaded with FreeType and measured. The machine's own fonts play no part.

On the Depot builder a build with an empty compiler cache takes about 12 seconds, and a cached one about 3.
