# Columns: tables that break between columns

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-break-tables`. Group 206, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 55 (55 WPT reftests); the list is [tests/css-break-tables.txt](tests/css-break-tables.txt) |
| First goal (stage) | layout |
| Crates | `rendertree` |
| Effort estimate | 7 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 115, 116 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Three parts. Header and footer groups are not repeated in every column; a row that may not break stays where it is; and the content of a cell that is pushed down does not make its row taller.

Examples: `css/css-break/table/border-collapse-001.html`, `css/css-break/table/repeated-section/background-001.tentative.html`.

### Brief

1. Repeat the header and the footer when they fit, and leave room for them.
2. Read `break-inside`, `break-before` and `break-after` on rows and row groups.
3. Lay the cells of a row out in parallel, and take the tallest result.

### Done when

- every test of [tests/css-break-tables.txt](tests/css-break-tables.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/t/RenderTableLayout.cpp`
- `webkit/Source/WebCore/layout/algorithms/g5/t/RenderTableRowLayout.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
