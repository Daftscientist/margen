# textshape

WebKit's font backend on Skia: fonts and fallback from a font set (the [bundled fonts](../../../docs/FONTS.md) by default), Skia typefaces, glyph metrics, shaping with HarfBuzz, and web fonts. It implements the font backend interface of [`fontcore`](../fontcore/README.md), and your program installs it.

A support crate, and the one you add yourself when your program measures or draws text in real fonts.

## What it is

The fonts themselves (font cascades with their fallback, the font cache, the two shapers that measure text) are in [`fontcore`](../fontcore/README.md), and they never read a font file: they ask the installed font backend. This crate is that backend, made of the Skia port's own code. It finds the fonts of a family and the fallback fonts for a character in a font set, loads them as Skia typefaces, measures their glyphs with Skia, shapes complex text with HarfBuzz and loads web fonts (TrueType, OpenType, WOFF). When its font cache starts it also installs the desktop's system fonts (`font: caption`, `menu` and the other system font keywords) into [`fontvalues`](../../internal/fontvalues/README.md).

Install it once, before the first font is made:

```rust
textshape::install();
```

The Margen platform strategies install it for the engine, next to the Skia paint backend. Until it is installed, fonts are empty faces. Drawing glyphs into pixels is the paint backend's: [`pixpaint`](../../pixpaint/README.md) draws this backend's fonts with Skia.

## Choosing fonts

By default every cascade uses the [bundled fonts](../../../docs/FONTS.md), even on a machine with no installed fonts, so the same page measures and shapes the same everywhere. The default font and `serif` are Noto Serif with [the vertical metrics of Times](../margen-fonts/README.md#the-default-font). Fontconfig is not used, and `FONTCONFIG_FILE` has no effect. The CSS family list says what the page asks for. A `FontList` says which faces the page can use, in fallback order.

```rust
use textshape::{Family, FontCascade, FontDescription, FontList, FontSet};

textshape::install();
let mut style = FontDescription::new();
style.set_families(&[Family::Generic("-webkit-sans-serif".into())]);
style.set_size(16.0, 16.0);
let text = FontCascade::new(&style);
assert_eq!(text.primary_font().family, "Noto Sans");
assert_eq!(text.glyph('ש').unwrap().family, "Noto Sans Hebrew");

// Explicitly allow installed fonts after the bundle.
let mut sources = FontList::default();
sources.add_system();
let fonts = FontSet::new(&sources);
let width = fonts.run(|| FontCascade::new(&style).width("Hello"));
assert!(width > 0.0);
```

Open one `FontSet` for repeated work. `FontSet::run` selects it for an engine job, including calls from other crates. Each Rust cascade keeps the set it started with. For one cascade use `FontCascade::with_fonts(&style, &sources)` (from `FontCascadeExt`). `installed_family` checks the active set. The [C example](../../../docs/FONTS.md#c) shows how a binding selects a set. The set is a value of fontcore's backend interface that the font cache selects, so the font classes stay independent of where fonts come from.

It reads no files: the fonts are bytes in the list, and the host supplies the installed ones when a program asks for them (`FontList::add_system`).

## What it takes and gives

| Takes | Gives |
|---|---|
| A font description and the font set | The face of the best matching font of the set, and a fallback font of the set for characters a family lacks |
| A face and a run of text in one script | The run shaped into glyphs, with advances, offsets and string indices |
| A web font file | Its faces, with variation axes set from the font description |

## Rust API

The Rust API is a window onto the engine for tests and tools. It is in [src/lib.rs](src/lib.rs): `install`, `FontSet` and `FontList` (which fonts are used), and, re-exported from `fontcore` and `fontvalues` so that a program that uses fonts needs one crate, `installed_family`, `FontCascade` with `width`, `shape` and `shaper`, and the font values (`select_face`, `FontDescription`, `script_for_locale` and the rest). All calls run on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)).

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

## Slant and weight that a font does not have

- **Oblique.** A font with no slope of its own is slanted by the angle of `font-style: oblique <angle>`, 14 degrees for `italic`. Vertical text is slanted along its line.
- **Bold.** Skia thickens the outline of a font that has no bold face. A web font whose file is bold already stays as it is.
- **SVG glyphs.** Glyphs that a font draws with SVG are drawn by Skia's SVG module, which `install` switches on.
- **Small capitals.** Text in small capitals uses the font's own (`smcp`, `c2sc`, `pcap`, `c2pc`). `fontcore` makes them from smaller capital letters when the font has none.

## Colour fonts

`font-palette` chooses among the palettes of a colour font: `light` and `dark` by the marks in the font file, a palette of the page by its `@font-palette-values` rule, and `palette-mix()` mixes the colours of several. The palette table is read from the font file, and every read is checked against its size.

Upright glyphs in vertical text are still placed with the metrics of horizontal text ([STUBS.md](../../../docs/STUBS.md)).

The C++ API for the paint backend is `FontSkia.h` (a font's `SkFont`, a text blob of its glyphs) and `FontRenderOptionsSkia.h` (the font render options in Skia's types).

## Crates it pulls in

[`fontcore`](../fontcore/README.md) (the font classes it is the backend of), [`margen-wtf`](../../internal/margen-wtf/README.md), [`fontvalues`](../../internal/fontvalues/README.md), [`gfxtypes`](../../internal/gfxtypes/README.md), [`webnames`](../../internal/webnames/README.md) (generic family names), [`resload`](../resload/README.md) (`SharedBuffer` for font data), [`margen-fonts`](../margen-fonts/README.md) (the bundled fonts and the font sources) and [`margen-skia`](../../internal/margen-skia/README.md) (Skia's typefaces). The build asks pkg-config for FreeType and HarfBuzz, not fontconfig. [tests/boundary.rs](tests/boundary.rs) checks that the native code includes only this crate's headers and those of the crates below it, and none of Skia's drawing headers.

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here. The Skia port compiles this code into the font classes (`FontSkia.cpp`, `FontPlatformDataSkia.cpp`, `FontCacheSkia.cpp` and the others); here it is three classes in `skia/SkiaFontBackend.h`: the face a font holds (`SkiaFontFace`), a font cache's part of the backend (`SkiaFontCache`) and a web font (`SkiaCustomFont`). In the Cargo build (it defines `MARGEN_FONT_SET`) fontconfig is replaced by `skia/SkiaFontSet.h`: a font set (a snapshot of a `FontList`) and the Skia font manager over the active one. The whole-engine CMake build does not define it, has no font lists, and still finds fonts through fontconfig, as [STUBS.md](../../../docs/STUBS.md) records.

## Build and test

```bash
cargo test -p textshape
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). [Two-host tests](tests/determinism.rs) compare glyphs and advances for a multilingual page, with and without an installed font on the host. [Font set tests](tests/font_sets.rs) cover the generic families and alternate live cascades between sets. [Shaping tests](tests/fonts.rs) install the backend and run it over a private list of two fonts in [tests/data](tests/data), so no other font takes part: Ahem, whose glyphs are one em wide so widths are exact, and Noto Sans Devanagari. One test draws a run of text into a `paintlist` recorder, which the test uses as a development dependency.
