# fontvalues

WebKit's font values: font descriptions, face matching, generic families per script, font feature settings, text flags and text spacing. What CSS says about fonts before any font is loaded.

An internal crate: plumbing that the pipeline crates share. Nobody needs to pick it directly.

## What it is

When the CSS parser reads `font: italic bold 16px "DejaVu Sans", sans-serif`, the result is a font description: a family list, a size, a weight, a width, a slope, a locale and many smaller settings (`font-feature-settings`, `font-variant-*`, `font-palette`, `font-size-adjust`, `text-spacing`). The style resolver fills it in, every computed style stores it, and a font backend ([`textshape`](../../support/textshape/README.md)) turns it into fonts and glyphs. This crate holds the description and the rules that operate on it (CSS font matching, relative weights, generic families per script, the script of a locale, `font-size-adjust`, text spacing classes), so the CSS parser and everything that only reads font settings need no font backend: no font files, no fontconfig, no Skia, no HarfBuzz. It runs the engine's own code.

It also holds the system font table: the family, size and weight of the CSS system font keywords (`caption`, `menu`, `status-bar`, ...). The font backend fills it (`SystemFontDatabase::installPlatformProvider`); `textshape` installs the desktop's font setting when its font cache starts. With nothing installed every system font is the standard family at 16px and weight 400, which is also what the GLib port answers when the desktop names no font.

## What it takes and gives

| Takes | Gives |
|---|---|
| A requested weight, width and slope, and the faces of a family | The face CSS font matching picks |
| An inherited weight | The weight `bolder` and `lighter` give |
| A BCP 47 locale, and generic family settings per script | The script, and the family for a generic family |
| Font metrics and a `font-size-adjust` value | The aspect `from-font` takes, and the size the font is used at |
| Font feature settings in source order | The list the engine keeps |
| A character | Its CSS text-spacing class |

## Rust API

The Rust API is a window onto the engine for tests and tools; the crates above use the C++ types directly. It is in [src/lib.rs](src/lib.rs): `select_face`, `bolder_weight`, `lighter_weight`, `needs_synthetic_oblique`, `script_for_locale`, `GenericFamilies`, `FontDescription`, `family_names_equal`, `size_adjust_aspect`, `size_adjusted`, `feature_settings`, `spacing_class`. `fontcore` and `textshape` re-export them. All calls run on the process's one engine thread ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)). The crate does no I/O.

```rust
use fontvalues::{script_for_locale, select_face, FaceCapabilities, FontRequest};
let faces = [
    FaceCapabilities::fixed(400.0, 100.0, 0.0),
    FaceCapabilities::fixed(700.0, 100.0, 0.0),
];
let bold = FontRequest { weight: 600.0, ..FontRequest::default() };
assert_eq!(select_face(bold, &faces), Some(1));
assert_eq!(script_for_locale("zh-TW").name(), "Hant");
```

## Crates it pulls in

[`margen-wtf`](../margen-wtf/README.md), [`gfxtypes`](../gfxtypes/README.md) (colours for font palettes, the drawing value enums in `TextFlags`) and [`webnames`](../webnames/README.md) (generic family names such as `-webkit-monospace`). [tests/boundary.rs](tests/boundary.rs) checks that every header the native code includes is this crate's or one of those crates', and that no font backend header (Skia, HarfBuzz, fontconfig, FreeType) is included.

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here. The files came from `textshape` on 2026-12-21, when the font values were separated from the font backend. One change from upstream: `SystemFontDatabase` is a process-wide object of its own instead of a member of the font cache.

## Build and test

```bash
cargo test -p fontvalues
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). The expected values come from the specifications (CSS Fonts 4 font matching and relative weights, css-text-4 spacing classes, BCP 47 script subtags) or from hand calculation.
