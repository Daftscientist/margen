# Containment: counters, skipped content, and will-change

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-containment`. Group 204, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 16 (16 WPT reftests); the list is [tests/css-containment.txt](tests/css-containment.txt) |
| First goal (stage) | style |
| Crates | `stylecompose`, `rendertree` |
| Effort estimate | 2 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

With `contain: style`, a counter that the element sets on itself should be seen by its own generated content, and is not (6 tests). The others are the sizes of skipped content and boxes that `will-change` should position.

Examples: `css/css-contain/contain-layout-baseline-006.html`, `css/css-contain/content-visibility/content-visibility-auto-svg-text.html`.

### Brief

1. Keep the scope of a contained counter at the element, not its first child.
2. Then take the other ten one by one.

### Done when

- every test of [tests/css-containment.txt](tests/css-containment.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/stylecompose/native/Source/WebCore/stylecompose/`
- `crates/rendertree/native/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different
