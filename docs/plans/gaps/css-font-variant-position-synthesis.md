# Superscripts and subscripts that a font does not have

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-font-variant-position-synthesis`. Group 271, opened 2026-12-24 by the package `gap-css-f`.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/css-font-variant-position-synthesis.txt](tests/css-font-variant-position-synthesis.txt) |
| First goal (stage) | paint |
| Crates | `fontcore`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 19 ([font-synthesis: position](css-font-synthesis-position.md)), 205 ([fonts](css-fonts-features.md)) |

### Cause

`font-variant-position: sub` and `super` turn on the font's own glyphs (`subs`, `sups`). The two tests use a font without them, and then the engine has to make them: draw the ordinary glyphs smaller and lower or higher. It does not, so the text looks like the text around it.

### Brief

1. Decide for a whole run: when the font lacks the feature, or lacks a glyph of the run for it, make all of them ([CSS Fonts 4](https://drafts.csswg.org/css-fonts-4/#font-variant-position-prop)). `Font::supportsSubstitution()` already answers whether a font has a feature.
2. Take the size and the shift from the font's `OS/2` table. The table comes from a file, so check its size and its values.
3. Do as small capitals do it (`ComplexTextController`): a smaller font for the run, and a shift of its glyphs that line height does not see.
4. `font-synthesis-position: none` turns it off.

### Done when

- every test of [tests/css-font-variant-position-synthesis.txt](tests/css-font-variant-position-synthesis.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- `crates/support/textshape/native/Source/WebCore/platform/graphics/skia/`
- tests next to the code you change, and this brief if the cause turns out to be different
