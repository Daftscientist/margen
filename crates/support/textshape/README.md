# textshape

WebKit's font layer, below the CSS parser: the font *values* (font descriptions, choosing a face within a family, the generic families an application configures per script, the script a locale is written in, `font-size-adjust`, font feature settings, the text flags shaping reads and the character classes of CSS text spacing, the text run and glyph buffer types) and the font *backend* that turns them into fonts and glyphs: the font cache, which finds installed fonts through fontconfig and loads them as Skia typefaces, font cascades with their fallback, glyph lookup, and the two shapers that measure text. It runs the engine's own code. It measures and shapes text, and draws it through `paintlist`'s drawing calls (`FontCascade::draw_text` in the Rust API); the pixels come from whichever paint backend the host installs, such as `pixpaint`.

## What it is

When the CSS parser reads `font: italic bold 16px "DejaVu Sans", sans-serif`, the result is a `FontCascadeDescription`: a family list, a size, a weight, a width, a slope, a locale and many smaller settings (`font-feature-settings`, `font-variant-*`, `font-palette`, `font-size-adjust`, `text-spacing`). The style resolver fills it in, the DOM stores it in every computed style, and the font backend turns it into fonts and glyphs. This crate holds that description, the rules that operate on it, and the backend that resolves it to fonts:

| Area | Engine types |
|---|---|
| Descriptions | `FontDescription`, `FontCascadeDescription`, `FontCascadeEnums`, `FontCreationContext` |
| Face selection | `FontSelectionAlgorithm` (CSS Fonts 4, section 5.2), `FontSelectionValue`, the `bolder` and `lighter` tables |
| Families | `FontGenericFamilies` (the per-script generic family settings), `FontFamilySpecificationNull` |
| Scripts | `LocaleToScriptMapping` (locale to ICU script, script names to codes) |
| Settings | `FontTaggedSettings` (feature and variation settings), `FontFeatureValues`, `FontPalette`, `FontPaletteValues`, `FontSizeAdjust` |
| Text | `TextFlags`, `TextSpacing`, `TextRun`, `TextMeasurementCache`, `GlyphBuffer`, `FontMetrics`, `FontBaseline` |
| Fonts | `FontCache` (installed fonts through fontconfig, system fallback, the last resort font), `FontPlatformData` (a Skia typeface at a size), `Font` (metrics, glyph widths and bounds), `FontRanges`, `GlyphPage`, `FontCustomPlatformData` (web font data, WOFF), the OpenType tables (vertical metrics, MATH) |
| Cascades and shaping | `FontCascade`, `FontCascadeFonts` (the fonts of a family list, with fallback), `FontCascadeCache`, `WidthIterator` (simple text: one glyph per character), `ComplexTextController` (HarfBuzz through `SkiaHarfBuzzFont`), `StringTruncator`, `SystemFallbackFontCache` |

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
| A font description and the installed fonts | A font cascade: its primary font and metrics, and for each character the font and glyph it is drawn with |
| A family name | The installed family that matches it, if any |
| A text and a font cascade | The shaper the engine picks, the width layout uses, and the shaped glyphs with their advances, string offsets and fonts |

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
| `FontCascade`, `FontInfo`, `GlyphInfo` | A font description resolved to installed fonts: the primary font with its metrics, and the glyph (and font) for a character, with fallback. |
| `FontCascade::width`, `shape`, `shaper`, `Shaper`, `ShapedRun`, `ShapedGlyph` | Text measured as layout measures it, and shaped by either shaper. |
| `installed_family` | Family matching against the installed fonts. |

```rust
use textshape::{select_face, script_for_locale, FaceCapabilities, FontRequest};

let faces = [FaceCapabilities::fixed(400.0, 100.0, 0.0), FaceCapabilities::fixed(700.0, 100.0, 0.0)];
assert_eq!(select_face(FontRequest { weight: 600.0, ..FontRequest::default() }, &faces), Some(1));
assert_eq!(script_for_locale("zh-TW").name(), "Hant");
```

The Rust API is a window onto the engine for tests and tools; the crates above use the C++ types directly. All calls run on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares, after `webnames`' `NAME_TABLES` initializer has built the generic family names there. Which fonts are installed is fontconfig's answer: the system's fonts, or those of the configuration named in `FONTCONFIG_FILE`, read once, when the first font is looked up. This is the crate's only I/O: fontconfig reads its configuration and the font files it lists.

## What C++ it compiles

43 `.cpp` files, listed in [native/sources.txt](native/sources.txt), under `native/Source/WebCore/platform/graphics/` (with its `skia/`, `opentype/` and `glib/` directories), `platform/text/` and `platform/glib/`, plus the bridges between Rust and C++, [shim/textshape_ffi.cpp](shim/textshape_ffi.cpp) (the values) and [shim/fonts_ffi.cpp](shim/fonts_ffi.cpp) (fonts, cascades and shaping).

These files live here and nowhere else, and are edited here. The value layer came from `cssparse` (most of the font value headers and `FontFeatureValues.cpp`), from `domtree` (`TextRun.h`, `TextMeasurementCache.h`, `GlyphBuffer.h`, `FontCascadeEnums.h`) and from `webkit/`. The backend came from `domtree` (`Font.h`, `FontCascade.h`, `FontPlatformData.h`, `FontRanges.h`, `GlyphPage.h` and the other backend headers), from `cssparse` (`SystemFontDatabase.h`) and from `webkit/` (every backend `.cpp`, the Skia font files, the OpenType and WOFF files, `SystemSettings`). [native/forwarding.tsv](native/forwarding.tsv) lists the `<WebCore/X.h>` names other code uses for the headers, and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit.

Text drawing (`FontCascadePaint.cpp`, `FontPaint.cpp`) moved in with `pixpaint` (#117) and draws through `paintlist`. The Skia-specific parts stayed with the backend: `FontCascade::drawGlyphs` is in `pixpaint`'s `FontPaintSkia.cpp`, and glyph outlines come from a function the backend installs (`Font::setPlatformGlyphPathFunction`); with no backend installed a glyph has an empty outline.

What stayed above the crate, so that it names no DOM or rendering type:
- The legacy line layout's `TextLayout`, which `ComplexTextController.cpp` held, is `rendering/line/LegacyTextLayout.{h,cpp}`; `FontCascade::createLayout` became `legacyTextLayout()` there.
- The shaping cache's display-list slot (`TextShapingResultAndDisplayList::displayList`) is gone; nothing read or wrote it.

Earlier, for the value layer: three functions that read a loaded font (`FontCascadeDescription::resolveFontSizeAdjustFromFontIfNeeded`, `TextSpacing::getHalfWidthFontIfNeeded`, `textAutospaceSize`) went to `Font.cpp`, which is now here too. The CSS keyword helpers of `FontCascadeDescription` (`keywordSizeAsIdentifier`, `setKeywordSizeFromIdentifier`) are free functions in `cssparse`'s `css/FontKeywordSizeInlines.h`, since they need the CSS keyword list. `RangeZoomOptions` is defined here and named `CSS::RangeZoomOptions` in the CSS code. The `font-size-adjust` size computation that `FontPlatformData` uses is `FontSizeAdjust::adjustedSize` here.

## Dependencies

`margen-wtf`, `gfxtypes`, `paintlist` (the drawing calls text is drawn with), `webnames` (for the generic family names such as `-webkit-monospace`), `resload` (`SharedBuffer` for font data and `TrustedFonts.h`; `webdata` comes with it) and `margen-skia` (Skia's typefaces, its fontconfig font manager and FreeType scanner, and the system libraries it links). The build also asks pkg-config for fontconfig, FreeType and HarfBuzz (with `harfbuzz-icu`), which the backend includes and calls directly. The test [tests/boundary.rs](tests/boundary.rs) checks that every header the native code includes is this crate's own or one of those crates': no CSS parser, no DOM, no style, no rendering, of the paint layer only `paintlist`, and of Skia only the font headers, none of its drawing or GPU headers. Includes inside other ports' blocks (`USE(CORE_TEXT)`, `PLATFORM(COCOA)`, `USE(CAIRO)`, `USE(FREETYPE)`) are ignored, since this port never compiles them.

`cssparse` names the crate in its Rust code, so this crate's library, Skia and the system font libraries are part of its link and of every link above it; the DOM crates reach the headers through `cssparse`'s include roots.

## Tests

`margen-build textshape` builds and runs them remotely. The expected values come from the specifications (CSS Fonts 4 font matching and relative weights, css-text-4 spacing classes, BCP 47 script subtags) or from hand calculation.

[tests/fonts.rs](tests/fonts.rs) runs the backend over two real fonts in [tests/data](tests/data), installed through a private fontconfig configuration so that no system font takes part: Ahem, whose glyphs are one em wide, so widths are exact (`ABC` at 20px is 60px through both shapers), and Noto Sans Devanagari, which has no Latin letters. They check family matching, the primary font and its metrics, glyph lookup through the family list and through system fallback, the shaper the engine picks, widths, and HarfBuzz shaping of नमस्ते, whose conjunct gives fewer glyphs than characters.
