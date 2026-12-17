# textshape

WebKit's font layer, below the CSS parser. So far it holds the font *values*: font descriptions, choosing a face within a family, the generic families an application configures per script, the script a locale is written in, `font-size-adjust`, font feature settings, the text flags shaping reads and the character classes of CSS text spacing. It also holds the text run and glyph buffer types that shaping fills. It runs the engine's own code.

## What it is

When the CSS parser reads `font: italic bold 16px "DejaVu Sans", sans-serif`, the result is a `FontCascadeDescription`: a family list, a size, a weight, a width, a slope, a locale and many smaller settings (`font-feature-settings`, `font-variant-*`, `font-palette`, `font-size-adjust`, `text-spacing`). The style resolver fills it in, the DOM stores it in every computed style, and the font backend turns it into fonts and glyphs. This crate holds that description and the rules that operate on it without opening a font:

| Area | Engine types |
|---|---|
| Descriptions | `FontDescription`, `FontCascadeDescription`, `FontCascadeEnums`, `FontCreationContext` |
| Face selection | `FontSelectionAlgorithm` (CSS Fonts 4, section 5.2), `FontSelectionValue`, the `bolder` and `lighter` tables |
| Families | `FontGenericFamilies` (the per-script generic family settings), `FontFamilySpecificationNull` |
| Scripts | `LocaleToScriptMapping` (locale to ICU script, script names to codes) |
| Settings | `FontTaggedSettings` (feature and variation settings), `FontFeatureValues`, `FontPalette`, `FontPaletteValues`, `FontSizeAdjust` |
| Text | `TextFlags`, `TextSpacing`, `TextRun`, `TextMeasurementCache`, `GlyphBuffer`, `FontMetrics`, `FontBaseline` |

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
use textshape::{select_face, script_for_locale, FaceCapabilities, FontRequest};

let faces = [FaceCapabilities::fixed(400.0, 100.0, 0.0), FaceCapabilities::fixed(700.0, 100.0, 0.0)];
assert_eq!(select_face(FontRequest { weight: 600.0, ..FontRequest::default() }, &faces), Some(1));
assert_eq!(script_for_locale("zh-TW").name(), "Hant");
```

The Rust API is a window onto the engine for tests and tools; the crates above use the C++ types directly. All calls run on one engine thread inside the crate.

## What C++ it compiles

11 `.cpp` files, listed in [native/sources.txt](native/sources.txt), under `native/Source/WebCore/platform/graphics/` and `platform/text/`, plus the bridge between Rust and C++, [shim/textshape_ffi.cpp](shim/textshape_ffi.cpp).

These files live here and nowhere else, and are edited here. They came from `cssparse` (most of the font value headers and `FontFeatureValues.cpp`), from `domtree` (`TextRun.h`, `TextMeasurementCache.h`, `GlyphBuffer.h`, `FontCascadeEnums.h`) and from the unclaimed `webkit/` tree (the `.cpp` files of the descriptions, face selection, generic families, scripts, text flags and text spacing). [native/forwarding.tsv](native/forwarding.tsv) lists the `<WebCore/X.h>` names other code uses for the headers, and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit.

Three functions that read a loaded font were moved out of the value files to `webkit/Source/WebCore/platform/graphics/Font.cpp`, with the font backend: `FontCascadeDescription::resolveFontSizeAdjustFromFontIfNeeded`, `TextSpacing::getHalfWidthFontIfNeeded` and `textAutospaceSize`. Their declarations stay with their classes. The CSS keyword helpers of `FontCascadeDescription` (`keywordSizeAsIdentifier`, `setKeywordSizeFromIdentifier`) moved to `cssparse` as free functions in `css/FontKeywordSizeInlines.h`, since they need the CSS keyword list. `RangeZoomOptions` (whether a range is checked against the zoomed or the unzoomed value) is defined here and named `CSS::RangeZoomOptions` in the CSS code. The `font-size-adjust` size computation that `FontPlatformData` uses is `FontSizeAdjust::adjustedSize` here; it was `Style::adjustedFontSize` in `style/`, which the font backend should not reach.

## Dependencies

`margen-wtf`, `gfxtypes` and `webnames` (for the generic family names such as `-webkit-monospace`). The test [tests/boundary.rs](tests/boundary.rs) checks that every header the native code includes is this crate's own or one of those crates': no CSS parser, no DOM, no style, no rendering, and no Skia, HarfBuzz, FreeType or fontconfig. Includes inside other ports' blocks (`USE(CORE_TEXT)`, `PLATFORM(COCOA)`) are ignored, since this port never compiles them.

`cssparse` links this crate's library; the DOM crates reach the headers through `cssparse`'s include roots.

## What is not here yet

The font backend: `Font`, `FontCascade`, `FontCache`, `FontPlatformData`, `FontRanges`, the glyph pages, `WidthIterator`, `ComplexTextController` and the Skia, HarfBuzz and FreeType files. They stay in `webkit/` and `domtree` until a Skia crate exists to link against and the build image has the fontconfig headers. Until then the crate opens no font, looks up no glyph and measures no text. See [docs/DECISIONS.md](../../docs/DECISIONS.md) ("textshape, the font value layer"), [docs/STUBS.md](../../docs/STUBS.md) and [docs/plans/textshape.md](../../docs/plans/textshape.md).

## Tests

`margen-build textshape` builds and runs them remotely. The expected values come from the specifications (CSS Fonts 4 font matching and relative weights, css-text-4 spacing classes, BCP 47 script subtags) or from hand calculation.
