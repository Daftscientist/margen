# Fonts: synthesis, variations and descriptors

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-fonts-features`. Group 205, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 32 (32 WPT reftests) when it was opened; 23 left in [tests/css-fonts-features.txt](tests/css-fonts-features.txt) |
| First goal (stage) | paint |
| Crates | `fontcore` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 19 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Small causes of their own: small capitals and `font-variant-position` are made by scaling where the font has the glyphs, or are not made; the `font-variation-settings` descriptor of `@font-face` is applied to some axes only; synthetic bold and italic move combining marks.

Examples: `css/css-fonts/ascent-descent-override.html`, `css/css-fonts/font-variant-ligatures-11.optional.html`.

Updated 2026-12-23 by the package `gap-text-fonts-g`: `font-feature-resolution-002` passes, since `text-rendering: optimizeSpeed` turns off the ligatures of `font-variant-ligatures`. `test-synthetic-italic-2` and `-3` are slanted by the angle of the page now, and moved to [group 160](lt-upright-vertical-origin.md) for the position of their glyphs. `font-feature-settings-tibetan` needs a Tibetan font, `font-variant-emoji-1` a text font with emoji next to the colour one, and `font-variant-ligatures-11` Arabic presentation forms; no test font has them ([tests/fonts](../../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts)).

### Brief

1. Sort the tests: small capitals, variations, synthesis and metric descriptors have about five each.

### Result (`gap-css-f`, 2026-12-24)

21 of 29 pass with the package's changes outside its paths, 4 without them.

The causes, each with its tests:

- **Metric descriptors**: `ascent-override`, `descent-override` and `line-gap-override` were switched off, and are applied now. Their sum is rounded once.
- **`font-variation-settings` in `@font-face`** was not read. The property on the element still wins.
- **Small capitals** were always made by scaling. A font that has them (`smcp`, `c2sc`, `pcap`, `c2pc`) uses its own.
- **Combining marks**: a font that lacks a mark but has the whole letter is used for it, also when small capitals are made.
- **Weights**: of the faces a system has, the one that CSS chooses is taken and not the nearest; a web font that is bold already is not made bolder.
- **Upright vertical text** uses the font's vertical forms and vertical kerning (`vert`, `vkrn`).
- **Kana**: hiragana and katakana are shaped together, so the kerning between them works.

What is left:

| Test | Cause |
|---|---|
| `font-variant-position-04`, `-05` | The font has no superscripts and subscripts, and they are not made by scaling. Moved to group 271 ([superscripts and subscripts that a font does not have](css-font-variant-position-synthesis.md)) |
| `font-feature-settings-tibetan`, `font-variant-emoji-1`, `font-variant-ligatures-11.optional` | No test font has the characters ([tests/fonts](../../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts)) |
| `synthetic-bold-combining-mark-001`, `-002` | 308 pixels differ by 1 of 255. The test draws letter and mark as two shapes that overlap, the reference as one, and their soft edges add up differently |
| `separators` | The page wants U+2028 and U+2029 not to break the line. CSS Text calls them forced breaks, and WebKit breaks there |

### Done when

- every test of [tests/css-fonts-features.txt](tests/css-fonts-features.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different
