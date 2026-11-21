# KI-5: 288 tests that passed with Ahem as the default font and fail with real fonts

Investigated 2026-11-20/21 on desk (fonts: Liberation, DejaVu, Noto, Nimbus; `serif` resolves to Noto Serif, `sans-serif` to Noto Sans, `monospace` to DejaVu Sans Mono). Engine: WebKitGTK 2.54.3 fork, Skia, GTK4 build.

## Result in one paragraph

The 288 do not share one cause. The historical measurement groups below count each test once (288 in total); section 7 resolves the final residue and corrects the classification of eight table tests:

| Cause | Tests | Class | State |
|---|---|---|---|
| Harness did not install the fonts the tests name (CSSTest family, White Space, Ahem!, SmallCaps) | 21 | (a) harness defect | FIXED, pass by default now, added to the golden |
| Skia places glyphs at fractional x (forced subpixel positioning); test and reference put the same text a fraction of a pixel apart, so the antialiasing differs | 42 | (a) tool setting | FIXED as opt-in `MARGEN_PIXEL_ALIGNED_TEXT=1` (costs 1 golden test, so not the default) |
| Tests assume a Times/Arial-like default font; Noto Serif/Sans have larger ascent and descent, so ink leaves 1.2-line-height boxes or lines land on other pixel rows | 146 (historical partition; 8 are resource-settlement failures, section 7) | 138 (b) machine dependent; 8 (a) resource settlement | generic fonts unchanged; section 7 separates the loading defect |
| Kerning across node boundaries differs between test and reference (Ahem has no kerning) | 17 | (b) genuine | verified by switching kerning off in both pages |
| WebKit 2.54.3 behavior that Ahem hid (all digits, quotes and letters were identical squares) | 50 | (b) genuine, upstream code | rendered and viewed, listed in section 2 |
| Additional compositing/theme/raster differences (8) and inherited feature gaps (4) | 12 | (b) inherited WebKit behavior | root-caused in section 7 |

## 1. How the 288 were measured

`scripts/run-reftests.sh --tier full --tests tests/golden/superseded/left-golden-when-fonts-became-real.txt`, full tier for the ratchet. Baseline before any change: 0 of 288 pass. Pass counts of the whole 18,120-test tier and the golden (14,747 before this work):

| Configuration | Full tier pass | Golden lost | Of the 288 |
|---|---|---|---|
| Original harness | 14,919 | 1 (flaky, see below) | 0 |
| **Delivered default**: plus CSSTest and ahem-extra fonts | 14,954 | 1 (same flaky test) | 21 |
| Delivered default plus `MARGEN_PIXEL_ALIGNED_TEXT=1` | 15,024 | 1 (`floats-143`) | 63 |
| Generics pinned to Nimbus (Times/Helvetica/Courier) | 14,806 | 289 | 165 |
| Generics pinned to Liberation | 14,886 | 243 | 181 |
| Liberation pinned plus pixel-aligned text | 15,085 | 97 | 201 |

Pinning generics is the one setting that recovers most of the 288, and it is not applied: it lowers the total, and it makes the ratchet fail for 243 tests that pass today. That needs your decision (rebase the golden, or keep Noto). The mechanism, with evidence, is in section 4.

## 2. Groups: cause, class, evidence

| Group (n in the 288) | Cause | Class | Evidence / fix |
|---|---|---|---|
| css/CSS2/tables (52) | `font: 1.25em/1.2 serif` boxes: Noto Serif content area is 1.36 em, descenders spill out of the 24 px black box that the reference draws without text | (b) | `fixed-table-layout-003a01.xht`: 7 differing pixels, one row at y=102 under the box. Same test and reference render identically (0 pixels) once `serif` is Liberation Serif. All 52 pass with Liberation or Nimbus pinned. |
| css/CSS2/text (32), css1 (7), borders (4), normal-flow (4), positioning (4), CSS2/fonts (12), floats-clear (1), visufx (1), backgrounds (1); css-align (2), css-sizing (2), css-backgrounds (3), css-pseudo (3), css-ui, css-grid, css-multicol, css-lists, CSS2/linebox, CSS2/visudet (1 each) | same | (b) | all pass with a Times-like `serif`, none with Noto Serif (and none by default) |
| css/css-fonts `font-family-name-*` (18), `font-weight-bolder/lighter-001` (2), CSS2/fonts `font-family-rule-002a` (1) | CSSTest fonts and `AHEM_White Space` not installed ("Test fonts must be installed for this test: FAIL") | (a) | FIXED in the harness: 21 tests pass (css-fonts: 20 of 22, CSS2/fonts: 1 of 13). |
| css-fonts `generic-family-lang-attr-cascade`, `quoted-generic-ignored` | `ui-serif`, `ui-monospace`, `ui-rounded` (Cocoa-only) are not resolved on Linux and fall through to `ahem`; a quoted `"cursive"` is turned into the generic by fontconfig (`fc-match cursive` is Z003) and the test says it assumes no such font | (b) | rendered both and viewed: test shows Ahem blocks and an italic Z003 line where the reference shows the default font |
| css-counter-styles roman and greek (8), css-pseudo marker-content (8), css-lists decimal/string (3), hyphens (4), baselines (css-contain, flexbox, inline-block-baseline, visudet, box-display 4), floats (2), first-letter, text-overflow, sticky pixel rounding, mask, filter, text-align-last (total 42) | same glyphs, antialiasing differs at fractional x | (a) tool | pass with pixel-aligned text. Example: `quotes-applies-to-001` shows the word PASS with different edge pixels. List in section 5. |
| CSS2/generated-content quotes-applies-to (12), multiple-content-values, run-in/quotes-applies-to-011, unicode-bidi-003/004/applies-to-009, inline-formatting-context-023 (17) | "PASS" is built from separate generated quote strings (P, A, S, S), the reference is one run, so kerning of the P-A pair differs | (b) | `quotes-applies-to-001`: 228 differing pixels; with `html{font-kerning:none}` in both pages: 0. Same result for all 17 (mirrored root, `build/ki5/kroot.py`). `floats-143` carries the author's comment "Disable kerning because kerning may differ for different node tree". |
| css-lists (29), css-pseudo `marker-content-017`, css-contain `counter-scoping-004` | wrong counter numbers: `ol reversed` start and `counter-increment: list-item` on non-items, counter scoping | (b) | digits differ: `li-value-reversed-004` shows 2 where the reference shows 3; `-010` shows 3,2,0 for 4,2,1; `counter-reset-reversed-list-item` shows 1 for 7; `counter-scoping-004` shows [0] where [1] is expected. RenderCounter, RenderListItem, RenderListMarker, RenderQuote, RenderMultiColumn* and RenderGrid* have no diff against the pristine import; the rest of rendering/, style/ and layout/ differ only by deletions of removed features (MathML, frames, video, marquee, dialog) and 47 added lines. Ahem made every digit the same square. |
| css-content quotes-021/033/034/match-parent (4) | `quotes: auto` and lang-dependent marks differ (test shows „ ‘ for a French reference showing « ») | (b) | rendered and viewed; RenderQuote unchanged from upstream |
| css-multicol `multicol-breaking-*` (4) | column fill order of text blocks differs (test fills A,P,F,U,K,Z; reference A,F,K,P,U,Z) | (b) | rendered and viewed; multicol code unchanged |
| css-grid grid-lanes (5) | item numbers land in other lanes (3 1 2 vs 2 1 3), experimental feature | (b) | rendered and viewed; grid code unchanged |
| css-pseudo marker-text-transform-uppercase; css-text `tab-stop-threshold-007`, `writing-system-text-transform-001`; css-writing-modes `text-combine-upright-gen-con-001` | text-transform on `::marker` ignored (i. where I. expected), language-specific case mapping, tab-size width, combine-upright in generated content | (b) | rendered and viewed (marker shows lowercase roman numerals; the bar is 19 px where the reference has 40 px; the dot on the i differs) |
| CSS2/linebox vertical-align-sub/super-001, generated-content/content-177, css-backgrounds clip-text (2), html/rendering (2), svg (2), css-pseudo marker-text-decoration-skip-ink, CSS2/selectors first-line-inherit-002/003 | compositing, theme colors, marker/first-line/SVG support, and transformed stroke rounding | (b) inherited; root-caused | section 7 |
| css-writing-modes orthogonal-cell-rowspan (2), table-cell-001, -align-006, -valign-001..004 (8) | cold-font layout retains fallback sizing; historical count in the 146 above | (a) resource settlement | section 7 |

## 3. Historical measurement partition of the 288

- 21 pass by default after the font fix (stable in three runs, none blank-versus-blank, added to the golden through `scripts/ratchet.py grow`).
- 42 more pass with `MARGEN_PIXEL_ALIGNED_TEXT=1` (63 in total).
- 146 more pass only with a Times-like default font: 133 with Liberation alone, 11 only with Liberation plus pixel-aligned text, 2 only with Nimbus.
- 79 fail under every configuration measured. Of those, 17 pass once kerning is off in test and reference. The remaining 62: 50 are engine behavior visible in the rendering (section 2), 12 are now root-caused (section 7: the ten originally listed tests plus the two `first-line-inherit` tests).

## 4. Why the default fonts are not pinned

Setting `serif`, `sans-serif` and `monospace` to Liberation (a `<match target="pattern">` prepending `Liberation Serif` and so on with `binding="same"`) recovers 181 of the 288, but loses 243 golden tests (126 css-writing-modes, 62 css-text, others). Cause, measured with `margen_snapshot` on `<p><img height=36></p><div>`: with Noto Serif the paragraph is 41 px tall and the next block sits at y=41; with Liberation Serif the line box is 39.5 px (line spacing 18, rounded ascent plus descent 17, half-leading 0.5), so everything below lands on y=39.5. Tests whose reference paints the same box through another path (background image against inline image, as in the `text-indent-vrl-*` tests that start with `<p><img width=246 height=36>`) then snap differently and differ by one pixel row. `FontSkia.cpp` and the layout code are unchanged from upstream, so a stock WebKitGTK shows the same behavior. Both choices pass some tests and fail others by luck of the font metrics. Use `binding="same"`: with `strong`, WebCore accepts the substitute for any unknown family (FontCacheFreeType.cpp) and breaks CSS fallback ("CSSTest Unknown, CSSTest Fallback").

If you choose to adopt a pin, this is the file (it was removed from the tree because it is not used):

```xml
<match target="pattern"><test qual="any" name="family"><string>serif</string></test>
  <edit name="family" mode="prepend" binding="same"><string>Liberation Serif</string></edit></match>
<match target="pattern"><test qual="any" name="family"><string>sans-serif</string></test>
  <edit name="family" mode="prepend" binding="same"><string>Liberation Sans</string></edit></match>
<match target="pattern"><test qual="any" name="family"><string>monospace</string></test>
  <edit name="family" mode="prepend" binding="same"><string>Liberation Mono</string></edit></match>
```

placed after the `/etc/fonts/fonts.conf` include in the three generated configs, followed by `scripts/ratchet.py` and a golden rebase with evidence, as for `dropped-m4.txt`.

## 5. Pixel-aligned text (opt-in)

`webkit/Source/Margen/RenderPage.cpp`: with `MARGEN_PIXEL_ALIGNED_TEXT=1` the tools call `FontRenderOptions::setFollowSystemSettings(true)` and `setHinting(Full)`. In `FontPlatformDataSkia.cpp` full hinting switches subpixel positioning off, so glyph origins and advances are whole pixels. Tried and rejected: `disableHintingForTesting()` (what WebKitTestRunner calls; 63 of the 288 too, but it costs 12 golden tests, because unhinted Ahem blocks miss the pixel grid), no hinting with subpixel positioning (recovers nothing), slight hinting (recovers nothing). Default (off) behavior is unchanged.

Full tier with the switch: 71 tests gained (42 in the KI-5 set), one lost: `css/CSS2/floats-clear/floats-143.xht`, a single pixel off by 2/255 at (48,104) in the white text on green. Layout is identical; test and reference differ only in how the glyph edge is rasterized. Run it with `MARGEN_PIXEL_ALIGNED_TEXT=1 scripts/run-reftests.sh --tier full ...`.

The 42 (all pass with the switch, fail without): CSS2/box-display/display-008, -009, -012, -013; CSS2/floats-clear/float-applies-to-008, floats-147; CSS2/lists/list-style-position-024; CSS2/selectors/first-letter-selector-000; CSS2/visudet/inline-block-baseline-001, -002; css-contain/contain-layout-baseline-006; css-counter-styles lower-greek 028, lower-roman 020, 020b, 021, upper-roman 023, 024, 024a, 025; css-flexbox/flexbox-baseline-align-self-baseline-horiz-001; css-lists/content-property/marker-text-matches-lower-greek, list-style-type-decimal-line-height, list-style-type-string-002, -007; css-masking/mask-image/backdrop-filter-good-and-bad-mask-image; css-overflow/text-overflow-ellipsis-indent-001; css-position/sticky/position-sticky-table-pixel-rounding; css-pseudo/first-line-and-marker, first-line-with-inline-block-before, marker-content-001, -001b, -001c, -002, -005, -015, -016; css-text/hyphens hyphens-out-of-flow-001, -002, hyphens-span-001, -002; css-text/text-align/text-align-last-justify; filter-effects/root-element-with-opacity-filter-001.

## 6. Tests that pass now (default, no switch)

Added to `tests/golden/reftest-pass.txt` with `scripts/ratchet.py grow` (14,747 to 14,768, nothing removed): CSS2/fonts/font-family-rule-002a; css-fonts/font-family-name-000 to -015, -021, -024 (all that exist among 000-015, 021, 024); css-fonts/font-weight-bolder-001, font-weight-lighter-001.

## 7. Root causes of the final 20 (2026-11-21)

These are **8 resource-settlement failures and 12 inherited rendering differences**, not 20 unexplained antialiasing failures. The 12 include `CSS2/selectors/first-line-inherit-002/003`, which were counted in sections 2–3 but accidentally omitted from the old list here. “Inherited” below means the responsible code was compared with `webkitgtk-2.54.3-pristine`; it does not imply standards compliance or a run of an unmodified WebKitGTK executable.

### 7.1. Eight orthogonal table tests: stale layout after the web font arrives

The affected tests are `orthogonal-cell-rowspan-001/002`, `table-cell-001`, `table-cell-align-006`, and `table-cell-valign-001..004`. Correction to the earlier hypothesis: only `table-cell-001` actually uses NBSP. The others use Ahem Xs and ordinary spaces. They share the cold-web-font table-layout problem, not a special NBSP glyph defect.

**Cause and classification:** Margen's resource-settlement/order defect. Initial layout measures fallback text while Ahem loads. After loading, text is correctly reshaped in Ahem, but the orthogonal cell retains its old row-imposed logical-width override. In the minimal `w1` snapshot the row/cell is **20.81 px** high while the vertical `RenderText` already has an **80 px** inline extent. This rules out a final missing/wrong glyph advance.

The relevant upstream path is `RenderTableSection::layoutRows`, which calls `setOverridingBorderBoxLogicalWidth(rowHeight)` for orthogonal cells; `RenderTableCell::logicalHeightForRowSizing` later calls `computeLogicalWidth`, whose `RenderBox` implementation returns that override before measuring the content. Incremental relayout can therefore retain the first measurement. The font-settlement implementation in `Margen/Engine.cpp` is handled by the concurrent font-loading work: rebuild renderers after web-font/resource settlement so table sizing starts with loaded-font metrics. No NBSP substitution, font-metric, or table-algorithm patch is warranted here.

**Discriminating probes, before that settlement fix:**

- Three byte-identical copies of `w1`, rendered successively through the real WPT root in one `margen_reftest` process, produce painted heights **21, 80, 80**. First versus second differs in **5,900 pixels**; second versus third differs in **0**. WPT's `fonts/Ahem.ttf.headers` supplies `Cache-Control: max-age=3600`, so later pages have the font synchronously. The older mirrored `build/ki5/root/fonts` lacks that header and cannot reproduce this warm-cache control.
- Without any web font, four 20 px Noto Serif NBSPs produce the same **20.81 px** table height; four U+2003 em spaces produce **80 px**. Thus the U+2003 workaround made the initial fallback measurement accidentally correct.
- All eight original tests fail when rendered in separate cold processes. In the initial 20-test batch, seven pass and the first Ahem test (`table-cell-valign-004`) fails. Preloading Ahem with a separate page makes **all eight pass exactly**, even with the pre-fix executable. This explains section 9's seven passes without attributing them to an unrelated engine improvement.
- The prior Liberation/pixel-alignment experiment is consequently not evidence for a web-font NBSP metric rule: that aggregate result mixed font-dependent text rasterization with cache-order-dependent resource settlement.

**Glyph/width audit:** the system Ahem selected by the reftest fontconfig and WPT's web-font file are byte-identical (SHA-256 `b719ecb31c5b21fc573c03f6421c74ac63c271a5a3ff841e34f9705fb94b8448`). Both Unicode cmap subtables map U+0020 to glyph 3, U+00A0 to glyph 153, and U+2003 to glyph 247; all have hmtx advance 1000 at 1000 units/em. There are no vhea/vmtx/GSUB tables.

`GlyphPageSkia::fill` uses `SkiaHarfBuzzFont::glyph`. The latter normalizes `FontCascade::treatAsSpace` characters, including NBSP, to U+0020 for both local and custom fonts; it therefore selects glyph 3, with a 20 px advance at 20 px. This is unrelated to the Windows-only NBSP rewrite in `Font.cpp`. Mixed vertical non-CJK text takes `FontCascadeFonts::glyphDataForNonCJKCharacterWithGlyphOrientation` and the horizontal orientation clone; for upright vertical metrics, `Font::widthForGlyph` uses `OpenTypeVerticalData::advanceHeight`, which falls back to font height when vmtx is absent. None has a custom-font-only NBSP branch.

`InlineItemsBuilder` treats ordinary space/tab/newline as collapsible whitespace; NBSP remains non-whitespace. `TextUtil::width` collapses whitespace items to `singleSpaceWidth`, but measures the whole NBSP run through `FontCascade::width`. `WidthIterator::characterCanUseSimplifiedTextMeasuring` explicitly rejects NBSP, and `applyCSSVisibilityRules` preserves its advance. Its `treatAsSpace` classification for glyph lookup/word spacing does **not** collapse four NBSPs to one. The fixed-pitch fast-measurement shortcut is disabled on non-Cocoa ports by `FontCascadeFonts::determineCanTakeFixedPitchFastContentMeasuring`. These font and inline-measuring implementations match pristine upstream.

### 7.2. Twelve precisely identified rendering differences

All probes use 800×600, the reftest fontconfig, and unchanged default hinting/subpixel settings. Numbers are differing pixels / maximum channel difference (0–255). Probe edits are diagnostic copies, not edits to WPT or loosened fuzzy tolerances.

| Tests | Difference and root cause | Evidence / disposition |
|---|---|---|
| `CSS2/linebox/vertical-align-sub-001`, `vertical-align-super-001` | **2,331 / 64 each.** The test paints red text and then identical green text; the reference paints green once. At edge coverage a, the underpaint survives by a(1−a), at most 1/4 (64/255). This is normal source-over compositing, not misplaced sub/superscripts. | Making only the covered red text transparent gives **0 pixels** in both. Upstream painting behavior; no engine fix. |
| `CSS2/generated-content/content-177` | **4,332 / 64.** Same red-under-green coverage accumulation, with generated content forming the red run. | Make the red color transparent: **0 pixels**. Upstream compositing; no engine fix. |
| `css-backgrounds/background-clip/clip-text-constrain-geometry` | **1,660 / 64.** A red text-shaped background mask is painted underneath green foreground glyphs; the reference has only green glyphs. Partial coverage is composited twice. | Remove only the red background: **0 pixels**. `BackgroundPainter::paintFillLayer` creates a text mask; `setupMaskingBackgroundClip` uses SourceIn and transparency layers. This code is upstream. |
| `css-backgrounds/background-clip/clip-text-blend-mode` | **415 / 64.** Red/yellow background layers are individually text-masked before difference blending; partially covered edges do not equal one opaque lime glyph masked once. | Replace the layers with one lime gradient, transparent background color, normal blending: **0 pixels**. Same upstream per-layer masking/compositing path; no global antialiasing/color-space change. |
| `CSS2/selectors/first-line-inherit-002/003` | **1,362 / 255 each.** Red background across the inline spans, not an antialiasing fringe. Explicit `background: inherit`/`background-color: inherit` is resolved against the parent's red first-line style. | `Style::TreeResolver::resolveAncestorFirstLinePseudoElement` re-resolves inline elements with `makeResolutionContextForInheritedFirstLine`, which uses `parentFirstLineStyle`. Both are byte-identical upstream. Changing the first-line background to green gives **0 pixels**. Inherited first-line behavior/parity gap; no Margen fix. |
| `html/rendering/.../font-element-text-decoration-color/001-x.xhtml` | **12 / 63.** Skip-ink gap edges in an underline are painted twice under HTML `font`, once under the reference's `span`. `TextBoxPainter::isAlwaysDecoratingBoxForBackground` explicitly makes `font` and `a` decorating boxes, and ancestor decorations also paint. | The edge values prove double source-over: reference gray 204 becomes 163 (204²/255), 201 becomes 158, 23 becomes 2. Replacing `font` with `span` **while preserving its fuchsia color**, or setting `text-decoration-skip-ink:none` on both pages, gives **0 pixels**. Relevant painter code is upstream (Margen only removes an unrelated paint-notification call). |
| `html/rendering/widgets/button-layout/propagate-text-decoration` | **49 / 49**, on underline row y=76. The test propagates the outer `u`'s opaque black decoration; the reference creates `u` inside the button and inherits Adwaita ButtonText, RGBA(0,0,0,204), i.e. 80% alpha. Over the button fill this paints gray 49 instead of black 0. | `Adwaita.h::buttonTextColorLight`, `RenderThemeAdwaita::systemColor`, and decoration-origin color selection are upstream. Set button/input color to black in both: **0 pixels**. The author's fuzzy maxDifference=40 is insufficient for this theme (pixel limit 50 already covers the 49). No tolerance or theme change. |
| `svg/painting/reftests/non-scaling-stroke-006` | **70 / 1**, only x=486, y=24..93, the fourth wide SVG's left stroke edge. Its 500-unit viewBox gives scale 0.3×0.2; transforming the non-scaling stroke path and cancelling the CTM introduces floating-point edge coverage rounding. The reference strokes an untransformed rectangle. | Change only the 500×500 viewBoxes to 100×100 (percentage geometry unchanged): **0 pixels**. `RenderSVGShape::nonScalingStrokePath`/`setupNonScalingStrokeContext` transform the path and concatenate the inverse; `RenderSVGRect` uses the path route for non-scaling strokes. These and Skia painting are upstream. No text/hinting issue. |
| `svg/styling/text-overflow-presentation-attribute-foreignobject` | **109 / 255.** The test clips a word without an ellipsis; the reference ellipsizes it. `SVGElement::cssPropertyIdForSVGAttributeName` has no `text-overflow` case, so the attribute is ignored. | Replace the attribute with `style="text-overflow:ellipsis"`: **0 pixels**. Upstream presentation-attribute support gap; the switch is unchanged by Margen's event-listener removals. |
| `css-pseudo/marker-text-decoration-skip-ink` | **130 / 255.** Missing underlines under markers, not merely different skip-ink antialiasing. Normal/string markers use `RenderListMarker::paint`'s direct `drawText`, without decoration painting. For generated content, `RenderListItem::computeMarkerStyle` explicitly resets decoration-in-effect to the marker's own decoration: the list's underline does not propagate. The reference uses ordinary underlined list-item text. | Both paths are byte-identical upstream. Remove underlines in both pages: **0 pixels**. Merely setting skip-ink to none does not fix it. Inherited marker-decoration behavior/parity gap; no Margen fix. |

The twelve need no Margen paint-setting change. Four are clear missing/incorrect feature behaviors (the two first-line tests, SVG presentation attribute, and marker decoration); the other eight are fully explained compositing/theme/raster differences. Ahem-as-default had hidden them by removing curved edges, descenders, or distinguishable glyph shapes.

### 7.3. Verification

Investigation artifacts and diagnostic copies: `build/ki5-close/`; `upstream-audit.txt` records 30 successful whole-file/function identity checks against pristine WebKit. Initial repeated run: `full-ki5initial-{1,2,3}`, **7 PASS / 13 FAIL**, **0 unstable**, no blank passes. Separate-process renders expose all eight cold-font failures. Final verification (2026-11-21, after the settlement fix: render tree rebuilt once loads settle, pending loads tracked across all documents): all eight orthogonal table tests pass alone, in batches and in reverse order (`full-wfa`, `full-wfr`, separate processes); the full tier run three times at 8 workers (`full-pend3-{1,2,3}`) differs in 0 tests. Classification of 7.1 is therefore a Margen settlement defect, FIXED; the twelve of 7.2 remain upstream behaviour.

## 8. Flaky tests found

`svg/text/reftests/text-font-face-load-image.html` fails 1 run in 8 in isolation, also with the original harness (a web-font load race); `svg/embedded/image-embedding-nested-data-url-png.html` failed once in a full run and passed in every other. They are unrelated to this work, but they made `ratchet.py check` fail intermittently. FIXED (2026-11-21): both load resources from inside an SVG image document, whose loads were not part of the main document's pending count; the settle step now waits on every load the Margen loader strategy has started (12 concurrent renders of each give one hash).

## Changes in the working tree (nothing committed)

- `scripts/run-reftests.py`, `scripts/run-features.sh`, `scripts/check-viewer.sh`: install `fonts/CSSTest/` and `fonts/ahem-extra/` (except the five files named serif, sans-serif, monospace, cursive, fantasy).
- `webkit/Source/Margen/RenderPage.cpp`: opt-in `MARGEN_PIXEL_ALIGNED_TEXT`.
- `tests/golden/reftest-pass.txt`: plus the 21 tests of section 6, via the ratchet.
- Tried and reverted: skipping `CursiveFontFamily`/`FantasyFontFamily` WebKit defaults (no effect on any test); `WebKitDefaults.cpp` and `webkit-defaults-skip.txt` are back to HEAD.
- Scratch material for every probe above (renders, `variants.sh`, `kroot.py`, `struct.py`) is in the untracked `build/ki5/`.

Quick tier with `JOBS=1 scripts/check-quick.sh`: build 11 s, 481 of 585 pass, ratchet GREEN (473 golden in the sample, 0 lost, 8 new), features all pass.

## 9. Re-verification 2026-11-21 (end of session)

Re-run of the 288 with the working tree as it stands (it includes other agents uncommitted KI-3/KI-7 edits): 32 pass (the 21 of section 6 plus 11 more: list-style-type-string-007, marker-letter-spacing, marker-tab-size, marker-word-spacing and 7 css-writing-modes table-cell tests). The 11 were not passing in the earlier runs, so they most likely came from the concurrent KI-3 work and not from KI-5; they are not added to the golden here (needs a repeat run to show stability, then scripts/ratchet.py grow). check-quick: 483 of the quick sample pass, golden 474, lost 0, GREEN. run-features: 29 of 29 pass, GREEN.
