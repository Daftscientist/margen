# Columns: borders, backgrounds and clone on a box that is split

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-break-decoration-clone`. Group 196, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 47 (47 WPT reftests); the list is [tests/css-break-decoration-clone.txt](tests/css-break-decoration-clone.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxpaint` |
| Effort estimate | 5 days |
| Status | started (2026-12-23, `gap-css-e`): `box-decoration-break` is read under its standard name, and 2 of 47 pass, both with inline boxes |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 22, 107 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Most of these tests use `box-decoration-break: clone`, which works for inline boxes only: a block that is split has its border and padding cut at the break. The others split a border, a shadow or a background image, which is painted for the whole box and then cut, or for each piece by mistake.

Examples: `css/css-break/avoid-border-break.html`, `css/css-break/box-decoration-break-clone-015.html`.

### Brief

1. Reserve the cloned border and padding at each break.
2. Paint the decoration of each piece for `clone`, and one decoration over all the pieces for `slice`.

### Done when

- every test of [tests/css-break-decoration-clone.txt](tests/css-break-decoration-clone.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- `webkit/Source/WebCore/paint/g5/b3/`
- tests next to the code you change, and this brief if the cause turns out to be different
