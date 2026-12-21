# Plan: `textshape`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Status (2026-12-17)

The crate exists (`crates/support/textshape`, branch `agent/textshape-crate`) with the font value layer of this plan's phase 1: 32 files and 11 translation units, git-moved from `cssparse`, `domtree` and `webkit/`, depending on `margen-wtf`, `gfxtypes` and `webnames`. `cssparse` links it; the DOM crates reach its headers through `cssparse`. Its tests run CSS font matching, relative weights, locale scripts, the generic families per script, description equality, feature settings, `font-size-adjust` and the text-spacing classes, and check the crate boundary. The DOM crates' test links each lost one undefined symbol (the `FontGenericFamilies` constructor) and gained none: 153, 155 and 153 became 152, 154 and 152 at the time (see the status note below for the numbers after #98 and #99).

The cuts made: the three functions that read a `Font` (`resolveFontSizeAdjustFromFontIfNeeded`, `getHalfWidthFontIfNeeded`, `textAutospaceSize`) moved to `Font.cpp`; the CSS keyword helpers of `FontCascadeDescription` became free functions in `cssparse`'s `css/FontKeywordSizeInlines.h`; `RangeZoomOptions` has its own header here; `maximumAllowedFontSize` is in `FontDescription.h`.

Not done: the backend (phases 2 and 3 of this plan). It waits for a `margen-skia` crate, for `libfontconfig-dev` in the build image, and for the cuts in "Dependencies to cut" below (`SharedBuffer`, glyph paths, the drawing half of `FontCascade`, the line-layout reach). Until then there are no tests of real font loading, font cascades, glyph lookup or shaped widths. See [DECISIONS.md](../DECISIONS.md), 2026-12-17 "textshape, the font value layer".

This is a partial delivery: the package's backend criteria are open and move to a follow-up backend package (below). The source manifests [G6-paint-sources.txt](../cut/G6-paint-sources.txt) and [G7-textshape-backend-sources.txt](../cut/G7-textshape-backend-sources.txt) list `LocaleToScriptMapping`, `TextFlags`, `TextSpacing`, `RangeZoomOptions.h` and `TextMeasurementCache.h` as `textshape`'s.

### Status note (2026-12-17, after the second review)

The review agreed that the backend cannot move in this package: it needs a crate that builds Skia and the fontconfig headers in the build image, and neither is this package's to add. What changed since the first delivery:

- The branch is rebased onto `resload` (#98) and the strings and locales change (#99). After those, the `domtree`, `markdom` and `svgdom` test links lack 28, 30 and 28 symbols on main and 27, 29 and 27 with `textshape` (the `FontGenericFamilies` constructor is gone; nothing is added). `FontCascade`'s copy constructor is the only font symbol left. The other 26 are files and blobs, image and style sheet loading, subresource integrity, private click measurement, `SleepDisabler`, `PlatformKeyboardEvent` and `ScrollAlignment`. Fonts are therefore one symbol of the Stage 1 link blocker, not a group of them; the rest belongs to the packages that own files, loading and input.
- The first backend cut from "Dependencies to cut" is made: `Style::adjustedFontSize` is now `FontSizeAdjust::adjustedSize` in this crate, so `FontPlatformData.cpp` no longer includes `style/`. `textshape::size_adjusted` and its tests cover it.
- A cheap way to drop the last font symbol before the backend lands, not taken here: `FontCascade`'s copy constructor only copies members (its body is in `FontCascade.cpp`), so it could be defined in `FontCascade.h`. That changes a backend header to satisfy a link rather than to cut a dependency, so it is left to the hub to decide.

### Status note (2026-12-17, the font backend)

The follow-up below is done (branch `agent/textshape-backend`), on top of `margen-skia` (#102) and the Stage 1 link work (#103):

- The backend is in the crate: 75 files git-moved from `webkit/`, `domtree` and `cssparse` with their records, so the crate holds 107 files and 43 translation units. `NotImplemented.h` moved from `domtree` to `webdata`. `textshape` depends on `margen-skia` and `resload` as well as `margen-wtf`, `gfxtypes` and `webnames`; `cssparse` names it in Rust, so Skia and the font libraries are in every link from `cssparse` up.
- The cuts differ from step 1 in three places. Glyph outlines: instead of a neutral `GlyphOutline`, `pathForGlyph` and `platformPathForGlyph` moved to the paint files in `webkit/` (`FontPaint.cpp`, `skia/FontPaintSkia.cpp`) with their `Path` cache, which `Font` keeps as an opaque `Font::GlyphPathCache`; nothing in the crate asked for outlines. Drawing: `drawText` and the display-list functions moved to `webkit/.../FontCascadePaint.cpp` and `drawGlyphs` to `skia/FontPaintSkia.cpp`, without a `paint` feature; `Font::buildTextBlob` stays (it only builds an `SkTextBlob` from glyphs, which is Skia's font code). Font data: `Font::create` from bytes was already gone, and `TrustedFonts.h` is reached through `resload`. The legacy line layout cut is as planned (`rendering/line/LegacyTextLayout.{h,cpp}`).
- Tests: two bundled fonts (Ahem, and Noto Sans Devanagari for fallback and HarfBuzz shaping) under a private `FONTCONFIG_FILE`; family matching, the primary font and its metrics, glyph lookup through the list and through fallback, exact Ahem widths through both shapers, the conjunct of a Devanagari word, and a run mixing the two fonts. The fallback tests need no system font, so none is skipped. `textshape` passes 35 tests (28 before).
- The `domtree`, `markdom` and `svgdom` test links lose `FontCascade`'s copy constructor and gain nothing: 4 undefined symbols each on main (d835775e) become 3, all `CachedImage`.

See [DECISIONS.md](../DECISIONS.md), 2026-12-17 "textshape, the font backend", and [STUBS.md](../STUBS.md).

## Follow-up: the font backend

A separate package, after its prerequisites. It meets the criteria this package left open: the font, font-cascade, glyph and shaping files git-moved into `textshape`, and tests with real fonts.

**Prerequisites, outside `textshape`:**

1. A `margen-skia` crate that builds Skia's font subset (`SkTypeface`, `SkFont`, `SkFontMgr_fontconfig`, `SkFontScanner_FreeType`, `SkData`, `SkStream` and the core they reach) from `webkit/Source/ThirdParty/skia`, CPU only. `textshape` links it; `pixpaint` later links the same crate, so the engine has one Skia.
2. `libfontconfig-dev` in `.depot/cargo.Dockerfile` (FreeType and HarfBuzz are already there through `libharfbuzz-dev`). `FontCacheSkia.cpp` and `SkiaSystemFallbackFontCache.cpp` include fontconfig.
3. An owner for `ThreadGlobalData`, `Timer` and `SharedBuffer`, which `FontCache` and `FontPlatformData` use. If no lower crate takes them, `FontCache` gets its own thread-specific slot and an injected purge scheduler instead (see "Thread-global slot and Timer" above).

**Steps, in `textshape`:**

1. Make the remaining cuts of "Dependencies to cut": the legacy line layout out of `ComplexTextController.cpp` (to `rendering/line/`), `Font::create` from bytes and `TrustedFonts.h` out of `Font.h`, glyph outlines as a neutral `GlyphOutline` instead of `Path`, the drawing and recording half of `FontCascade` (`drawText`, `displayListForTextRun`, `canUseGlyphDisplayList`) and `Font::buildTextBlob` out of the crate's default build.
2. Git-move `Font`, `FontCascade`, `FontCascadeFonts`, `FontCascadeCache`, `FontCache`, `FontPlatformData`, `FontRanges`, `GlyphPage`, `GlyphMetricsMap`, `WidthIterator`, `ComplexTextController`, `StringTruncator`, `SystemFallbackFontCache`, `SystemFontDatabase`, the OpenType and WOFF files, `SystemSettings` and `SystemFontDatabaseGLib.cpp`, and the Skia font files (`FontCacheSkia`, `FontCascadeSkia`, `FontPlatformDataSkia`, `FontSkia`, `GlyphPageSkia`, `ComplexTextControllerSkia`, `SkiaHarfBuzzFont*`, `SkiaSystemFallbackFontCache`, `FontCustomPlatformDataSkia`, `FontRenderOptionsSkia`, `FontVariationsSkia`) into the crate, with their records. `Font.h` and `FontCascade.h` come from `domtree`, the rest from `webkit/`.
3. Move the three functions this package parked in `Font.cpp` (`resolveFontSizeAdjustFromFontIfNeeded`, `getHalfWidthFontIfNeeded`, `textAutospaceSize`) with it.
4. Tests (see "Tests to add", phase 2): a private `FONTCONFIG_FILE` that lists only a bundled test font (Ahem, from `tests/samples/resources/`), family matching against it, a font cascade over it, glyph lookup, and the width of a shaped run through both `WidthIterator` and `ComplexTextController`; fallback tests skip with a message when the system has no fallback font.
5. Measure the `domtree`, `markdom` and `svgdom` test links before and after: `FontCascade`'s copy constructor should go, and nothing should be added.

## Purpose

Fonts and text shaping below the CSS model: font description and selection values, font matching through fontconfig, the font cache and system fallback, glyph pages and metrics, TextRun, WidthIterator and ComplexTextController (HarfBuzz through SkiaHarfBuzzFont), StringTruncator, WOFF and OpenType tables. Skia's font subsystem (SkTypeface, SkFont, SkFontMgr_fontconfig) is its backend (G6 decision D3). It draws nothing and records nothing. Drawing text, glyph paths as Path, and the glyph display-list cache sit above it, either behind an optional `paint` feature or in paintlist, pixpaint or paintcompose.

## Depends on

- margen-wtf (exists; WTF, ICU and glib link)
- margen-build (build-dependency, exists)
- margen-skia (NEW, G6 Z2; textshape needs only the font subset: SkTypeface/SkFont/SkFontMgr_fontconfig/SkFontScanner_FreeType/SkData/SkStream, plus the Skia core they reach, which G6 D3 measured as 434 seams that stay inside Skia)
- gfxtypes (NEW, G6 Z3/O2; FloatRect, FloatPoint, FloatSize, LayoutRect, Color, Glyph.h, GlyphBufferMembers.h, TabSize.h, RenderingResourceIdentifier.h; cssparse vendors Color*/FloatPoint/AffineTransform TUs today)
- a small support crate for platform/ThreadGlobalData, Timer/ThreadTimers/MainThreadSharedTimer, PAL ThreadGlobalData, SharedBuffer and Logging (NEW; cssparse vendors the first four as TUs today, and SharedBuffer is classified paintlist in docs/cut/G6-paint-sources.txt:3)
- paintlist (NEW, G6 Z3), only under an optional `paint` feature (drawText/displayListForTextRun/glyph Path). The default build must not depend on it
- system libraries: harfbuzz (hb.h, hb-icu.h, hb-ot.h), fontconfig, freetype (through Skia's FreeType scanner)

## Where its code comes from

- webkit/Source/WebCore/platform/graphics/{ComplexTextController,Font,FontCache,FontCascade,FontCascadeCache,FontCascadeDescription,FontCascadeFonts,FontDescription,FontFamilySpecificationNull,FontFeatureValues,FontGenericFamilies,FontPlatformData,FontRanges,FontRenderOptions,FontSelectionAlgorithm,FontSelector,FontTaggedSettings,StringTruncator,SystemFallbackFontCache,SystemFontDatabase,TextRun,WidthIterator,WOFFFileFormat}.{h,cpp}
- webkit/Source/WebCore/platform/graphics/{FontBaseline,FontCascadeEnums,FontCascadeInlines,FontCreationContext,FontCustomPlatformData,FontInlines,FontMetrics,FontPalette,FontPaletteValues,FontSelectorClient,FontSizeAdjust,GlyphBuffer,GlyphMetricsMap,GlyphPage,Latin1TextIterator,ComposedCharacterClusterTextIterator,SurrogatePairAwareTextIterator,ShouldLocalizeAxisNames,TextMeasurementCache,TextRunHash,TextRunIterator,TextShapingResultAndDisplayList}.h
- webkit/Source/WebCore/platform/graphics/skia/{ComplexTextControllerSkia,FontCacheSkia,FontCascadeSkia,FontCustomPlatformDataSkia,FontDescriptionSkia,FontPlatformDataSkia,FontRenderOptionsSkia,FontSkia,FontVariationsSkia,GlyphPageSkia,SkiaHarfBuzzFont,SkiaHarfBuzzFontCache,SkiaSystemFallbackFontCache}.cpp (+ their .h, FontCascadeSkiaInlines.h)
- webkit/Source/WebCore/platform/graphics/opentype/{OpenTypeMathData,OpenTypeVerticalData}.{h,cpp}, OpenTypeTypes.h, OpenTypeUtilities.h, FontMemoryResource.h
- webkit/Source/WebCore/platform/graphics/freetype/{FcUniquePtr,RefPtrFontconfig,FontSetCache,FontCacheFreeType}.h, platform/graphics/harfbuzz/HbUniquePtr.h
- missing from the G6 manifest but compiled on this port and needed: platform/graphics/glib/SystemFontDatabaseGLib.cpp (SourcesGTK.txt:83), platform/glib/SystemSettings.{h,cpp} (SourcesGLib.txt:32), platform/text/{LocaleToScriptMapping,TextFlags,TextSpacing}.{h,cpp} (Sources.txt:1625-1633), platform/text/WritingMode.h, generated DerivedSources/WebKitFontFamilyNames.{h,cpp}

## Status before this plan

textshape belongs to G6 package Z4 ("crates textshape, imgcodec", after Z1 and Z2; docs/cut/G6-packages.md:26 and 248-250). The lead decided on 2026-12-01 that G6 extracts textshape (decision O3, G6-packages.md:283). No textshape work has landed. crates/support/textshape does not exist and is not in Cargo.toml's workspace members (only 16 crates there). What has landed: G6 P0 (merge 5e0a1495, PR #25) added PaintFont.h, PreparedGlyphRun.h and PaintBackend.h, and made GraphicsContext::drawGlyphs take `const PaintFont&` (GraphicsContext.h:316, 388). P3 (Path) and P9 (filters) were done inside G3 Z2 (8fc7d73d, a09a7f4a, PR #61). Still open: G6 P7/S9 ("text in the vocabulary"). GraphicsContext.h:34 still includes FontCascade.h, drawText is still virtual (GraphicsContext.h:309), Font::buildTextBlob is still in textshape (Font.h:242, FontSkia.cpp:224), and DisplayListItems.h:532 calls it. Also open: P10/S15 (SharedBuffer still holds sk_sp<SkData>, SharedBuffer.h:58, 93, 274, 294), P8, Z1, Z2 (no crates/internal/margen-skia) and Z3 (no gfxtypes or paintlist crate). G5 S7, the font bridge that splits the shaping cache from the display list (G5-design.md:128), is not implemented: TextShapingResultAndDisplayList.h:23 and 33 still hold RefPtr<const DisplayList>. The ownership manifest docs/cut/G6-paint-sources.txt lists 99 textshape files (38 TUs, about 11.6k lines). The G7 snapshot docs/cut/G7-textshape-backend-sources.txt differs from it: it adds Glyph.h and GlyphBufferMembers.h, and drops ShouldLocalizeAxisNames.h, TextMeasurementCache.h and WOFFFileFormat.*. The last measurement is the G6 P0 render boundary, where 73 seams are textshape's own uses of Skia font classes (G6-design.md:65), counted by scripts/g6-gate.sh TEXT_SOURCE (line 27). Downstream need: G3 records that domtree, markdom and svgdom fail to link on 116 undefined graphics/text/platform-leaf symbols, FontCascade among them ("the whole font stack follows it (G6 textshape)", G3-design.md:1212). textshape is therefore on the critical path for the DOM crates' test link.

## Dependencies to cut

### Legacy line layout lives in a textshape TU (upward to rendering)

**Evidence.** platform/graphics/ComplexTextController.cpp:33-34 includes RenderBlock.h/RenderText.h; lines 54-99 define class TextLayout, RenderBlock::constructTextRun(text, style), FontCascade::createLayout(RenderText&,...); FontCascade.h:51-52,77-79,131 declare RenderText/TextLayout/TextLayoutDeleter/createLayout; only caller rendering/line/BreakingContext.h:377,381

**Cut.** Move TextLayout, TextLayoutDeleter, createLayout and FontCascade::width(TextLayout&,...) into a new rendering/line/LegacyTextLayout.{h,cpp}, a free function legacyTextLayout(const FontCascade&, RenderText&, float, bool). It uses only ComplexTextController's public constructor. Coordinate with G5 I2, which owns rendering/line/**. FontCascade.h then names no RenderText.

### Font creation from raw bytes goes through the resource loader and lockdown-mode trust

**Evidence.** platform/graphics/Font.cpp:39 #include CachedFont.h; Font.cpp:80-89 Font::create(Ref<SharedBuffer>&&,...) calls CachedFont::createCustomFontData/platformDataFromCustomData (loader/cache/CachedFont.cpp:181-231); Font.h:32 includes platform/TrustedFonts.h, whose .cpp:874-880 hashes with PAL::Crypto::CryptoDigest (SHA-256). A grep of Source/WebCore and Source/Margen finds no caller of this overload

**Cut.** Delete the SharedBuffer overload (Font.h:112, Font.cpp:80-89). If a byte-level entry is wanted, add FontCustomPlatformData::createFromBytes(SharedBuffer&, itemInCollection) in textshape, which converts WOFF and calls FontCustomPlatformData::create. That is the trust-free half of CachedFont::createCustomFontDataSystemParser, and CachedFont then calls it. Move the enum DownloadableBinaryFontTrustedTypes to a value header such as platform/graphics/FontParsingPolicy.h. TrustedFonts.cpp (the hash table and the crypto) stays with resload.

### Font-size-adjust helper lives in style/

**Done (2026-12-17):** the helper is `FontSizeAdjust::adjustedSize` in `textshape`, rather than a free function with a forwarder, because `Style::adjustedFontSize` had no other caller; `FontPlatformData.cpp` no longer includes `StyleFontSizeFunctions.h`, and `FontCacheSkia.cpp` no longer included it already.

**Evidence.** platform/graphics/FontPlatformData.cpp:28-29 include RenderStyleConstants.h, StyleFontSizeFunctions.h; line 102 calls Style::adjustedFontSize(computedSize, fontSizeAdjust, metrics) defined at style/StyleFontSizeFunctions.cpp:184-213 (pure arithmetic on FontSizeAdjust+FontMetrics); skia/FontCacheSkia.cpp:32 includes StyleFontSizeFunctions.h without using it

**Cut.** Move adjustedFontSize(float, const FontSizeAdjust&, const FontMetrics&) into textshape, in FontSizeAdjust.h or a new FontSizeAdjust.cpp. Style::adjustedFontSize becomes an inline forwarder (G4 owns style/). Remove the stale includes in FontPlatformData.cpp:28 and FontCacheSkia.cpp:32.

### Stale css/style includes in textshape files

**Evidence.** FontCascadeCache.cpp:33 includes style/fonts/CSSFontSelector.h but only uses FontSelector* (lines 104-119); FontDescription.h:28 includes css/values/primitives/CSSPrimitiveNumericRange.h only for CSS::RangeZoomOptions (FontDescription.h:51; enum at CSSPrimitiveNumericRange.h:52)

**Cut.** Drop the CSSFontSelector include. Move enum RangeZoomOptions into a platform value header (for example platform/graphics/FontZoomOptions.h). CSSPrimitiveNumericRange.h includes that header and keeps the name CSS::RangeZoomOptions with a using-declaration.

### Text drawing reaches the Skia raster backend (pixpaint, above textshape)

**Evidence.** skia/FontCascadeSkia.cpp:31,43 static_cast<GraphicsContextSkia*>(&ctx)->drawSkiaText(font.buildTextBlob(...)); Font.h:242 / FontSkia.cpp:224 buildTextBlob; DisplayListItems.h:532 calls it; SkiaPaintBackend.cpp:35 already wraps it

**Cut.** Do G6 P7/S9 (G6-packages P7). FontCascade::drawGlyphs calls context.drawGlyphs(const PaintFont&, ...) or drawPreparedGlyphRun(paintBackend().prepareGlyphRun(...)). buildTextBlob moves to pixpaint's SkiaPreparedGlyphRun, with downcast<Font> as S9(b) allows. textshape keeps only the SkFont accessors that pixpaint reads.

### Glyph paths need Path/PathSkia (paintlist/pixpaint)

**Evidence.** skia/FontSkia.cpp:31,43 PathSkia::create(*skPath); Font.h:191,295 pathForGlyph/platformPathForGlyph and Font.h:339 member unique_ptr<GlyphMetricsMap<std::optional<Path>>> (so ~Font needs ~Path); GlyphMetricsMap.h:33 includes Path.h; users: FontCascade.cpp GlyphToPathTranslator (~1830-1870) and lineSegmentsForIntersectionsWithRect (rendering/TextDecorationPainter.cpp:213)

**Cut.** textshape exposes Font::glyphOutline(Glyph), which returns a neutral GlyphOutline: a Vector of move/line/quad/cubic/close commands on FloatPoint, filled by walking the SkPath. The Path cache becomes an opaque attachment (unique_ptr with an out-of-line deleter). Font::pathForGlyph, GlyphToPathTranslator and lineSegmentsForIntersectionsWithRect move to platform/graphics/FontCascadePaint.cpp, which is compiled only under textshape's `paint` feature (dep paintlist) or in paintcompose. No PathSkia anywhere in textshape.

### Shaping cache owns display lists; FontCascade records and draws

**Evidence.** TextShapingResultAndDisplayList.h:23,33 RefPtr<const DisplayList::DisplayList>; FontCascadeFonts.cpp:609-645 caches it; FontCascade.cpp:28-38 include DisplayList.h, DisplayListRecorderImpl.h, GraphicsContext.h; drawText/drawEmphasisMarks/displayListForTextRun/displayListForGlyphBuffer/drawGlyphBuffer at FontCascade.cpp:190-256,1562,1611; FontCascade.h:185 canUseGlyphDisplayList(const Style::ComputedStyle&) defined in FontCascadeSkia.cpp:47 (returns true)

**Cut.** Apply G5 S7 (the 'G6 font bridge'). The cache stores the shaping result plus an optional abstract PaintCacheAttachment (virtual destructor, defined in paintlist). The draw and record bodies move from FontCascade.cpp to FontCascadePaint.cpp, which is built under the `paint` feature or by paintlist/paintcompose. canUseGlyphDisplayList loses its Style parameter or moves to rendering/TextPainter.cpp, its only caller. With S9(c), GraphicsContext::drawText becomes a template, so paintlist does not link FontCascade.

### Thread-global slot and Timer vendored by cssparse (duplicate TUs on any link of both crates)

**Evidence.** FontCache.cpp:40,129-162 FontCacheThreadGlobalSlot on ThreadGlobalData (ThreadGlobalSlotKind::FontCache, ThreadGlobalData.h:53-60); FontCache.h includes Timer.h (purge timer); crates/cssparse/native/sources.txt compiles platform/ThreadGlobalData.cpp, Timer.cpp, ThreadTimers.cpp, MainThreadSharedTimer.cpp and PAL/pal/ThreadGlobalData.cpp

**Cut.** Move these TUs, plus platform/Logging.cpp and SharedBuffer.cpp, into a small support crate that cssparse and textshape both depend on. extract-native's --skip-vendored keeps one copy. Alternative: FontCache uses its own WTF::ThreadSpecific instead of the slot, and an injected purge scheduler replaces the Timer. Either way textshape must never compile these TUs itself.

### Font value TUs and generated names vendored by cssparse

**Evidence.** crates/cssparse/native/sources.txt compiles platform/graphics/FontFeatureValues.cpp (a textshape manifest TU) and generated WebKitFontFamilyNames.cpp; FontCache.cpp:41 and FontGenericFamilies.cpp:37 use WebKitFontFamilyNames; cssparse and domtree also vendor header copies of 14 and 16 textshape headers (FontCascade.h, Font.h, FontDescription.h, ...)

**Cut.** textshape owns FontFeatureValues.cpp and WebKitFontFamilyNames.{h,cpp}. cssparse depends on textshape with default-features = false (value layer only, no Skia), which is downward in the CUT-PLAN order (textshape < tokenizers). It is re-vendored with --skip-vendored crates/support/textshape, as are domtree, markdom and svgdom.

### Value TUs reference backend bodies (blocks a Skia-free value layer)

**Evidence.** platform/text/TextSpacing.cpp:29,151 font.halfWidthFont() (Font backend); FontCascadeDescription.cpp:38,147 FontCascade::shouldDisableFontSubpixelAntialiasingForTesting(); TextFlags.cpp:29 includes FontCascade.h

**Cut.** Move the testing flag into FontCascadeDescription (a static, with FontCascade forwarding to it). Move the TextSpacing function that returns font.halfWidthFont() into a backend TU, FontSkia.cpp or Font.cpp. After that, FontDescription, FontCascadeDescription, FontSelectionAlgorithm, FontTaggedSettings, FontFeatureValues, FontGenericFamilies, LocaleToScriptMapping, TextFlags and TextSpacing link with WTF and ICU only.

### System settings (GLib) shared with the Adwaita theme

**Evidence.** skia/FontCacheSkia.cpp:39,223 SystemSettings::singleton().defaultSystemFont(); glib/SystemFontDatabaseGLib.cpp:24-31; SystemSettings.h:30 includes FontRenderOptions.h (textshape); also used by platform/adwaita/{ScrollbarThemeAdwaita,ThemeAdwaita}.cpp and rendering/adwaita/RenderThemeAdwaita.cpp

**Cut.** SystemSettings already sits on textshape (it includes FontRenderOptions.h), so textshape owns platform/glib/SystemSettings.{h,cpp} and SystemFontDatabaseGLib.cpp. The theme code (pixpaint, cssstyle) uses it downward. Add both to the manifest.

### Upstream graphics vocabulary headers pulled by textshape headers

**Evidence.** FontPaletteValues.h:29 includes Gradient.h (only Color used, line 86); FontPlatformData.h and OpenType*/WOFF include SharedBuffer.h (paintlist in G6-paint-sources.txt:3, still with sk_sp<SkData>); Font.h includes PaintFont.h (paintlist)

**Cut.** Drop the Gradient.h include. Move SharedBuffer to the support crate after G6 P10/S15 removes SkData. PaintFont.h is a header-only interface (AbstractRefCounted), so textshape vendors it as a header with no TU; or it moves to gfxtypes.

## Ready to start

Yes.

### Waits for

- margen-skia crate (G6 Z2): needed for every linked test that touches Font/FontPlatformData/FontCache (phase 2). It can be started now from webkit/Source/ThirdParty/skia (30 MB src) with the core profile's CPU-only filter; its only stated dependency is P8, and P8 concerns WebCore's raster code, not Skia's build
- gfxtypes crate (G6 Z3): FloatRect/FloatPoint/LayoutRect/Color bodies for the phase 2 link. Until it exists, do NOT vendor those TUs into textshape (they would duplicate cssparse's)
- support crate for ThreadGlobalData/Timer/SharedBuffer/Logging (not yet assigned to any gate; proposed here), or the ThreadSpecific alternative inside textshape
- G6 P7/S9 (text in the vocabulary) and G6 P10/S15 (SharedBuffer without SkData) for the pixpaint and SkData cuts. textshape can do the textshape-side halves itself, but P7's GraphicsContext/DisplayListItems edits are G6-owned
- G5 I2 agreement for the rendering/line/LegacyTextLayout move, and G4 agreement for the StyleFontSizeFunctions forwarder
- the configured engine build dir (build/htmlcss, only on the old build container) for scripts/extract-native.py's -MM scan and the generated WebKitFontFamilyNames.{h,cpp}

## First task

GOAL: textshape phase 1. Make the font VALUE layer a real, independently buildable and testable crate (no Skia link, no paintlist), and remove the upward includes of the textshape sources that need no other crate. Branch: main. Read CLAUDE.md, docs/cut/G6-design.md (D3, S9, S19) and G6-packages.md (Z4), and docs/cut/G5-design.md S7.

STEPS
1. Engine-side cuts in webkit/Source/WebCore. Keep behaviour identical and change one concern per commit.
 a. Drop the unused includes: FontCascadeCache.cpp:33 (CSSFontSelector.h), FontCacheSkia.cpp:32 (StyleFontSizeFunctions.h), FontPlatformData.cpp:28 (RenderStyleConstants.h), FontPaletteValues.h:29 (Gradient.h). Add explicit includes wherever they were relied on transitively.
 b. Move adjustedFontSize (style/StyleFontSizeFunctions.cpp:184-213) into a new platform/graphics/FontSizeAdjust.cpp as WebCore::adjustedFontSize. Style::adjustedFontSize becomes an inline forwarder in StyleFontSizeFunctions.h. FontPlatformData.cpp:102 calls the WebCore one and drops StyleFontSizeFunctions.h.
 c. Move enum CSS::RangeZoomOptions (css/values/primitives/CSSPrimitiveNumericRange.h:52) to new platform/graphics/FontZoomOptions.h, with a using-alias kept in the CSS namespace. FontDescription.h includes only that header.
 d. Delete Font::create(Ref<SharedBuffer>&&, ...) (Font.h:112, Font.cpp:80-89; first confirm no caller in Source/WebCore and Source/Margen). Move DownloadableBinaryFontTrustedTypes and FontParsingPolicy into new platform/graphics/FontParsingPolicy.h, which TrustedFonts.h includes. Font.h stops including TrustedFonts.h, and Font.cpp stops including CachedFont.h.
 e. Value/backend split: move the testing flag behind FontCascade::shouldDisableFontSubpixelAntialiasingForTesting into FontCascadeDescription (FontCascadeDescription.cpp:147), with FontCascade forwarding to it. Move the TextSpacing function that calls font.halfWidthFont() (TextSpacing.cpp:151) into Font.cpp.
 f. Move TextLayout/createLayout out of ComplexTextController.cpp:33-99 and FontCascade.h:51-52,77-79,131 into rendering/line/LegacyTextLayout.{h,cpp}, and update BreakingContext.h:377-381. Ask the lead to add the Sources.txt and Headers.cmake lines. If G5 I2 objects, record the call site and leave f for phase 2.
2. Manifest: in docs/cut/G6-paint-sources.txt add, as textshape, platform/text/{LocaleToScriptMapping,TextFlags,TextSpacing}.*, platform/text/WritingMode.h, platform/glib/SystemSettings.*, platform/graphics/glib/SystemFontDatabaseGLib.cpp and the new headers. Note the G7-textshape-backend-sources.txt differences in the PR.
3. Crate crates/support/textshape (links = "margen_textshape"), modelled on crates/cssparse. Cargo features: `values` (default and the only one in phase 1). Reserve `backend` and `paint` for later, documented but empty. Value TUs: FontDescription, FontCascadeDescription, FontSelectionAlgorithm, FontTaggedSettings, FontFeatureValues, FontGenericFamilies, FontSizeAdjust (new), LocaleToScriptMapping, TextFlags, TextSpacing and generated WebKitFontFamilyNames. Vendor with a new `textshape` case in scripts/vendor-crates.sh (extract-native.py --skip-vendored crates/internal/margen-wtf), with scripts/native/textshape.{sources,flags}. This needs the configured build dir (BUILD_DIR). If it is unavailable, do steps 1-2 and stop with a report. Never hand-copy files without MANIFEST.tsv. build.rs uses margen_build::Native with .dep("margen_wtf") and the Skia defines block from cssparse/build.rs (headers only, no Skia link). Add shim/textshape_ffi.cpp with a C API and src/lib.rs with safe Rust wrappers.
4. Tests in crates/textshape/tests/values.rs: weight/width/slope matching (FontSelectionAlgorithm), FontTaggedSettings equality and hash, LocaleToScriptMapping ('zh-Hant'→Hant, 'ar'→Arab), FontCascadeDescription equality, generic-family per-script lookup, and adjustedFontSize for the ex/cap/ch/ic metrics.
5. If the value TUs still reference a backend or gfxtypes symbol at link time (check with nm on the archive: undefined WebCore:: symbols), cut the reference as in 1e. Do not vendor gfxtypes TUs (Color, FloatRect, FloatPoint; cssparse already compiles some of them) and do not vendor ThreadGlobalData/Timer. List anything unresolved in the PR.

DONE WHEN: `margen-build textshape` passes (build plus the new tests, release). `margen-build cssparse htmlparse` still passes with all 18 and 8 tests, and no test is weakened or removed. `nm` on the textshape test binary shows no Sk*, Render*, Style::, CSS[A-Z], CachedFont, GraphicsContext or DisplayList symbols. Every edited webkit file compiles in the engine (the monolithic build is a final comparison only, but say in the PR that the touched TUs were compiled). The PR lists each cut with its file:line before and after.

## Tests to add

- crates/textshape/tests/values.rs (phase 1, no Skia): FontSelectionAlgorithm picks the nearest weight, width and slope per CSS Fonts 4 §5.2; FontTaggedSettings equality, hash and order; FontFeatureValues lookup; FontCascadeDescription equality and hash; LocaleToScriptMapping maps 'zh-Hant' to Hant, 'ja' to Hira/Kana and 'ar' to Arab; FontGenericFamilies set/get per script; adjustedFontSize for each FontSizeAdjust metric
- crates/textshape/tests/shape.rs (phase 2): with FONTCONFIG_FILE pointing at a test config that lists only tests/samples/resources/Ahem.ttf (copied to crates/textshape/tests/fonts), shaping 'ABC' at 16px gives 3 glyphs with advance 16 each and ascent+descent 16; TextRun width through WidthIterator equals width through ComplexTextController for Latin text
- shape.rs: RTL and bidi run (Hebrew) gives reversed visual glyph order and the same total width; the 'ffi' ligature with a bundled OFL font changes the glyph count and keeps the advance sum consistent
- fallback.rs: a code point missing from the primary font resolves through SystemFallbackFontCache/FontCascadeFonts to a fallback Font (test skips with a message if the system has no fallback font, never passes vacuously)
- custom_font.rs: FontCustomPlatformData::create from bytes (TTF, and WOFF through convertWOFFToSfntIfNecessary) gives a FontPlatformData whose metrics match the system-loaded copy
- truncate.rs: StringTruncator::centerTruncate and rightTruncate fit within the width, at the expected ellipsis position
- cache.rs: FontCache purges inactive Font data under the limit, the same description returns the same Font, and FontCascadeCache keys differ by font selector version
- isolation: scripts/check-isolation.sh textshape 'WebCore::(Render[A-Z]|Style::|Document|Node|Element|CSS[A-Z]|CachedFont|GraphicsContext|DisplayList|PathSkia|GraphicsContextSkia|ImageBufferSkia|SkiaPreparedGlyphRun)|Gr[A-Z]|skgpu|SkCanvas|SkSurface' margen-wtf margen-build margen-skia gfxtypes <support-crate> (default features). A second run with --features paint allows GraphicsContext and DisplayList and still forbids raster backends

## Files outside the crate that change

- Cargo.toml (add crates/support/textshape to workspace members; later gfxtypes, margen-skia and the support crate)
- scripts/vendor-crates.sh (new textshape case with --skip-vendored crates/internal/margen-wtf; later --skip-vendored crates/internal/gfxtypes and the support crate; add textshape to `all`)
- scripts/native/textshape.sources and scripts/native/textshape.flags (new; the flags are derived from cssparse.flags plus harfbuzz and fontconfig include dirs)
- docs/cut/G6-paint-sources.txt (add SystemFontDatabaseGLib.cpp, SystemSettings.*, LocaleToScriptMapping.*, TextFlags.*, TextSpacing.*, WritingMode.h, FontParsingPolicy.h, FontCascadePaint.cpp, GlyphOutline.h; reconcile with docs/cut/G7-textshape-backend-sources.txt)
- webkit/Source/WebCore/platform/graphics/{ComplexTextController.cpp, FontCascade.h, FontCascade.cpp, FontCascadeCache.cpp, FontDescription.h, FontPlatformData.cpp, Font.h, Font.cpp, FontPaletteValues.h, GlyphMetricsMap.h, FontCascadeDescription.cpp, FontCascadeFonts.{h,cpp}, TextShapingResultAndDisplayList.h}
- webkit/Source/WebCore/platform/graphics/skia/{FontCacheSkia.cpp, FontCascadeSkia.cpp, FontSkia.cpp}
- webkit/Source/WebCore/platform/text/TextSpacing.cpp
- new webkit/Source/WebCore/platform/graphics/{FontParsingPolicy.h, FontZoomOptions.h, GlyphOutline.h, FontCascadePaint.cpp}
- new webkit/Source/WebCore/rendering/line/LegacyTextLayout.{h,cpp} and edits to rendering/line/BreakingContext.h:377-381 (G5 I2 territory)
- webkit/Source/WebCore/style/StyleFontSizeFunctions.{h,cpp} (forwarder; G4)
- webkit/Source/WebCore/css/values/primitives/CSSPrimitiveNumericRange.h (RangeZoomOptions alias; G2/G4)
- webkit/Source/WebCore/loader/cache/CachedFont.cpp (call FontCustomPlatformData::createFromBytes; resload)
- webkit/Source/WebCore/rendering/TextPainter.cpp (canUseGlyphDisplayList caller)
- webkit/Source/WebCore/Sources.txt, platform/SourcesSkia.txt, Headers.cmake (new TUs and headers, applied by the lead)
- crates/cssparse (phase 3: drop FontFeatureValues.cpp and WebKitFontFamilyNames.cpp, depend on textshape with default-features=false)
- crates/domtree, crates/markdom, crates/svgdom (phase 3: depend on textshape, re-vendor with --skip-vendored crates/support/textshape)
- scripts/g6-gate.sh TEXT_SOURCE regex (line 27) if the class names move

## Risks

- Crate overlap with cssparse: cssparse compiles FontFeatureValues.cpp, generated WebKitFontFamilyNames.cpp, ThreadGlobalData/Timer/ThreadTimers/MainThreadSharedTimer, PAL ThreadGlobalData and the Color/FloatPoint/AffineTransform TUs. Any binary linking cssparse and textshape gets duplicate symbols unless ownership moves (to textshape, gfxtypes and a support crate) and cssparse is re-vendored with --skip-vendored. g7-partition.py forbids duplicate TUs.
- Crate overlap with domtree, markdom and svgdom: they vendor header copies of 16 textshape headers (FontCascade.h, Font.h, FontPlatformData.h, ...) and need FontCascade bodies to link (G3-design.md:1212). The team fixing their link may stub or vendor FontCascade. That must not become a second copy of textshape's TUs. Agree that they will depend on textshape.
- Overlap with pixpaint and paintlist (G6 P7/S9): Font::buildTextBlob, FontCascade::drawGlyphs, SkiaPreparedGlyphRun and the drawText template. Overlap with paintcompose/rendertree (G5 S7): GlyphDisplayListCache and TextShapingResultAndDisplayList. The draw/record half of FontCascade must have exactly one owner, either the textshape `paint` feature or paintcompose, not both.
- G4 owns style/fonts (CSSFontSelector, CSSFontFace, FontFace) and the G6 collision table says G4 must not edit Font.h's base list. Concurrent edits to Font.h, FontCascade.h or FontDescription.h by G4, G5 or G6 P7 will conflict. Edits in rendering/line (G5 I2), style/StyleFontSizeFunctions (G4) and loader/cache/CachedFont (resload) need their owners' agreement.
- Skia font subsystem size: G6 D3 found the font subsystem reaches Skia's glyph rasterizer (434 seams inside Skia), so textshape's binary includes a substantial Skia core. Making textshape Skia-free (raw FreeType plus HarfBuzz) is a port, out of scope for this crate. The smallest-size goal is met by the `values`/`backend`/`paint` feature split and a font-only Skia source filter in margen-skia.
- Vendoring needs the configured engine build dir (extract-native.py runs -MM with engine flags; WebKitFontFamilyNames.{h,cpp} is generated). If the old build container is gone, phase 1 crate creation is blocked unless extract-native gains a crate-roots mode (margen-wtf config/ plus cssparse generated/). That mode does not exist today.
- Shaping tests depend on fontconfig and system fonts. Use the bundled Ahem.ttf (tests/samples/resources/Ahem.ttf) with a private FONTCONFIG_FILE. Fallback tests must skip loudly when no fallback font exists, never pass vacuously.
- The manifest is incomplete and inconsistent: G6-paint-sources.txt misses SystemFontDatabaseGLib.cpp, SystemSettings, LocaleToScriptMapping, TextFlags and TextSpacing, and differs from G7-textshape-backend-sources.txt by 6 entries. The gates (g6-gate.sh TEXT_SOURCE, g7-gate) may misclassify until both are reconciled.
- SystemSettings is shared with the Adwaita theme (ScrollbarThemeAdwaita, ThemeAdwaita, RenderThemeAdwaita). Putting it in textshape makes the theme code depend on textshape, which is downward and legal, but G4 P7 and pixpaint must accept it.

## Size

About 40 hours; about 46 C++ files.
