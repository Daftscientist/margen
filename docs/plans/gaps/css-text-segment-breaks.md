# Line feeds between Chinese and Japanese characters

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-segment-breaks`. Group 174, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 22 (22 WPT reftests) when it was opened; 1 left in [tests/css-text-segment-breaks.txt](tests/css-text-segment-breaks.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 1 day |
| How sure the cause is | checked (tests, rendered pages and engine code read; see the result) |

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

### Result (`gap-text-layout`, 2026-12-24)

21 of 22 pass.

Checked causes, and what was done:

- **A line feed between two East Asian characters disappears** when white space collapses, by the rules of CSS Text 3: beside a zero-width space, and between two characters that are full-width, half-width or wide and not Hangul. The rules are in `SegmentBreakTransformation.h`.
- **They work across inline boxes**, and in every place that reads the text again: the fast line builders, intrinsic widths and the strings of `text-overflow` and `block-ellipsis`.

What is left:

| Tests | Cause |
|---|---|
| `line-height-preserved-segment-break.html` | The page has no doctype. In quirks mode the line of a preserved line feed gets another height than the reference, before any rule of this group |
