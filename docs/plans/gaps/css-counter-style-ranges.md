# Counter styles: Chinese, Japanese and Korean numbers above 9,999

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-counter-style-ranges`. Group 177, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 28 (28 WPT reftests); the list is [tests/css-counter-style-ranges.txt](tests/css-counter-style-ranges.txt). Opened with 29 |
| First goal (stage) | style |
| Crates | `cssstyle` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

The built-in styles stop at 9,999 (`CSSRegisteredCounterStyle.cpp` checks the range -9999 to 9999), which the specification allows as the least; these tests are for the longer range. The Greek, Hebrew and Roman tests differ by a pixel in the position of the text.

Examples: `css/css-counter-styles/cjk-ideographic/counter-cjk-ideographic-extended-range.optional.html`, `css/css-counter-styles/korean-hanja-informal/counter-korean-hanja-informal-extended-range.optional.html`.

### Brief

1. Extend the algorithm by groups of four digits.
2. Then look at the small differences in the other styles.

### Done when

- every test of [tests/css-counter-style-ranges.txt](tests/css-counter-style-ranges.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/fonts/CSSRegisteredCounterStyle.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
