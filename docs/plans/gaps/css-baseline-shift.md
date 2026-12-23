# baseline-shift and alignment-baseline outside SVG

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-baseline-shift`. Group 218, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 10 (10 WPT reftests); the list is [tests/css-baseline-shift.txt](tests/css-baseline-shift.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

CSS Inline applies the two properties to every inline box. Only the text layout of SVG reads them (`SVGTextLayoutEngineBaseline.cpp`).

Examples: `css/css-inline/alignment-baseline/alignment-baseline-nested-001.html`, `css/css-inline/baseline-shift/baseline-shift-center.html`.

### Brief

1. Use both in the inline box builder, and make `vertical-align` their shorthand, or map it to them.

### Done when

- every test of [tests/css-baseline-shift.txt](tests/css-baseline-shift.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineLevelBoxInlines.h` and the line box builder beside it
- tests next to the code you change, and this brief if the cause turns out to be different
