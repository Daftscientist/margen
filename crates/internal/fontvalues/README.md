# fontvalues

WebKit's font *values*: what CSS says about fonts before any font is loaded. Font descriptions, choosing a face within a family, the generic families an application configures per script, the script a locale is written in, `font-size-adjust`, font feature and variation settings, the text flags shaping reads and the character classes of CSS text spacing. It runs the engine's own code and has no font backend: no font files, no fontconfig, no Skia, no HarfBuzz.

## What it is

When the CSS parser reads `font: italic bold 16px "DejaVu Sans", sans-serif`, the result is a `FontCascadeDescription`: a family list, a size, a weight, a width, a slope, a locale and many smaller settings (`font-feature-settings`, `font-variant-*`, `font-palette`, `font-size-adjust`, `text-spacing`). The style resolver fills it in, every computed style stores it, and a font backend ([`textshape`](../../support/textshape/README.md)) turns it into fonts and glyphs. This crate holds the description and the rules that operate on it, so that the CSS parser and everything that only reads font settings need no backend.

| Area | Engine types |
|---|---|
| Descriptions | `FontDescription`, `FontCascadeDescription` |
| Face selection | `FontSelectionAlgorithm` (CSS Fonts 4, section 5.2), `FontSelectionValue`, the `bolder` and `lighter` tables |
| Families | `FontGenericFamilies` (the per-script generic family settings), `FontFamilySpecificationNull` (its declaration; the definition, which returns font ranges, is the backend's) |
| Scripts | `LocaleToScriptMapping` (locale to ICU script, script names to codes) |
| Settings | `FontTaggedSettings` (feature and variation settings), `FontFeatureValues`, `FontPalette`, `FontPaletteValues`, `FontSizeAdjust`, `RangeZoomOptions` |
| Text | `TextFlags`, `TextSpacing`, `FontMetrics`, `FontBaseline` |
| System fonts | `SystemFontDatabase`: the family, size and weight of the CSS system font keywords (`caption`, `menu`, `status-bar`, ...) |

`SystemFontDatabase` answers from a function the font backend installs (`SystemFontDatabase::installPlatformProvider`); `textshape` installs one that reads the desktop's font setting when its font cache starts. With none installed every system font is the standard family at 16px and weight 400, which is also what the GLib port answers when the desktop names no font.

## What it takes and gives

| Takes | Gives |
|---|---|
| A requested weight, width and slope, and the faces of a family | The face CSS font matching picks |
| An inherited weight | The weight `bolder` and `lighter` give |
| A BCP 47 locale | The script it is written in, which decides the per-script fonts |
| Generic family settings per script | The family for a generic family and script, with the engine's fallbacks |
| Two font descriptions | Whether they select the same fonts |
| Font metrics and a `font-size-adjust` metric | The aspect value `from-font` takes |
| A font size, its metrics and a `font-size-adjust` value | The size the font is used at |
| Font feature settings in source order | The list the engine keeps; equality of two lists |
| A character | Its CSS text-spacing class |

## Rust API

| Item | What it does |
|---|---|
| `select_face`, `FontRequest`, `FaceCapabilities` | CSS font matching within a family. |
| `bolder_weight`, `lighter_weight` | The relative weights. |
| `script_for_locale`, `Script` | Scripts of locales; script names as WebKit's settings use them (`Arab`, `Hrkt`, `Hant`). |
| `GenericFamilies`, `GenericFamily` | The generic family settings table. |
| `FontDescription`, `Family`, `family_names_equal`, `family_name_hash` | Font descriptions and family name comparison. |
| `size_adjust_aspect`, `size_adjusted`, `SizeAdjustMetric`, `SizeMetrics` | `font-size-adjust`: the aspect `from-font` takes, and the size a font is scaled to for a given aspect. |
| `feature_settings`, `feature_settings_equal` | `font-feature-settings` as the engine keeps it. |
| `spacing_class`, `SpacingClass` | css-text-4 text-spacing classes. |

```rust
use fontvalues::{select_face, script_for_locale, FaceCapabilities, FontRequest};

let faces = [FaceCapabilities::fixed(400.0, 100.0, 0.0), FaceCapabilities::fixed(700.0, 100.0, 0.0)];
assert_eq!(select_face(FontRequest { weight: 600.0, ..FontRequest::default() }, &faces), Some(1));
assert_eq!(script_for_locale("zh-TW").name(), "Hant");
```

`textshape` re-exports all of these, so a program that also resolves fonts can name either crate. The Rust API is a window onto the engine for tests and tools; the crates above use the C++ types directly. All calls run on the process's one engine thread ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)), after `webnames`' `NAME_TABLES` initializer has built the generic family names there. The crate does no I/O.

## What C++ it compiles

11 `.cpp` files, listed in [native/sources.txt](native/sources.txt), under `native/Source/WebCore/platform/graphics/` and `platform/text/`, plus the bridge between Rust and C++, [shim/fontvalues_ffi.cpp](shim/fontvalues_ffi.cpp).

These files live here and nowhere else, and are edited here. They came from `textshape` on 2026-12-21, when the font values were separated from the font backend so that the CSS parser no longer links Skia or fontconfig; before that, most of the headers were in `cssparse` and `domtree`. `skia/FontDescriptionSkia.cpp` keeps its upstream path: it is the Skia port's definition of two `FontCascadeDescription` functions and needs nothing of Skia. [native/forwarding.tsv](native/forwarding.tsv) lists the `<WebCore/X.h>` names other code uses for the headers, and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit.

Changes from upstream: `SystemFontDatabase` is a process-wide object of its own instead of a member of the font cache, and its platform answer comes from the installed provider (see above).

## Dependencies

`margen-wtf`, `gfxtypes` (colours for font palettes, the drawing value enums in `TextFlags`) and `webnames` (the generic family names such as `-webkit-monospace`). The test [tests/boundary.rs](tests/boundary.rs) checks that every header the native code includes is this crate's own or one of those crates', and that no font backend header (Skia, HarfBuzz, fontconfig, FreeType) is included.

## Tests

`margen-build fontvalues` builds and runs them remotely. The expected values come from the specifications (CSS Fonts 4 font matching and relative weights, css-text-4 spacing classes, BCP 47 script subtags) or from hand calculation.

```
cargo test -p fontvalues
```
