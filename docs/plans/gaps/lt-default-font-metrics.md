# Pages that need the default font to match another font

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-default-font-metrics`. Opened by the package `gap-font-strut` (2026-12-22) with LayoutTests that passed while the default serif had Noto Serif's own vertical metrics ([group 16](wpt-ref-default-font-strut.md#result)).

| | |
|---|---|
| Tests in this group | 4 (3 LayoutTests and 1 WPT reftest); the list is [tests/lt-default-font-metrics.txt](tests/lt-default-font-metrics.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test fonts) |
| Effort estimate | 1 day |
| How sure the cause is | checked (each passes in the engine job when both pages name `Noto Serif` in place of the default font, which gives the old metrics) |

### Cause

- **Three pages mix the default font with another one.** `fast/text/system-font-fallback` compares lines in `system-ui` with lines in `Thonburi`. `fast/text/complex-small-caps-non-bmp-capitalize` and `fast/text/combining-character-sequence-vertical` set Arabic text in `Geneva` and `Geeza Pro`, and a fallback font draws it. The three named fonts are macOS fonts; the CI machine has none of them and uses the default font instead. The lines matched because Noto Serif and Noto Sans have the same ascent and descent. Any default font with the metrics of Times breaks that, and Liberation Serif fails the same three.
- **One page has a line break written into its reference.** `fast/multicol/multicol-intrusive-float-orphan` puts the image after the word "overlap", where the second column has to start. With the line height of Times that is true only for text as narrow as Times. The page passes with Liberation Serif and fails with the wider Noto Serif.

### Result

`gap-test-fonts`, 2026-12-22. The LayoutTests now run with Margen's bundled fonts and the fonts of the test runner of WebKit's Linux ports ([how](../../../tests/layouttests/README.md#how-they-are-compared)).

| Test | Result |
|---|---|
| `fast/text/system-font-fallback` | Passes. Thonburi is mapped to FreeSerif, the font that also draws the Thai text of the `system-ui` lines, so the page compares fallback with the named font, as it means to. |
| `fast/text/complex-small-caps-non-bmp-capitalize` | Fails, and WebKit lists it as failing on its Linux ports (webkit.org/b/160243). No font has the Deseret letters it is about. With a Deseret font added the letters are right and the lines still differ in height: the reference sets its box at 70px and the test at 100px. They came out equal only with Noto Sans Arabic, whose tall lines decide the height on both pages. |
| `fast/text/combining-character-sequence-vertical` | Fails, and WebKit lists it as failing on its Linux ports (webkit.org/b/236298). DejaVu Sans draws the Arabic, and the vertical text and the rotated horizontal text of the reference are then 2px apart across the line. The likely reason, not checked in the code: vertical lines use another baseline than horizontal ones. |
| `fast/multicol/multicol-intrusive-float-orphan` | Fails. The reference has the line break where text as narrow as Times has it. Noto Serif, the default font, is wider. |

The second and third pass when Noto Sans Arabic draws the Arabic text. It was tried, by putting the bundled fonts before WebKit's in the fallback order. Eight tests that pass now then fail (`paint-order`, `emoji-gender`, `emoji-gender-2`, `emoji-style`, `emoji-synthesis`, `emoji-variation-selector`, `image-alt-text-bidi`, `ja-sans-serif`), so WebKit's order stays.

The [list](tests/lt-default-font-metrics.txt) has one more test that depends on the font: `css/css-flexbox/css-flexbox-test1.html`. Its [old pass was wrong](../../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts).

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
