# Pages that need the default font to match another font

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-default-font-metrics`. Opened by the package `gap-font-strut` (2026-12-22) with LayoutTests that passed while the default serif had Noto Serif's own vertical metrics ([group 16](wpt-ref-default-font-strut.md#result)).

| | |
|---|---|
| Tests in this group | 4 (4 LayoutTests); the list is [tests/lt-default-font-metrics.txt](tests/lt-default-font-metrics.txt) |
| First goal (stage) | layout |
| Crates | `textshape` |
| Effort estimate | 1 day |
| How sure the cause is | checked (each passes in the engine job when both pages name `Noto Serif` in place of the default font, which gives the old metrics) |

### Cause

- **Three pages mix the default font with another one.** `fast/text/system-font-fallback` compares lines in `system-ui` with lines in `Thonburi`. `fast/text/complex-small-caps-non-bmp-capitalize` and `fast/text/combining-character-sequence-vertical` set Arabic text in `Geneva` and `Geeza Pro`, and a fallback font draws it. The three named fonts are macOS fonts; the CI machine has none of them and uses the default font instead. The lines matched because Noto Serif and Noto Sans have the same ascent and descent. Any default font with the metrics of Times breaks that, and Liberation Serif fails the same three.
- **One page has a line break written into its reference.** `fast/multicol/multicol-intrusive-float-orphan` puts the image after the word "overlap", where the second column has to start. With the line height of Times that is true only for text as narrow as Times. The page passes with Liberation Serif and fails with the wider Noto Serif.

### Brief

1. Look the four up in WebKit's test expectations for its Linux ports, and record the ones that do not pass there.
2. For the first three, map the macOS font names to the fonts the test means in the LayoutTests runner's fontconfig file, so that they no longer test the default font.
3. The fourth needs a default serif with the widths of Times. [DECISIONS.md](../../DECISIONS.md#2026-12-22-the-default-serif-has-the-vertical-metrics-of-times) has the measured cost of that.

### Done when

- every test of [tests/lt-default-font-metrics.txt](tests/lt-default-font-metrics.txt) passes in the engine job, or this file says why it cannot
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `scripts/verify/layouttests.py`, `tests/fonts/`
- this brief

### Read only

- [group 16](wpt-ref-default-font-strut.md) and [the default font](../../../crates/support/margen-fonts/README.md#the-default-font)
