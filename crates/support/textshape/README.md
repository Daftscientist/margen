# textshape

WebKit's font backend on Skia: installed fonts and system fallback through fontconfig, Skia typefaces, glyph metrics, shaping with HarfBuzz, and web fonts. It implements the font backend interface of [`fontcore`](../fontcore/README.md), and your program installs it.

A support crate, and the one you add yourself when your program measures or draws text in real fonts.

## What it is

The fonts themselves (font cascades with their fallback, the font cache, the two shapers that measure text) are in [`fontcore`](../fontcore/README.md), and they never read a font file: they ask the installed font backend. This crate is that backend, made of the Skia port's own code. It finds the fonts of a family and the fallback fonts for a character through fontconfig, loads them as Skia typefaces, measures their glyphs with Skia, shapes complex text with HarfBuzz and loads web fonts (TrueType, OpenType, WOFF). When its font cache starts it also installs the desktop's system fonts (`font: caption`, `menu` and the other system font keywords) into [`fontvalues`](../../internal/fontvalues/README.md).

Install it once, before the first font is made:

```rust
textshape::install();
```

The Margen platform strategies install it for the engine, next to the Skia paint backend. Until it is installed, fonts are empty faces. Drawing glyphs into pixels is the paint backend's: [`pixpaint`](../../pixpaint/README.md) draws this backend's fonts with Skia.

It is the one crate here that reads files: fontconfig reads its configuration and the font files it lists. Which fonts are installed is fontconfig's answer, read once when the first font is looked up. Set `FONTCONFIG_FILE` to use a configuration of your own.

## What it takes and gives

| Takes | Gives |
|---|---|
| A font description and the installed fonts | The face of the best matching installed font, and a fallback font for characters a family lacks |
| A face and a run of text in one script | The run shaped into glyphs, with advances, offsets and string indices |
| A web font file | Its faces, with variation axes set from the font description |

## Rust API

The Rust API is a window onto the engine for tests and tools. It is in [src/lib.rs](src/lib.rs): `install`, and, re-exported from `fontcore` and `fontvalues` so that a program that uses fonts needs one crate, `installed_family`, `FontCascade` with `width`, `shape` and `shaper`, and the font values (`select_face`, `FontDescription`, `script_for_locale` and the rest). All calls run on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)).

```rust
use textshape::{select_face, FaceCapabilities, FontRequest};
textshape::install();
let faces = [
    FaceCapabilities::fixed(400.0, 100.0, 0.0),
    FaceCapabilities::fixed(700.0, 100.0, 0.0),
];
let bold = FontRequest { weight: 600.0, ..FontRequest::default() };
assert_eq!(select_face(bold, &faces), Some(1));
```

The C++ API for the paint backend is `FontSkia.h` (a font's `SkFont`, a text blob of its glyphs) and `FontRenderOptionsSkia.h` (the font render options in Skia's types).

## Crates it pulls in

[`fontcore`](../fontcore/README.md) (the font classes it is the backend of), [`margen-wtf`](../../internal/margen-wtf/README.md), [`fontvalues`](../../internal/fontvalues/README.md), [`gfxtypes`](../../internal/gfxtypes/README.md), [`webnames`](../../internal/webnames/README.md) (generic family names, turned into fontconfig's), [`resload`](../resload/README.md) (`SharedBuffer` for font data) and [`margen-skia`](../../internal/margen-skia/README.md) (Skia's typefaces and fontconfig font manager). The build asks pkg-config for fontconfig, FreeType and HarfBuzz. [tests/boundary.rs](tests/boundary.rs) checks that the native code includes only this crate's headers and those of the crates below it, and none of Skia's drawing headers.

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here. The Skia port compiles this code into the font classes (`FontSkia.cpp`, `FontPlatformDataSkia.cpp`, `FontCacheSkia.cpp` and the others); here it is three classes in `skia/SkiaFontBackend.h`: the face a font holds (`SkiaFontFace`), a font cache's part of the backend (`SkiaFontCache`) and a web font (`SkiaCustomFont`).

## Build and test

```bash
cargo test -p textshape
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). The tests install the backend and run it over two fonts in [tests/data](tests/data), installed through a private fontconfig configuration so no system font takes part: Ahem, whose glyphs are one em wide so widths are exact, and Noto Sans Devanagari. One test draws a run of text into a `paintlist` recorder, which the test uses as a development dependency.
