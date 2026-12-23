# Columns: which break to take, floats, and content that does not fit

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-break-blocks`. Group 201, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 78 (78 WPT reftests); the list is [tests/css-break-blocks.txt](tests/css-break-blocks.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 9 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |
| Related groups | 103, 104 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Several causes in block layout. `break-before: avoid` and `break-inside: avoid` do not pull earlier content with them (11 tests); content that is taller than a column makes the wrong columns (15); floats and fieldsets break at the wrong place (13); widows, orphans and margins at a break are counted differently.

Examples: `css/css-break/block-in-inline-014.html`, `css/css-break/monolithic-overflow-002.tentative.html`.

### Brief

1. Sort the tests by these causes first; groups 103 and 104 own the same code.
2. Choose the best break of the ones seen so far when the last possible one is to be avoided.

### Done when

- every test of [tests/css-break-blocks.txt](tests/css-break-blocks.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- `webkit/Source/WebCore/layout/integration/inline/LayoutIntegrationPagination.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
