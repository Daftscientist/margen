# textshape

WebKit's font backend: installed fonts through fontconfig, Skia typefaces, font cascades with fallback, and the two shapers that measure and shape text.

A support crate. The pipeline crates pull it in; you rarely name it yourself.

## What it is

When the CSS parser reads `font: italic bold 16px "DejaVu Sans", sans-serif`, the result is a font description: a family list, a size, a weight, a width, a slope, a locale and many smaller settings. The description and the rules that operate on it (CSS font matching, relative weights, generic families per script, `font-size-adjust`, font feature settings, text spacing classes) are in [`fontvalues`](../../internal/fontvalues/README.md), which the CSS parser uses without any backend. This crate is the backend that turns a description into fonts and glyphs: the font cache, Skia typefaces, font cascades with fallback, glyph lookup, and the simple and HarfBuzz shapers. It measures and shapes text, and draws it through [`paintlist`](../../paintlist/README.md)'s drawing calls (`FontCascade::draw_text`); the pixels come from whichever paint backend the program installs, such as [`pixpaint`](../../pixpaint/README.md). When its font cache starts it also installs the desktop's system fonts (`font: caption`, `menu` and the other system font keywords) into `fontvalues`.

It is the one crate here that reads files: fontconfig reads its configuration and the font files it lists. Which fonts are installed is fontconfig's answer, read once when the first font is looked up. Set `FONTCONFIG_FILE` to use a configuration of your own.

## What it takes and gives

| Takes | Gives |
|---|---|
| A font description and the installed fonts | A font cascade: its primary font and metrics, and the font and glyph for each character |
| A text and a font cascade | The width layout uses, and the shaped glyphs with their advances, string offsets and fonts |

## Rust API

The Rust API is a window onto the engine for tests and tools; the crates above use the C++ types directly. It is in [src/lib.rs](src/lib.rs): `installed_family`, and `FontCascade` with `width`, `shape` and `shaper`. It re-exports the value API of `fontvalues` (`select_face`, `bolder_weight`, `lighter_weight`, `script_for_locale`, `GenericFamilies`, `FontDescription`, `size_adjust_aspect`, `feature_settings`, `spacing_class`). All calls run on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)).

```rust
use textshape::{select_face, FaceCapabilities, FontRequest};
let faces = [
    FaceCapabilities::fixed(400.0, 100.0, 0.0),
    FaceCapabilities::fixed(700.0, 100.0, 0.0),
];
let bold = FontRequest { weight: 600.0, ..FontRequest::default() };
assert_eq!(select_face(bold, &faces), Some(1));
```

## Crates it pulls in

[`margen-wtf`](../../internal/margen-wtf/README.md), [`fontvalues`](../../internal/fontvalues/README.md) (the font values it resolves), [`gfxtypes`](../../internal/gfxtypes/README.md), [`paintlist`](../../paintlist/README.md) (the drawing calls text is drawn with), [`webnames`](../../internal/webnames/README.md) (generic family names), [`resload`](../resload/README.md) (`SharedBuffer` for font data) and [`margen-skia`](../../internal/margen-skia/README.md) (Skia's typefaces and fontconfig font manager). The build asks pkg-config for fontconfig, FreeType and HarfBuzz.

`cssparse` no longer depends on this crate. The crates that still use the font backend directly (`domtree`, `cssstyle`, `animtimeline`, `boxlayout`) are to reach fonts through an interface instead; [docs/ARCHITECTURE.md](../../../docs/ARCHITECTURE.md#crate-dependencies) lists them.

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here.

## Build and test

```bash
cargo test -p textshape
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). The tests run the backend over two fonts in [tests/data](tests/data), installed through a private fontconfig configuration so no system font takes part: Ahem, whose glyphs are one em wide so widths are exact, and Noto Sans Devanagari. The value tests moved to `fontvalues` with the values. [tests/boundary.rs](tests/boundary.rs) checks that the native code includes only this crate's headers and those of the crates below it.
