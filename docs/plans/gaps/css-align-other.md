# Alignment: static positions of positioned boxes, table cells, margin-trim

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-align-other`. Group 207, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 31 (31 WPT reftests); the list is [tests/css-align-other.txt](tests/css-align-other.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree` |
| Effort estimate | 4 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 121 in the [conformance gap list](../conformance-gaps.md) |

### Cause

The static position of an absolutely positioned box ignores `align-self` and `justify-self` when the box is larger than the space or in another writing mode (8 tests). `align-content` in a table cell, and `margin-trim` next to a column spanner, do nothing.

Examples: `css/css-align/abspos/align-self-static-position-001.html`, `css/css-align/blocks/align-content-block-overflow-000.html`.

### Brief

1. Take the static position first: it is the largest.
2. Then `align-content` in cells, then `margin-trim`.

### Done when

- every test of [tests/css-align-other.txt](tests/css-align-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- `webkit/Source/WebCore/layout/algorithms/g5/`
- tests next to the code you change, and this brief if the cause turns out to be different
