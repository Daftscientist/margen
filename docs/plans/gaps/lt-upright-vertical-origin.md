# Upright vertical text: origin, advance and vertical forms

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-upright-vertical-origin`. Opened by the package `gap-text-fonts-g` (2026-12-23).

| | |
|---|---|
| Tests in this group | 4 (2 LayoutTests and 2 WPT reftests); the list is [tests/lt-upright-vertical-origin.txt](tests/lt-upright-vertical-origin.txt) |
| First goal (stage) | paint |
| Crates | `textshape`, `fontcore` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests and own pages rendered, engine code read) |

### Cause

Glyphs that stand upright in vertical text are placed with the metrics of horizontal text:

- The glyph is drawn from its horizontal origin, on the alphabetic baseline, instead of from its vertical origin in the middle of the line. With Ahem at 50 pixels a glyph is 10 pixels too far right and 10 too low.
- The line advances by the width of the glyph, not by its vertical advance, so narrow Latin letters in `text-orientation: upright` overlap.
- The font's vertical forms (`vert`) are not used in text that needs no shaping, so a Japanese full stop, dash or bracket keeps its horizontal form.

WebKit's code for this (`OpenTypeVerticalData`) is compiled only with `ENABLE(OPENTYPE_VERTICAL)`, which the Skia port does not set; WebKitGTK has the same fault ([211940](https://webkit.org/b/211940)).

Tests with this cause:

| Test | From |
|---|---|
| `fast/text/multiple-codeunit-vertical-upright.html`, `-2` (LayoutTests) | [Group 68](lt-vertical-text.md) |
| `css/css-fonts/test-synthetic-italic-2.html`, `-3` (WPT) | [Group 205](css-fonts-features.md). The slant is right; only the position is not |

### Brief

1. Read the vertical origin and the vertical advance of a glyph from HarfBuzz (`hb_font_get_glyph_v_origin`, `hb_font_get_glyph_v_advance`), which falls back to the font's ascent when a font has no vertical tables, and use them in `Font::platformWidthForGlyph` and in the drawing of vertical runs in `FontSkia.cpp`.
2. Shape text with `vert` when it is upright in a vertical line.
3. Look at the slanted glyphs again (`buildVerticalObliqueTextBlob` in `FontSkia.cpp`), which place each glyph themselves.

### Done when

- every test of [tests/lt-upright-vertical-origin.txt](tests/lt-upright-vertical-origin.txt) passes in the engine job, or is named in this file with their cause, with no regression against `tests/wpt/baseline.tsv`, the LayoutTests baseline and `css/css-writing-modes` in the full run
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/skia/`
- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different
