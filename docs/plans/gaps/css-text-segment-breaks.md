# Line feeds between Chinese and Japanese characters

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-segment-breaks`. Group 174, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 22 (22 WPT reftests); the list is [tests/css-text-segment-breaks.txt](tests/css-text-segment-breaks.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 1 day |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

A line feed in the source becomes a space. CSS Text removes it beside a zero-width space and between two wide characters that are not Hangul. The code that builds the inline items has no such rule: a line feed is a space like any other.

Examples: `css/css-text/line-breaking/segment-break-transformation-currency-001.html`, `css/css-text/line-breaking/segment-break-transformation-rules-003.html`.

### Brief

1. When white space that holds a line feed collapses, look at the characters on both sides (East Asian Width from ICU) and drop it as the rules say.

### Done when

- every test of [tests/css-text-segment-breaks.txt](tests/css-text-segment-breaks.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineItemsBuilder.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
