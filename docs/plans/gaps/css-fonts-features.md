# Fonts: synthesis, variations and descriptors

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-fonts-features`. Group 205, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 29 (29 WPT reftests); the list is [tests/css-fonts-features.txt](tests/css-fonts-features.txt). Opened with 32 |
| First goal (stage) | paint |
| Crates | `fontcore` |
| Effort estimate | 4 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |
| Related groups | 19 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Small causes of their own: small capitals and `font-variant-position` are made by scaling where the font has the glyphs, or are not made; the `font-variation-settings` descriptor of `@font-face` is applied to some axes only; synthetic bold and italic move combining marks.

Examples: `css/css-fonts/ascent-descent-override.html`, `css/css-fonts/font-variant-ligatures-11.optional.html`.

Updated 2026-12-23 by the package `gap-text-fonts-g`: `font-feature-resolution-002` passes, since `text-rendering: optimizeSpeed` turns off the ligatures of `font-variant-ligatures`. `test-synthetic-italic-2` and `-3` are slanted by the angle of the page now, and moved to [group 160](lt-upright-vertical-origin.md) for the position of their glyphs. `font-feature-settings-tibetan` needs a Tibetan font, `font-variant-emoji-1` a text font with emoji next to the colour one, and `font-variant-ligatures-11` Arabic presentation forms; no test font has them ([tests/fonts](../../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts)).

### Brief

1. Sort the tests: small capitals, variations, synthesis and metric descriptors have about five each.

### Done when

- every test of [tests/css-fonts-features.txt](tests/css-fonts-features.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different
