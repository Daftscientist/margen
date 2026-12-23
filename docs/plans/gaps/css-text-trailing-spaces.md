# Ideographic and other wide spaces at the end of a line

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-trailing-spaces`. Group 175, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 62 (62 WPT reftests); the list is [tests/css-text-trailing-spaces.txt](tests/css-text-trailing-spaces.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

U+3000 and the other space separators should hang at the end of a line, so they do not cause a break and are not counted in the width. The line builder treats them as text. With `white-space: break-spaces` they should take part and offer a break after each. Five tests are about `text-wrap: balance` beside floats.

Examples: `css/css-text/hanging-punctuation/hanging-punctuation-last-001.xht`, `css/css-text/white-space/trailing-ideographic-space-011.html`.

### Brief

1. Let the spaces of category Zs, and U+1680, hang as the white space rules of CSS Text say.
2. Give `break-spaces` a break after each of them.
3. Leave the `text-wrap: balance` tests to a second step.

### Done when

- every test of [tests/css-text-trailing-spaces.txt](tests/css-text-trailing-spaces.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineLine.cpp`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/text/TextUtil.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
