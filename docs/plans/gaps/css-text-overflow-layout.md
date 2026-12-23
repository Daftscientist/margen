# text-overflow: strings, clip and two values

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-overflow-layout`. Group 179, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 35 (35 WPT reftests); the list is [tests/css-text-overflow-layout.txt](tests/css-text-overflow-layout.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 56 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Inline layout reads `text-overflow: ellipsis` and nothing else (`InlineFormattingUtils.cpp`). A string, and a second value for the start edge, are not used.

Examples: `css/css-overflow/text-overflow-ellipsis-first-line.html`, `css/css-overflow/text-overflow-string-012.html`.

### Brief

1. Lay out the string where the ellipsis goes, with the font and the direction of the block.
2. Use the value of the start edge when the line is cut there.

### Done when

- every test of [tests/css-text-overflow-layout.txt](tests/css-text-overflow-layout.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineFormattingUtils.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
