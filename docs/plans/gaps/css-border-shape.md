# border-shape (CSS Borders 4)

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-border-shape`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 35 (35 WPT reftests); the list is [tests/css-border-shape.txt](tests/css-border-shape.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `rendertree`, `paintcompose` |
| Effort estimate | 8 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |

### Cause

The property is not in WebKit 2.54.3: it is not parsed, so the boxes keep their rectangular borders.

### Brief

1. Parse `border-shape: none | [ <basic-shape> <geometry-box>? ]{1,2}` and store it like `clip-path` (`cssparse`, `cssstyle`).
2. Give `BorderShape` a form that is made of one or two paths. One shape is stroked with the border's width, two shapes are the outer and the inner edge.
3. Painting asks `BorderShape` for backgrounds, borders, shadows, outlines and overflow clips already, so most of it follows. Look first whether later WebKit releases have the property and port it.

### Done when

- every test of [tests/css-border-shape.txt](tests/css-border-shape.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/`
- `crates/cssstyle/`
- `crates/rendertree/native/Source/WebCore/rendering/BorderShape.cpp`
