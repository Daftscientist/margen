# fit-content() and stretch() in every kind of layout

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-size-functions`. Group 186, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 52 (52 WPT reftests); the list is [tests/css-size-functions.txt](tests/css-size-functions.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `svgdom`, `rendertree` |
| Effort estimate | 4 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 17, 100 in the [conformance gap list](../conformance-gaps.md) |

### Cause

The functions parse and compute (group 17). In layout the argument is not used, which group 100 found for two tests and these show for all kinds of boxes: `fit-content(50px)` acts as `fit-content`.

Examples: `css/css-sizing/fit-content-length-percentage-001.html`, `css/css-sizing/stretch-function-block-size-001.html`.

### Brief

1. Carry the argument to the code that computes the used size.
2. Check blocks, positioned boxes, flex and grid items and minimum and maximum sizes.

### Done when

- every test of [tests/css-size-functions.txt](tests/css-size-functions.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/svgdom/native/Source/WebCore/style/values/sizing/`
- `crates/rendertree/native/Source/WebCore/rendering/RenderBox.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
