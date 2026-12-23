# Gradients: wide colours, none components, hue interpolation, a single stop

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-gradients`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 14 (14 WPT reftests); the list is [tests/paint-gradients.txt](tests/paint-gradients.txt) |
| First goal (stage) | paint |
| Crates | `pixpaint` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 12 of 14 pass. |

### Cause

Stops outside of sRGB were clipped before they were interpolated, `none` counted as 0, and gradients that are linear in Display P3 were interpolated in another space.

### Brief

Stops go to Skia as extended sRGB numbers, and a component that is `none` takes the value of its neighbour.

What remains: `gradient-longer-hue-lch-006` (40 pixels, by one level) and `gradient-infinity-003` (a radial gradient whose centre is infinitely far away has to be its last colour).

### Done when

- every test of [tests/paint-gradients.txt](tests/paint-gradients.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/pixpaint/native/Source/WebCore/platform/graphics/skia/`
