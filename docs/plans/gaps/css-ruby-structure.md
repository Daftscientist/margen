# Ruby: boxes, breaks inside bases, white space and alignment

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-ruby-structure`. Group 192, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 54 (54 WPT reftests); the list is [tests/css-ruby-structure.txt](tests/css-ruby-structure.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `stylecompose`, `cssparse` |
| Effort estimate | 5 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |

### Cause

The tests of CSS Ruby beside overhang: the anonymous boxes a ruby makes, `ruby-align` when the base is wider, lines that break inside a base, white space between bases, and `ruby-merge`, which is not in `CSSProperties.json`. Many depend on pairing (group 190). The reference of `css/css-text-decor/text-emphasis-style-008.html` needs the white space between bases to disappear; the emphasis marks of that test are right (added by `gap-paint-2`, 2026-12-24).

`pseudo-first-letter.html` passes since 2026-12-29 (`rendertree-complete`) and left the list: white space before the ruby is no first letter.

Examples: `css/css-ruby/break-within-bases/basic.html`, `css/css-ruby/ruby-box-generation-002.html`.

### Brief

1. Do it after group 190 and run the tests again.
2. Then sort by cause: alignment, breaks and white space are separate.

### Done when

- every test of [tests/css-ruby-structure.txt](tests/css-ruby-structure.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/ruby/RubyFormattingContext.cpp`
- `webkit/Source/WebCore/css/CSSProperties.json`
- tests next to the code you change, and this brief if the cause turns out to be different
