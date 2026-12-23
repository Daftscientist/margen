# Vertical writing modes: central baselines, orthogonal boxes, table order

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-writing-modes-layout`. Group 199, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 64 (64 WPT reftests); the list is [tests/css-writing-modes-layout.txt](tests/css-writing-modes-layout.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree` |
| Effort estimate | 7 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |

### Cause

Many causes. The baseline of vertical text with `text-orientation: mixed` is not the central one; a box whose writing mode is at right angles to its parent gets the wrong available size (9 tests); the columns of a right-to-left table with upright text are reversed; the writing mode of `<body>` is not always passed on.

Examples: `css/css-writing-modes/available-size-003.html`, `css/css-writing-modes/normal-flow-overconstrained-vrl-004.xht`.

### Brief

1. Sort by cause; the central baseline is the largest.
2. Fix the available size of orthogonal boxes as the specification says: the size of the nearest scroller or the viewport.

### Done when

- every test of [tests/css-writing-modes-layout.txt](tests/css-writing-modes-layout.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- `webkit/Source/WebCore/layout/algorithms/g5/`
- tests next to the code you change, and this brief if the cause turns out to be different
