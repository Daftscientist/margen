# Emphasis marks: size, last mark, and the room they take in a line

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-emphasis`. Group 170, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 119 (119 WPT reftests); the list is [tests/css-text-emphasis.txt](tests/css-text-emphasis.txt) |
| First goal (stage) | paint |
| Crates | `paintlist`, `fontcore`, `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

In vertical text the marks are drawn twice as large as in the reference, and the mark of the last character is missing (54 of the tests are vertical). In horizontal text the marks are in the right place but differ by a few pixels in shape or position.

Examples: `css/css-text-decor/text-combine-emphasis.html`, `css/css-text-decor/text-emphasis-position-property-006f.html`.

### Brief

1. Find why the font variant for emphasis marks has the size of the text in vertical runs, and why the last mark has no glyph.
2. Then compare the horizontal tests again: the references draw the marks as ruby at half the size.

### Done when

- every test of [tests/css-text-emphasis.txt](tests/css-text-emphasis.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/fontcore/native/Source/WebCore/platform/graphics/FontCascade.cpp` (`getEmphasisMarkGlyphData`)
- `crates/paintlist/native/Source/WebCore/platform/graphics/FontCascadePaint.cpp` (`drawEmphasisMarks`)
- tests next to the code you change, and this brief if the cause turns out to be different
