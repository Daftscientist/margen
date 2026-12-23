# Ruby: what an annotation may hang over

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-ruby-overhang`. Group 178, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 35 (35 WPT reftests); the list is [tests/css-ruby-overhang.txt](tests/css-ruby-overhang.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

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
