# Emphasis marks: size, last mark, and the room they take in a line

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-emphasis`. Group 170, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 119 (119 WPT reftests) when it was opened; 2 left in [tests/css-text-emphasis.txt](tests/css-text-emphasis.txt) |
| First goal (stage) | paint |
| Crates | `paintlist`, `fontcore`, `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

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

### Result (`gap-paint-2`, 2026-12-24)

117 of 119 pass with the package's changes outside its paths, 71 without them.

Checked causes, and what was done:

- **The marks of vertical text had the size of the text**, because the font for marks was looked up again for the fallback font at full size. They have half the size now.
- **The last mark of a vertical run was missing.** A vertical run draws each glyph at the end of its advance, and the last mark was given an advance of 0. The advance now belongs to the later mark of the two.
- **Combined text and missing characters** have marks like any other character.
- **Marks and ruby text.** The references draw the marks as ruby at half the size. A mark now stands where that ruby text stands: in the middle of the advance of its character, on a baseline taken from the line box of the mark's font, on whole pixels.
- **Marks on the same side as a ruby annotation** were left out. They are drawn outside of it. The LayoutTest `fast/text/emphasis-avoid-ruby-002.html` holds down the old behaviour ([KI-31](../../KNOWN-ISSUES.md)).
- **A mark that no font has** is drawn as the box for a missing character, as in text.

What is left:

| Test | Cause |
|---|---|
| `text-emphasis-punctuation-3.html` | 11 pixels. The reference rounds the place of each ruby box to a quarter of a pixel, and the marks are placed one by one |
| `text-emphasis-style-008.html` | The marks are right. The reference has white space between ruby bases, which should disappear: moved to group 192 ([ruby structure](css-ruby-structure.md)) |
