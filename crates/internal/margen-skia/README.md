# margen-skia

The Skia graphics library, built once for every crate that draws or measures text.

An internal crate: plumbing that the pipeline crates share. Nobody needs to pick it directly.

## What it is

Skia is the rasteriser behind the engine's paint backend and the font backend behind its text: it turns drawing commands into pixels on the CPU, and it loads fonts through fontconfig and FreeType. This crate holds WebKitGTK 2.54.3's copy of Skia in [`native/Source/ThirdParty/skia`](native/Source/ThirdParty/skia) (third-party code under its own licence, unchanged except for `CMakeLists.txt`), compiles it with the engine's core configuration, and hands its headers and library to the crates above. It holds no WebCore code: the glue lives in [`pixpaint`](../../pixpaint/README.md) and [`textshape`](../../support/textshape/README.md).

The build is the engine's core profile: CPU raster, fontconfig and FreeType fonts, OpenType SVG glyphs, the HarfBuzz shaper, the PNG and JPEG decoders and the PDF writer are in. The GPU backend and the image encoders (PNG, JPEG, WebP) are left out, so encoding an image gives nothing ([docs/STUBS.md](../../../docs/STUBS.md)). 591 translation units go into one static library; fontconfig, FreeType, HarfBuzz, expat, libpng, libjpeg and zlib come from the system. [docs/plans/margen-skia.md](../../../docs/plans/margen-skia.md) explains each choice.

## What it gives dependents

| Variable | What it holds |
|---|---|
| `DEP_MARGEN_SKIA_INCLUDE` | Include directories for Skia's headers |
| `DEP_MARGEN_SKIA_DEFINES` | The definitions code that includes Skia's headers must be compiled with (some change the ABI) |
| `DEP_MARGEN_SKIA_LIB_DIR` | The directory of `libmargen_skia.a` |

A crate whose own headers include Skia's lists `margen-skia` as a dependency and names it in `build.rs` with `margen_build::Native::headers("margen_skia")`. A crate above it lists nothing: its dependency on the lower crate already brings the directories and definitions. [`margen-build`](../margen-build/README.md) does the plumbing.

## Rust API

Small on purpose: the painting and font crates use Skia from their own C++. [src/probe.rs](src/probe.rs) runs the built library end to end (`probe::fill_rect` draws a rectangle into a raster surface and returns the pixels; `probe::measure_glyph` matches a family through fontconfig and measures a glyph), for this crate's tests and for a host that wants to check its Skia build.

## Crates it pulls in

None of the Margen crates. Build: [`margen-build`](../margen-build/README.md), `cc`. There is no `native/sources.txt`: the translation units are read from Skia's `CMakeLists.txt` at build time, so updating Skia is replacing one directory. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) lists every file and how it differs from WebKitGTK 2.54.3.

## Build and test

```bash
scripts/margen-build margen-skia
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). The tests call real Skia through [shim/probe.cpp](shim/probe.cpp): [tests/raster.rs](tests/raster.rs) draws a rectangle and reads it back with exact pixel coverage; [tests/fonts.rs](tests/fonts.rs) loads the Ahem test font through a private fontconfig configuration and measures it.
