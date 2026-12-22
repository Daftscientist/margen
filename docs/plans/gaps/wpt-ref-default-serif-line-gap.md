# Default serif: an inline background is one row shorter than a line with a line gap

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-default-serif-line-gap`. Opened by the package `gap-font-strut` (2026-12-22) with tests that passed with Noto Serif and fail since the default serif is Liberation Serif ([group 16](wpt-ref-default-font-strut.md#result)).

| | |
|---|---|
| Tests in this group | 12 (12 WPT reftests); the list is [tests/wpt-ref-default-serif-line-gap.txt](tests/wpt-ref-default-serif-line-gap.txt) |
| First goal (stage) | layout |
| Crates | `fontcore` (the font metrics), `boxlayout` (the inline box geometry) |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (test, reference and pixel difference read in the engine job) |

### Cause

Each test paints the background of an inline box, which covers the box's content area: the font's rounded ascent plus descent, 14 + 3 = 17px for Liberation Serif at 16px. The reference paints a float or a block whose height is the line, which with `line-height: normal` also holds the font's line gap of 1px: 18px. The two differ by one pixel row along the bottom edge. In `inline-formatting-context-002` the black stripe at x=50 is 17 rows in the test and 18 in the reference. Noto Serif has no line gap, so the content area and the line had the same height and the tests passed.

The tests are `css/CSS2/linebox/inline-formatting-context-002` to `-007`, `css/CSS2/box-display/block-in-inline-001` and `-002`, `box-generation-001` and `-002`, `css/CSS2/margin-padding-clear/margin-collapse-037` and `css/css-pseudo/first-letter-001`.

### Brief

1. Render two of the tests in a browser on Linux with Liberation Serif as its default serif (Chrome or Firefox with `font-family: serif` mapped to it), and on macOS with Times. If they fail there too by the same row, the tests assume a font without a line gap: record that, and keep the group as font-dependent tests.
2. If a browser passes them with Liberation Serif, find out how its content area or its line differs from the engine's, and apply the same rule in the font metrics (`FontOnBackend.cpp` in fontcore) or the inline box geometry. Check that the 38 tests of group 16 still pass. How browsers render these tests was not checked when this group was opened.
3. Do not drop the line gap from the default font: the three inherit tests of group 16 need it.

### Done when

- every test of [tests/wpt-ref-default-serif-line-gap.txt](tests/wpt-ref-default-serif-line-gap.txt) passes in the engine job, or the brief records with the step 1 renderings why they cannot pass with the metrics of Times
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/support/fontcore/native/Source/WebCore/platform/graphics/backend/FontOnBackend.cpp`
- tests next to the code you change, and this brief

### Read only

- [group 16](wpt-ref-default-font-strut.md) and the default font choice in [margen-fonts](../../../crates/support/margen-fonts/README.md#the-default-font)
