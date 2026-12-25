# Counter styles: Chinese, Japanese and Korean numbers above 9,999

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-counter-style-ranges`. Group 177, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 29 (29 WPT reftests) when it was opened; 24 left in [tests/css-counter-style-ranges.txt](tests/css-counter-style-ranges.txt) |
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

### Result (`gap-css-f`, 2026-12-24)

18 of 28 pass with the package's changes outside its paths, 0 without them.

The cause was right for the long numbers.

- **Japanese and Korean** numbers are written in groups of four digits, each with the marker of its power of 10,000. The algorithm for Chinese had the groups already; its range was cut, and the simplified styles had the traditional markers.
- **Hebrew** goes to 999,999, with the thousands as a number of their own and a geresh after it.
- **The smallest 32-bit integer** no longer overflows.
- A counter is a 32-bit integer, so numbers from about 2.1 billion (2<sup>31</sup>) are cut to it, as in WebKit.

What is left:

| Test | Cause |
|---|---|
| the five `…-extended.html` pages of `japanese-formal`, `japanese-informal`, `korean-hangul-formal`, `korean-hanja-formal` and `korean-hanja-informal` | They count to 10<sup>16</sup>, which a 32-bit counter cannot hold. CSS allows the limit, and the pages for the range that fits pass (`…-extended-range.optional.html`) |
| `disclosure-styles` | WebKit draws `disclosure-open` and `disclosure-closed` with the large triangles (U+25BC, U+25B6), the test wants the small ones (U+25BE, U+25B8) that the draft names. With the small ones the test passes, and the LayoutTest `fast/css-generated-content/details-summary-before-after.html` loses the positions WebKit expects. Kept as WebKit has it |
| `counter-suffix`, `css3-counter-styles-020`, `-024`, `-028` | The boxes and the text are the same. The marker and the text after it are one text in the reference and two in the test. Moved to group 44 ([text that begins on another fraction of a pixel](wpt-ref-subpixel-text-offset.md)) |

### Done when

- every test of [tests/css-counter-style-ranges.txt](tests/css-counter-style-ranges.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/fonts/CSSRegisteredCounterStyle.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
