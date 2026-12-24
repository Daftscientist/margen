# Flexbox: an item with a small width counts with its content in the size of its container

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-flexbox-content-contributions`. Opened by the package `gap-layout-f` (2026-12-23) with tests of earlier groups that still fail for a cause of their own.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/css-flexbox-content-contributions.txt](tests/css-flexbox-content-contributions.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the test, its reference and the engine code were read, and the page was compared with Chrome) |

### Cause

The tests ask for the size of a flex container with `width: max-content` or `min-content`, or the same for its height. An item has `width: 0.4ch` and content that is wider. CSS Flexbox lets such an item count with the larger of the two when it can grow or shrink, so the container is as wide as the content. WebKit and Chrome let the item count with its `width`, and both fail these two tests with the same boxes.

### Brief

This is a choice, not a defect: [the decision](../../DECISIONS.md) is to stay with WebKit and Chrome, because every page with a narrow item in a container that shrinks to fit would change. If the browsers follow the specification, the place to change is `mainSizeContributions` in `webkit/Source/WebCore/layout/algorithms/g5/f/RenderFlexibleBoxLayout.cpp`, which has the parts of the rule that browsers do. `css/css-flexbox/intrinsic-size/row-compat-001.html` must go on passing.

### Done when

- every test of [tests/css-flexbox-content-contributions.txt](tests/css-flexbox-content-contributions.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/f/`
