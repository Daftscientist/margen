# text-box-trim: columns, floats and positioned boxes

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-box-trim`. Group 200, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 18 (18 WPT reftests); the list is [tests/css-text-box-trim.txt](tests/css-text-box-trim.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree` |
| Effort estimate | 2 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 80 in the [conformance gap list](../conformance-gaps.md) |

### Cause

`text-box-trim` trims the first and the last line of a block, and not the first line of each column or lines beside a float.

Examples: `css/css-inline/text-box-trim/border-padding-004.html`, `css/css-inline/text-box-trim/text-box-trim-multicol-006.html`.

### Brief

1. Trim at the start of each column the block continues in.
2. Check positioned and floating content at the trimmed edge.

### Done when

- every test of [tests/css-text-box-trim.txt](tests/css-text-box-trim.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
