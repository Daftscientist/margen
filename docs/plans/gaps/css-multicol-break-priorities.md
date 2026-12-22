# Columns: which break to take when every break is one to avoid

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-multicol-break-priorities`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 6 (6 WPT reftests); the list is [tests/css-multicol-break-priorities.txt](tests/css-multicol-break-priorities.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

CSS Fragmentation says in which order the rules for breaks are given up (`orphans`, `widows`, `break-inside: avoid`, `break-before: avoid`) when the content has no better place to break. WebKit decides each break alone, at the box that does not fit, and never goes back to an earlier place. The balancing also takes such a break as one that can be made, so it stops at a column height with which a rule is broken, where a taller column keeps all rules.

### Brief

1. Let the layout note the best place to break before the box that does not fit (Blink calls this the break appeal), and take that place in a second pass.
2. In `RenderMultiColumnSet::recalculateColumnHeight`, count a break that breaks a rule as missing space.

### Done when

- every test of [tests/css-multicol-break-priorities.txt](tests/css-multicol-break-priorities.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/m/RenderMultiColumnSetLayout.cpp`
- `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- `webkit/Source/WebCore/layout/integration/inline/LayoutIntegrationPagination.cpp`
