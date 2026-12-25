# font-palette: palettes for light and dark, and overrides

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-font-palette`. Group 185, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 13 (13 WPT reftests) when it was opened; 13 left in [tests/css-font-palette.txt](tests/css-font-palette.txt) |
| First goal (stage) | style |
| Crates | `fontcore`, `cssstyle` |
| Effort estimate | 1 day |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 8 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Each page must differ from the font's default palette, and does not: `base-palette: light`, `dark` and the override colours leave the glyphs as they were.

Examples: `css/css-fonts/font-palette-13.html`, `css/css-fonts/font-palette-3.html`.

### Brief

1. Read the palette flags of the CPAL table for `light` and `dark`.
2. Check that `@font-palette-values` reaches the font when the palette is not the first.

### Result (`gap-css-f`, 2026-12-24)

All 13 pass with the package's changes outside its paths, 0 without them.

The palette never reached the font file. Now:

- `font-palette: light` and `dark`, and the same words in `base-palette`, take the first palette that the font marks for a light or a dark background.
- `base-palette` with a number and `override-colors` are applied, also for a font of the system, and a colour can be made from others (`color-mix()`, `lch(from …)`).
- `palette-mix()` is painted: each colour of the font file is mixed as `color-mix()` does it ([group 8](css-palette-mix.md)).

The table of palettes comes from the font file, so every read is checked against its size.

### Done when

- every test of [tests/css-font-palette.txt](tests/css-font-palette.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different
