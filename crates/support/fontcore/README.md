# fontcore

WebKit's fonts with no font backend: fonts and font cascades with their fallback, the font cache, glyph pages, text runs, bidi, and the two shapers that measure text. Everything that reads a font file goes through one interface that a font backend implements and your program installs.

A support crate. Style and layout pull it in; you rarely name it yourself.

## What it is

When style resolves `font: 16px "DejaVu Sans", sans-serif`, the result is a font cascade: the fonts of the family list, in order, with a fallback font for each character none of them has. Layout asks the cascade how wide a run of text is, and which glyphs it is drawn with. This crate is that machinery, the engine's own code: `Font`, `FontCascade`, `FontCache`, `FontPlatformData`, the glyph pages, `WidthIterator` (one glyph per character, for simple text) and `ComplexTextController` (whole runs at once, for scripts that need reordering, ligatures or marks).

What it does not do is read fonts. Finding the installed fonts of a family, the metrics and glyphs of a face, shaping a run of complex text and loading a web font are the font backend's, behind `FontBackend.h` ([native/Source/WebCore/platform/graphics/backend/FontBackend.h](native/Source/WebCore/platform/graphics/backend/FontBackend.h)). The backend on Skia and HarfBuzz, over the font set is [`textshape`](../textshape/README.md); your program installs it once with `textshape::install()`, before the first font is made. Which fonts the backend finds is a font set, selected for a while with `FontSelection::run`; a cascade keeps the set that was active when it was made. With no backend installed every font is an empty face: zero metrics, no glyphs, and every text is zero pixels wide. That is enough for the CSS parser, the DOM and computed styles, which never look at a glyph.

The font values the fonts are made for (font descriptions, face matching, generic families and the rest) are in [`fontvalues`](../../internal/fontvalues/README.md).

## What it takes and gives

| Takes | Gives |
|---|---|
| A font description, and the installed font backend | A font cascade: its primary font and metrics, and the font and glyph for each character |
| A text and a font cascade | The width layout uses, and the shaped glyphs with their advances, string offsets and fonts |

## Rust API

The Rust API is a window onto the engine for tests and tools; the crates above use the C++ types directly. It is in [src/lib.rs](src/lib.rs): `installed_family`, `FontSelection` (the backend's active font set) and `FontCascade` with `primary_font`, `glyph`, `width`, `shape` and `shaper`. It re-exports the value API of `fontvalues`. All calls run on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)). The crate does no I/O.

```rust
use fontcore::{Family, FontCascade, FontDescription};
let mut description = FontDescription::new();
description.set_families(&[Family::Named("DejaVu Sans".into())]);
description.set_size(16.0, 16.0);
// No font backend is installed here, so there are no fonts and the text has no width.
assert_eq!(FontCascade::new(&description).width("Hello"), 0.0);
```

Drawing a cascade's text into a graphics context is [`paintlist`](../../paintlist/README.md)'s (`paintlist::TextPainting`).

## Crates it pulls in

[`margen-wtf`](../../internal/margen-wtf/README.md), [`fontvalues`](../../internal/fontvalues/README.md) (the font values), [`gfxtypes`](../../internal/gfxtypes/README.md) (geometry and colours, and `PaintFont`, the handle a `Font` is drawn by), [`webnames`](../../internal/webnames/README.md) (generic family names) and [`resload`](../resload/README.md) (`SharedBuffer`, for web font files and OpenType tables). The build asks pkg-config for zlib, which decompresses WOFF fonts. [tests/boundary.rs](tests/boundary.rs) checks that every header the native code includes is this crate's or one of those crates', and that no font backend header (Skia, HarfBuzz, FreeType) is included.

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here. The files came from `textshape` on 2026-12-21, when the fonts were separated from the font backend. The changes from upstream: `FontPlatformData` holds the backend's face (`FontBackendFace`) where the Skia port holds an `SkFont` and a HarfBuzz font, and the Skia port's platform files (`FontSkia.cpp`, `FontPlatformDataSkia.cpp`, `FontCacheSkia.cpp`, `GlyphPageSkia.cpp`, `ComplexTextControllerSkia.cpp`, `FontCustomPlatformDataSkia.cpp`) are split: what reads the font is in `textshape`, the rest is in `backend/` here.

## Build and test

```bash
cargo test -p fontcore
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). [tests/no_backend.rs](tests/no_backend.rs) runs the fonts with no backend installed. The same calls over real fonts are `textshape`'s tests.
