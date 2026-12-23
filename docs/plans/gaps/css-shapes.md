# shape-outside: shape(), path(), and boxes with margins

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-shapes`. Group 191, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 17 (17 WPT reftests); the list is [tests/css-shapes.txt](tests/css-shapes.txt) |
| First goal (stage) | layout |
| Crates | `cssstyle`, `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

`shape-outside` drops `path()` and `shape()` when the style is computed (`StyleShapeOutside+Conversion.cpp` has a note for it; 8 tests). With a shape box and margins, the float area is off by the margin. Gradients as shapes differ slightly.

Examples: `css/css-shapes/shape-outside/formatting-context/shape-outside-formatting-context.tentative.html`, `css/css-shapes/shape-outside/shape-image/shape-image-024.html`.

### Brief

1. Turn the path into line segments and build the shape from them.
2. Check the reference box in the tests with margins.

### Done when

- every test of [tests/css-shapes.txt](tests/css-shapes.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/conversion/StyleShapeOutside+Conversion.cpp`
- `webkit/Source/WebCore/rendering/shapes/LayoutShape.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
