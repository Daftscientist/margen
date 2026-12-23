# Grid: an assertion fails when an intrinsic size meets a flexible column

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-grid-fr-assertion`. Group 224, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 2 (2 WPT crash tests); the list is [tests/css-grid-fr-assertion.txt](tests/css-grid-fr-assertion.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 1 day |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

Two crash tests stop the engine: `findSizeOfFr` in `TrackSizingAlgorithm.cpp`, called for the columns, fails an assertion.

Examples: `css/css-grid/layout-algorithm/flexible-column-track-intrinsic-sizing-003-crash.html`, `css/css-grid/layout-algorithm/flexible-column-track-intrinsic-sizing-004-crash.html`.

### Brief

1. Run one of the pages in a debugger or with the assertion message, and compare with the specification's "find the size of an fr": the flex factor sum and the leftover space.

### Done when

- every test of [tests/css-grid-fr-assertion.txt](tests/css-grid-fr-assertion.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/grid/TrackSizingAlgorithm.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
