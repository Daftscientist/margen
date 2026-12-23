# box-decoration-break: clone on a box that is split between columns

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-multicol-decoration-clone`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 3 (3 WPT reftests); the list is [tests/css-multicol-decoration-clone.txt](tests/css-multicol-decoration-clone.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxpaint` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

`box-decoration-break: clone` is only used for inline boxes (`InlineLineBuilder.cpp`, `InlineBoxPainter.cpp`). A block that is split between columns always has its borders and padding cut at the break, as with `slice`.

### Brief

1. Take the space of the cloned border and padding at each break in the pagination code of `RenderBlockFlowLayout.cpp`.
2. Paint the whole decoration for each piece in the block painter.

### Done when

- every test of [tests/css-multicol-decoration-clone.txt](tests/css-multicol-decoration-clone.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- `webkit/Source/WebCore/paint/g5/b3/`
