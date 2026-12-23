# Columns: positioned and transformed boxes

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-break-out-of-flow`. Group 208, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 44 (44 WPT reftests); the list is [tests/css-break-out-of-flow.txt](tests/css-break-out-of-flow.txt) |
| First goal (stage) | layout |
| Crates | `rendertree` |
| Effort estimate | 6 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 103 in the [conformance gap list](../conformance-gaps.md) |

### Cause

An absolutely positioned box in a multi-column container is placed in one long column. When its containing block starts in a later column, or is transformed, the box ends up in the wrong column or outside the page.

Examples: `css/css-break/out-of-flow-in-multicolumn-012.html`, `css/css-break/out-of-flow-in-multicolumn-090.html`.

### Brief

1. Lay the box out against the pieces of its containing block, and break it like other content.
2. Apply a transform to each piece where it is, and check the containing blocks a transform makes.

### Done when

- every test of [tests/css-break-out-of-flow.txt](tests/css-break-out-of-flow.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- `webkit/Source/WebCore/layout/algorithms/g5/b3/`
- tests next to the code you change, and this brief if the cause turns out to be different
