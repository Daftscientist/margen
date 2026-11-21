# KI-5: 288 tests that passed with Ahem as the default font and fail with real fonts

Investigated 2026-11-20/21 on desk (fonts: Liberation, DejaVu, Noto, Nimbus; `serif` resolves to Noto Serif, `sans-serif` to Noto Sans, `monospace` to DejaVu Sans Mono). Engine: WebKitGTK 2.54.3 fork, Skia, GTK4 build.

## Result in one paragraph

The 288 do not share one cause. Five causes and a residue explain them (the tests are counted once each, 288 in total):

| Cause | Tests | Class | State |
|---|---|---|---|
| Harness did not install the fonts the tests name (CSSTest family, White Space, Ahem!, SmallCaps) | 21 | (a) harness defect | FIXED, pass by default now, added to the golden |
| Skia places glyphs at fractional x (forced subpixel positioning); test and reference put the same text a fraction of a pixel apart, so the antialiasing differs | 42 | (a) tool setting | FIXED as opt-in `MARGEN_PIXEL_ALIGNED_TEXT=1` (costs 1 golden test, so not the default) |
| Tests assume a Times/Arial-like default font; Noto Serif/Sans have larger ascent and descent, so ink leaves 1.2-line-height boxes or lines land on other pixel rows | 146 (8 of them writing-modes tests whose exact cause is unresolved, section 7) | (b) genuine, machine dependent | not changed; pinning the generics trades them for 243 other golden tests |
| Kerning across node boundaries differs between test and reference (Ahem has no kerning) | 17 | (b) genuine | verified by switching kerning off in both pages |
| WebKit 2.54.3 behavior that Ahem hid (all digits, quotes and letters were identical squares) | 50 | (b) genuine, upstream code | rendered and viewed, listed in section 2 |
| Raster-level or unexplained differences | 12 | not root-caused | section 7 |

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
| CSS2/linebox vertical-align-sub/super-001, generated-content/content-177, css-backgrounds clip-text (2), html/rendering (2), svg (2), css-pseudo marker-text-decoration-skip-ink, CSS2/selectors first-line-inherit-002/003 | raster-level differences that remain with pixel-aligned text, or an unexplained red `:first-line` background reaching `span {background: inherit}` | not root-caused | section 7 |
| css-writing-modes orthogonal-cell-rowspan (2), table-cell-001, -align-006, -valign-001..004 (8) | pass only with Liberation pinned plus pixel-aligned text; counted in the 146 above | unresolved | section 7 |

## 3. Exact partition of the 288

- 21 pass by default after the font fix (stable in three runs, none blank-versus-blank, added to the golden through `scripts/ratchet.py grow`).
- 42 more pass with `MARGEN_PIXEL_ALIGNED_TEXT=1` (63 in total).
- 146 more pass only with a Times-like default font: 133 with Liberation alone, 11 only with Liberation plus pixel-aligned text, 2 only with Nimbus.
- 79 fail under every configuration measured. Of those, 17 pass once kerning is off in test and reference. The remaining 62: 50 are engine behavior visible in the rendering (section 2), 12 are not root-caused (section 7: 10 raster-level or unexplained plus the 2 `first-line-inherit` tests).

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

## 7. Not resolved

- css-writing-modes `orthogonal-cell-rowspan-001/002`, `table-cell-001`, `table-cell-align-006`, `table-cell-valign-001..004` (8). They load Ahem through `@font-face` (`/fonts/ahem.css`) and put `&nbsp;` in a `vertical-rl` table cell. With the web font the row is 20 px high where 80 px is expected (4 NBSP of 20 px); with the system-installed Ahem, or with U+2003 instead of NBSP, it is 80 px (probes `w1`, `w2`, `w5` in `build/ki5/root`). Horizontal cells are fine. They passed before only because `AHEM_serif.TTF` made Ahem the default serif. They pass only with Liberation pinned plus pixel-aligned text. My first explanation (NBSP falls back to the default serif's advance) does not predict that last result, so the cause is not established. Needs a look at U+00A0 handling for `@font-face` fonts in vertical text.
- 12 raster-level or unclear: CSS2/linebox vertical-align-sub-001, -super-001 (green glyph fringe differs), CSS2/generated-content/content-177, css-backgrounds/background-clip/clip-text-blend-mode, clip-text-constrain-geometry, html/rendering font-element-text-decoration-color/001-x, button-layout/propagate-text-decoration, svg/painting/non-scaling-stroke-006 (no text at all, maxDiff 1), svg/styling/text-overflow-presentation-attribute-foreignobject, css-pseudo/marker-text-decoration-skip-ink. Each differs by antialiasing-level amounts that pixel alignment does not remove; no cause found.
- Which upstream WebKit tests fail the same way is not checked: the release tarball has no TestExpectations or test fonts, so "genuine" rests on the engine code being byte-identical to the pristine import and on the rendered evidence.

## 8. Flaky tests found

`svg/text/reftests/text-font-face-load-image.html` fails 1 run in 8 in isolation, also with the original harness (a web-font load race); `svg/embedded/image-embedding-nested-data-url-png.html` failed once in a full run and passed in every other. They are unrelated to this work, but they make `ratchet.py check` fail intermittently.

## Changes in the working tree (nothing committed)

- `scripts/run-reftests.py`, `scripts/run-features.sh`, `scripts/check-viewer.sh`: install `fonts/CSSTest/` and `fonts/ahem-extra/` (except the five files named serif, sans-serif, monospace, cursive, fantasy).
- `webkit/Source/Margen/RenderPage.cpp`: opt-in `MARGEN_PIXEL_ALIGNED_TEXT`.
- `tests/golden/reftest-pass.txt`: plus the 21 tests of section 6, via the ratchet.
- Tried and reverted: skipping `CursiveFontFamily`/`FantasyFontFamily` WebKit defaults (no effect on any test); `WebKitDefaults.cpp` and `webkit-defaults-skip.txt` are back to HEAD.
- Scratch material for every probe above (renders, `variants.sh`, `kroot.py`, `struct.py`) is in the untracked `build/ki5/`.

Quick tier with `JOBS=1 scripts/check-quick.sh`: build 11 s, 481 of 585 pass, ratchet GREEN (473 golden in the sample, 0 lost, 8 new), features all pass.

## 9. Re-verification 2026-11-21 (end of session)

Re-run of the 288 with the working tree as it stands (it includes other agents uncommitted KI-3/KI-7 edits): 32 pass (the 21 of section 6 plus 11 more: list-style-type-string-007, marker-letter-spacing, marker-tab-size, marker-word-spacing and 7 css-writing-modes table-cell tests). The 11 were not passing in the earlier runs, so they most likely came from the concurrent KI-3 work and not from KI-5; they are not added to the golden here (needs a repeat run to show stability, then scripts/ratchet.py grow). check-quick: 483 of the quick sample pass, golden 474, lost 0, GREEN. run-features: 29 of 29 pass, GREEN.
