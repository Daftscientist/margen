# text-fit in layout

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-fit-layout`. Group 223, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 9 (9 WPT reftests); the list is [tests/css-text-fit-layout.txt](tests/css-text-fit-layout.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 25 in the [conformance gap list](../conformance-gaps.md) |

### Cause

`text-fit` is parsed and computed (group 25), and nothing outside the style code reads it.

Examples: `css/css-text/text-fit/grow-consistent.html`, `css/css-text/text-fit/shrink-consistent.html`.

### Brief

1. Scale the font of a line, or of all the lines, to the width of the block, within the limit the property gives.

### Done when

- every test of [tests/css-text-fit-layout.txt](tests/css-text-fit-layout.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different
