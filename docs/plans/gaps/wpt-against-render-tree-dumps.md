# Two tests that a render tree dump of WebKit contradicts

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-against-render-tree-dumps`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/wpt-against-render-tree-dumps.txt](tests/wpt-against-render-tree-dumps.txt) |
| First goal (stage) | layout |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

For each test the change was built and run. It makes the web-platform-test pass, and a dump test of `tests/layouttests/dumps/pass.txt` that passes today would fail:

- `css/css-multicol/column-break-ink-overflow-after-spanner-001.html` wants a text shadow not to move a line to the next column. `fast/multicol/shadow-breaking.html` has a line that moves because of its shadow. WebKit still expects that on its main branch.
- `css/css-tables/fixed-table-layout-collapsed-border-rtl-001.html` needs the padding of a cell to be added to its percentage width in a table with `table-layout: fixed`. `fast/css/min-width-with-spanned-cell-fixed.html` has the widths without it (8 and 9 pixels). WebKit made this change after 2.54.3, and its new expected file has the widths that Margen gets with the change (10, 11 and 757 pixels).

### Brief

1. The table test: take the expected file from a newer WebKit when the pinned LayoutTests move, and add the change to `FixedTableLayout::calcWidthArray` and `layout` (WebKit calls the new member `m_columnBorderPadding`). To do it earlier, the owner of the dump tests has to accept the new widths, since a line of `pass.txt` is never removed for a regression.
2. The shadow test: keep it as a known difference, unless WebKit changes.

### Done when

- every test of [tests/wpt-against-render-tree-dumps.txt](tests/wpt-against-render-tree-dumps.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/rendering/FixedTableLayout.*`
- `tests/layouttests/dumps/`
