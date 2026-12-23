# Anchor positioning: transforms, columns, and interestfor

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-anchor-position-other`. Group 216, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 22 (22 WPT reftests); the list is [tests/css-anchor-position-other.txt](tests/css-anchor-position-other.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `cssstyle` |
| Effort estimate | 4 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |

### Cause

Anchors that are transformed or split between columns are measured without the transform or as one box; `position-area` outside the containing block is placed differently; and seven or eight tests need the `interestfor` attribute and its pseudo-elements, which do not exist.

Examples: `css/css-anchor-position/anchor-position-inline-004.html`, `css/css-anchor-position/position-visibility-anchor-valid-001.html`.

### Brief

1. Measure a transformed anchor by the box around its transformed corners.
2. Record the `interestfor` tests as a separate feature.

### Done when

- every test of [tests/css-anchor-position-other.txt](tests/css-anchor-position-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/`
- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
