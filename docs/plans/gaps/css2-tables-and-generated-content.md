# CSS 2: anonymous table boxes, fixed tables, quotes and backgrounds

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css2-tables-and-generated-content`. Group 184, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 70 (70 WPT reftests); the list is [tests/css2-tables-and-generated-content.txt](tests/css2-tables-and-generated-content.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxpaint`, `stylecompose` |
| Effort estimate | 5 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |
| Related groups | 115, 116, 125 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Tests of tables and generated content of CSS 2 that differ. Seen in the rendered pages: white space between table parts makes a cell too many; a collapsed column still shows; the borders of a table with collapsed borders are one or two pixels off; the background of a row group is placed for each cell.

Examples: `css/CSS2/backgrounds/background-intrinsic-004.xht`, `css/CSS2/generated-content/quotes-applies-to-003.xht`.

### Brief

1. Sort the tests by the four causes; the text of a page often differs by one pixel only.
2. Compare with groups 115, 116 and 125, which own parts of the same code.

### Done when

- every test of [tests/css2-tables-and-generated-content.txt](tests/css2-tables-and-generated-content.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/t/`
- `webkit/Source/WebCore/paint/g5/t/`
- tests next to the code you change, and this brief if the cause turns out to be different
