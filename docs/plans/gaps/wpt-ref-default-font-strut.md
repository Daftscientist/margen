# Inline content sits one pixel low with the default serif font

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-default-font-strut`. Rank 16 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 38 (38 WPT reftests); the list is [tests/wpt-ref-default-font-strut.txt](tests/wpt-ref-default-font-strut.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the font metrics measured, the fix verified in the engine job; see Result) |

### Cause

In the 35 tests the blocks use the browser default font; on the CI machine its ascent is 17px where the tests were made with 16px or less, so every inline-block and image in the line lands one pixel lower than its reference (a 1px shift of a 32px square: 64 or 128 pixels differ).

### Brief

1. Wait for the fonts-determinism package (bundled fonts); re-run the 35 tests. Tests that still fail after it are layout bugs and get their own triage line.
2. If the shift stays, compare the line-box strut with WebKit's: the strut uses the rounded ascent and descent of the primary font, and a rounding difference of one pixel is possible with the metrics from the bundled font.

Note: 35 tests: white-space-applies-to-001..015 (13), white-space-processing (18) and the four replaced-height-002 tests. Cause: the width of the diff and the 1px shift were measured; the font ascent value is the probable reason, not proved. The effort is for the check, not for a fix of the font choice.

Added 2026-12-22 (from group 77, [wpt-ref-inherited-em-lengths](wpt-ref-inherited-em-lengths.md)): margin-em-inherit-001, margin-percentage-inherit-001 and padding-em-inherit-001 of `css/CSS2/margin-padding-clear/`. They fail by the same font, in the other direction of the line box: the box's height contains an inline image in a block with a 16 to 40px font, and the green box ends one or two pixel rows too low (the descent of the strut is that of Noto Serif, the CI machine's `serif`, not of a Times-like font). The pixel rows and the check that the inherited lengths themselves are right are in that brief's Result. They are re-run with the other 35 after fonts-determinism.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-font-strut`). The cause above is right, and it is the font, not the strut code: `RenderBlockFlow` and the line layout are unchanged.

**The metrics.** The default font and `serif` were Noto Serif, the bundled one and the CI machine's (`fc-match serif`). At 16px its rounded ascent is 17px and its descent 5px, with no line gap. The tests are made with the metrics of Times: an ascent of 14px, a descent of 3px and a line gap of 1px at 16px, so a line of default text is 18px (`lroundf` of each, as `FontOnBackend.cpp` and Chrome add them). With 17px of ascent, a 15px image (`inline-replaced-height-002`) sits 2px below the top of its line where the reference has it at the top, and a 16px inline-block in the white-space tests sits 1px low. At 40px the Times line under a 100px image is 100 + 9 (descent) + 1 (half of the 2px line gap) = 110px, as `margin-em-inherit-001` expects; Noto Serif gives 100 + 12 = 112px.

**The fix.** The default serif is now Liberation Serif 2.1.5, a free face with the metrics of Times that Linux browsers use in its place ([margen-fonts](../../../crates/support/margen-fonts/README.md#the-default-font)). It replaces the Noto Serif subset in the bundle, unchanged, and comes last in the fallback order. `SkiaFontSet::match` answers `serif` with it in the Cargo build; in the whole-engine build the font cache asks fontconfig for Liberation Serif first and keeps fontconfig's `serif` when a machine does not have it (`defaultSerifFamily` in `SkiaFontBackend.h`). A textshape test pins the metrics at 16, 28 and 40px.

**The 38 tests** all pass in the engine job.

**What else changed in the engine job** (main at `2dc0f68c` against this branch, same build tree): web-platform-tests 17,511 to 17,548 of 19,302 (67 pass that failed, 30 fail that passed); LayoutTests (non-blank passes) 1,136 to 1,175 of 1,385 (56 pass that failed, 17 leave the list). The gains are default-font tests of the same kind (floats, line heights, list markers, `::first-line`, baselines in flexbox and grid lanes, multicol, generated quotes). Each loss was read (the test files, and the rendered pixel difference of every WPT one) and depends on the font in one of these ways; none comes from a layout change:

| Tests | Cause, checked how |
|---|---|
| WPT `CSS2/linebox/inline-formatting-context-002` to `-007`, `CSS2/box-display/block-in-inline-001`, `-002`, `box-generation-001`, `-002`, `CSS2/margin-padding-clear/margin-collapse-037`, `css-pseudo/first-letter-001` (12) | The line gap. Each differs by one pixel row: the test paints an inline background, which covers the content area (ascent and descent, 17px), where the reference paints a block or float as tall as the line (18px). They pass only with a font whose line gap is zero, and then the three inherit tests above fail. `inline-formatting-context-002`: the black column at x=50 is 17 rows in the test and 18 in the reference. |
| WPT `css-content/quotes-005`, `-006`, `-007`, `-012`, `-014`, `-017` to `-020`, `-023`, `-025`, `-027` (12), `css-lists/content-property/marker-text-matches-upper-latin`, `css-pseudo/first-line-with-inline-block` | Kerning across element boundaries. Liberation Serif kerns pairs such as a closing quote and a space; the test makes the quote in generated content and the reference in the same text, and WebKit does not shape across the boundary. With `font-kerning: none` in both pages, `quotes-005`, `-018`, `-023`, `marker-text-matches-upper-latin` and `first-line-with-inline-block` render identically. |
| WPT `CSS2/box-display/display-007`, `css-pseudo/marker-content-012`, `css-grid/grid-items/grid-items-painting-order-dom-001`, `css-grid/grid-model/grid-floats-no-intrude-002`; LayoutTests `fast/css-grid-layout/grid-painting-respect-dom-order`, `fast/flexbox/legacy-line-clamp-on-display-block`, `fast/inline/unexpected-line-wrap-with-calc`, `fast/text/font-face-fall-off-end`, `fast/lists/overlapping-nested-list-markers` | Edge pixels of glyphs and list markers (3 to 96 pixels, read from the pixel difference): text or a marker that the test and the reference place at different fractional x, or a descender of Times below the rounded descent that another box paints over in one page and not the other (`grid-floats-no-intrude-002`: the descenders of "g" at row 44, viewed). |
| LayoutTests `fast/text/unknown-char-notdef`, `emoji-draws`, `mobileasset-font`; `fast/css/font-fallback-private-use-area-apple-logo-exception`, `fast/css/text-transform-full-size-kana`, `fast/inline/soft-wrap-between-characters-and-whitespace` | The missing-glyph box. These pages show characters that no font on the CI machine has, which WebKit draws with the primary font's glyph 0, and the `.notdef` glyph of Liberation Serif is empty, where the CI machine's Noto Serif draws a box. The three mismatch tests now equal their blank references; the other three still pass, blank against blank, so they leave the list of non-blank passes. |
| LayoutTests `fast/text/system-font-fallback`, `complex-small-caps-non-bmp-capitalize`, `combining-character-sequence-vertical`, `vertical-quotation-marks`, `vertical-displacement-simple-codepath`, `flag-codepoint` | Pages that compare the default font with another family, or whose cover box or line height was sized for the old metrics (read from the test files and the size of the difference): Noto Serif and Noto Sans have the same vertical metrics, Liberation Serif does not, so the lines of the test and of the reference differ in height. |

The 44 of these tests that now fail (30 WPT, 14 LayoutTests) are in the groups of their causes: the line gap in [group 97](wpt-ref-default-serif-line-gap.md), kerning in [group 98](wpt-ref-kerning-across-inline-boxes.md), the rest in [group 99](default-serif-glyph-pixels.md). The 38 tests of this group and 22 newly passing tests of 12 other groups left their lists. Two LayoutTests that failed before, `fast/text/emoji-synthesis` and `fast/text/international/synthesized-italic-vertical`, now pass as blank against blank for the missing-glyph reason above; they are not counted as gains.

`check-totals.py` was run on the engine results of main (`70b39c54`) and of this branch: main has 1,129 failing tests in no group and 153 listed tests that do not fail, from tests enrolled and fixed since the triage. This branch has 1,066 and 155; the only two that main does not have are those blank passes.

Measured again on top of the reversed counters change (`9a26c295`): web-platform-tests 17,567 to 17,604 of 19,302 and LayoutTests (non-blank passes) 1,135 to 1,174 of 1,385, the same gains and losses.

The baseline lines of the 30 WPT tests are changed by hand, with this table as the record ([STUBS.md](../../STUBS.md#default-serif-liberation-serif-2026-12-22)); the choice is in [DECISIONS.md](../../DECISIONS.md#2026-12-22-the-default-serif-is-liberation-serif-the-metrics-of-times).

### Done when

- every test of [tests/wpt-ref-default-font-strut.txt](tests/wpt-ref-default-font-strut.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- `tests/wpt/README.md`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
