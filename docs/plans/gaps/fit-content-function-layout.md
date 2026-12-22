# fit-content() and stretch(): the argument in layout

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-fit-content-function-layout`. Opened by the package `gap-css-c` (2026-12-22), which made the values of [css-fit-content-function](css-fit-content-function.md) parse and compute.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/fit-content-function-layout.txt](tests/fit-content-function-layout.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `svgdom` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests and engine code read) |

### Cause

[CSS Sizing 4](https://drafts.csswg.org/css-sizing-4/#funcdef-width-fit-content) sizes a box with `fit-content(100px)` as `min(max-content, max(min-content, 100px))`, and one with `stretch(100px)` so that its margin box is 100px. The computed value keeps the argument (`tryFunctionArgument()` in `StylePrimitiveNumericOrKeyword.h`), but layout asks only `isFitContent()` and `isStretch()`, so it sizes the box against the available space as the keywords do. Two 60px inline blocks in a `fit-content(100px)` flex item stay on one line and make it 120px wide, where the reference is 100px.

Both reftests fail before and after `gap-css-c`: the values used to be rejected, and are now sized as the keywords.

### Brief

1. Find the code that sizes a box from `fit-content` and `stretch` (the callers of `isFitContent()` and `isStretch()`: block, flex, positioned and replaced sizing), and use the argument in place of the available space where there is one. A percentage resolves against the containing block, as in the plain `<length-percentage>`.
2. `stretch(<length-percentage>)` is the size of the margin box whatever `box-sizing` says.
3. `css/css-sizing` of the pinned WPT revision has about twenty reftests of the function (`fit-content-length-percentage-*.html`). They are not enrolled in `tests/wpt`; enrol the ones that need no script with this package.

### Done when

- every test of [tests/fit-content-function-layout.txt](tests/fit-content-function-layout.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; the row in `docs/STUBS.md` is updated; `scripts/check-doc-links.py` passes

### May edit

- the sizing code found in step 1, in `crates/boxlayout/native/Source/WebCore/layout/`, `crates/rendertree/native/Source/WebCore/rendering/` and `webkit/Source/WebCore/`
- `tests/wpt/` for the enrolment
