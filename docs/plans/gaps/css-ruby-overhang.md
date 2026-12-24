# Ruby: what an annotation may hang over

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-ruby-overhang`. Group 178, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 35 (35 WPT reftests) when it was opened; 6 left in [tests/css-ruby-overhang.txt](tests/css-ruby-overhang.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read; see the result) |

### Cause

`RubyFormattingContext` lets an annotation hang over the neighbouring spaces, but the line keeps the width it had before, so what follows does not move back. The half space inside full-width punctuation is not always counted.

Examples: `css/css-ruby/ruby-overhang-spaces-001.html`, `css/css-ruby/ruby-overhang-spaces-018.html`.

### Brief

1. Use the overhang in the width of the line and in the max-content width, not only for the position of the boxes.
2. Add the rows for punctuation and `text-spacing-trim`.

### Done when

- every test of [tests/css-ruby-overhang.txt](tests/css-ruby-overhang.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/ruby/RubyFormattingContext.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-text-layout`, 2026-12-24)

29 of 35 pass.

Checked causes, and what was done:

- **`ruby-overhang: spaces` works.** An annotation that is wider than its base reaches over white space, and over the blank half of full-width punctuation, and what follows moves back by as much.
- **The overhang is worked out while the line is built**, so the width of the line and its breaks count it. At the end of a line the base gets its full width back.
- **Right-to-left lines are not built this way yet.** Their boxes are moved when the line is complete, as before: an annotation goes over spaces by at most half of its letter size, and the line does not get shorter.
- **The preferred width of a block counts it too.** It came from a walk over the renderers, which gives an annotation all of its width. The line builder works it out now for blocks with such a ruby. Almost every page of this group shrinks its boxes to fit.

What is left:

| Tests | Cause |
|---|---|
| `ruby-overhang-spaces-002.html`, `ruby-overhang-spaces-text-spacing-trim-001.html`, `ruby-overhang-spaces-vertical-002.html`, `ruby-overhang-spaces-vertical-004.html` | The test fonts have no U+FF5B and U+FF5D. The braces come from a fallback font where they are narrower than one em, so there is no blank half to reach over |
| `ruby-overhang-spaces-013.html` | A tab after an annotation that overhangs is measured from the place the text had without the overhang, and ends at the wrong stop |
| `ruby-overhang-spaces-015.html` | The line with U+1680 only: its glyph is a line that has no width of 1em in the fallback font |
