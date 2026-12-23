# corner-shape (CSS Borders 4)

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-corner-shape`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 56 (56 WPT reftests); the list is [tests/css-corner-shape.txt](tests/css-corner-shape.txt) |
| First goal (stage) | paint |
| Crates | `rendertree`, `paintcompose`, `paintlist` |
| Effort estimate | 4 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 24 of 56 pass with the package's changes outside its paths, 0 without them. |

### Cause

The property was behind a setting that is off. With the setting on, the shapes of shadows, outlines and inner edges are not those of the current draft.

### Brief

The setting `CSSCornerShapeEnabled` makes the first tests pass, together with two fixes in painting: opposite concave corners are scaled so that they do not overlap, and the area where the inner edge leaves the box is not border.

What remains, all in the shape that `BorderShape` makes:

| Tests | Cause |
|---|---|
| `inner-corner-collapse*`, `inner-corner-intersection*`, `corner-shape-img-border`, `corner-shape-svg-border` | An inner edge whose corners cross has to become empty or be cut where they cross. |
| `*-outset`, `corner-shape-box-shadow-spread-*`, `corner-shape-outline-offset-*`, `corner-shape-overflow-clip-margin` | The outer edge of an outline, a shadow or a clip margin has to keep an even distance to the corner. Its radii only grow. |
| `corner-shape-outline-negative-offset-*`, `corner-shape-outline-auto-002`, `-003` | The same for an outline inside the box. |
| `corner-shape-inset-shadow`, `corner-shape-backdrop-filter*`, `corner-shape-offset-path-coord-box-*` | The hole of the shadow, the backdrop filter and `offset-path` use plain corners. |
| `corner-shorthand-rendering` | The `corner` shorthand is not parsed (`cssparse`). |
| `corner-shape-opposite-scale-notch`, `corner-shape-superellipse-negative-100` | Rounding: 1 and 3 levels. |

### Done when

- every test of [tests/css-corner-shape.txt](tests/css-corner-shape.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/BorderShape.cpp`
- `crates/internal/gfxtypes/native/Source/WebCore/platform/graphics/CornerShapeUtilities.cpp`
