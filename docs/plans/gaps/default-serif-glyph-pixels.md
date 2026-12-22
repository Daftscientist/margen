# Default serif: edge pixels of glyphs, the empty missing-glyph box and pages sized for Noto metrics

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-default-serif-glyph-pixels`. Opened by the package `gap-font-strut` (2026-12-22) with tests that passed with Noto Serif and fail since the default serif is Liberation Serif ([group 16](wpt-ref-default-font-strut.md#result)).

| | |
|---|---|
| Tests in this group | 18 (4 WPT reftests, 14 LayoutTests); the list is [tests/default-serif-glyph-pixels.txt](tests/default-serif-glyph-pixels.txt) |
| First goal (stage) | paint |
| Crates | `fontcore`, `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | checked (test files and the size and place of the pixel difference read in the engine job) |

### Cause

Three causes, all of the font and none of the layout code:

- **Edge pixels of glyphs and list markers** (9): WPT `css/CSS2/box-display/display-007`, `css/css-pseudo/marker-content-012`, `css/css-grid/grid-items/grid-items-painting-order-dom-001`, `css/css-grid/grid-model/grid-floats-no-intrude-002`; LayoutTests `fast/css-grid-layout/grid-painting-respect-dom-order`, `fast/flexbox/legacy-line-clamp-on-display-block`, `fast/inline/unexpected-line-wrap-with-calc`, `fast/text/font-face-fall-off-end`, `fast/lists/overlapping-nested-list-markers`. 3 to 96 pixels differ: text or a marker that the test and the reference place at different fractional x, or a descender of Liberation Serif below the rounded descent that another box paints over in one page and not in the other (`grid-floats-no-intrude-002`: the descenders of "g" at row 44).
- **The missing-glyph box** (3): LayoutTests `fast/text/unknown-char-notdef`, `emoji-draws` and `mobileasset-font`. They show characters that no font on the CI machine has, which WebKit draws with glyph 0 of the primary font. The `.notdef` glyph of Liberation Serif is empty, where Noto Serif's is a box, so these mismatch tests now equal their blank references. Five more LayoutTests pass only as blank against blank for the same reason, so they are not in this list: `fast/css/font-fallback-private-use-area-apple-logo-exception`, `fast/css/text-transform-full-size-kana` and `fast/inline/soft-wrap-between-characters-and-whitespace` (they passed with visible content before), and `fast/text/emoji-synthesis` and `fast/text/international/synthesized-italic-vertical` (they failed before and stay in their groups).
- **Pages sized for the old metrics** (6): LayoutTests `fast/text/system-font-fallback`, `complex-small-caps-non-bmp-capitalize`, `combining-character-sequence-vertical`, `vertical-quotation-marks`, `vertical-displacement-simple-codepath` and `flag-codepoint` compare the default font with another family, or size a cover box for it. Noto Serif and Noto Sans have the same vertical metrics and Liberation Serif does not, so the lines of the test and of the reference differ in height.

### Brief

1. The missing-glyph box: decide whether the engine draws a visible box for a character no font has. If so, draw it in the glyph fallback of fontcore when the chosen glyph is 0 and the font's `.notdef` is empty; the three mismatch tests then differ from their blank references again.
2. Edge pixels: for each of the 9, read the pixel difference again and compare with upstream WebKitGTK using Liberation Serif. Those that also fail upstream are font-dependent tests; record them here.
3. Pages sized for the old metrics: look each up in WebKit's own test expectations for Linux, and record the ones that WebKit does not pass there either.

### Done when

- every test of [tests/default-serif-glyph-pixels.txt](tests/default-serif-glyph-pixels.txt) passes in the engine job, or the brief names the ones that cannot pass with the metrics of Times and why
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/support/fontcore/native/Source/WebCore/platform/graphics/` and `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief

### Read only

- [group 16](wpt-ref-default-font-strut.md) and the default font choice in [margen-fonts](../../../crates/support/margen-fonts/README.md#the-default-font)
