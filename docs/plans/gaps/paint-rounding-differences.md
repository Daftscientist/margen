# Pages that differ from their reference by rounding or edge antialiasing

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-rounding-differences`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 17 (17 WPT reftests); the list is [tests/paint-rounding-differences.txt](tests/paint-rounding-differences.txt) |
| First goal (stage) | paint |
| Crates | `pixpaint` |
| Effort estimate | 4 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |

### Cause

The page and its reference reach the same picture in two ways, and 8-bit layers or antialiased edges round differently: most differ by one or two levels.

### Brief

Look at them together, as one question: whether a layer that is only translucent should be painted without 8-bit steps in between (for example with a half-float layer, or by folding the opacity into the paint when the layer holds one shape). Do not widen the tolerance of a test.

`mix-blend-mode-blended-element-overflow-hidden-and-border-radius` was also missing the background in its corners. That is fixed; 6 edge pixels remain.

### Done when

- every test of [tests/paint-rounding-differences.txt](tests/paint-rounding-differences.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/pixpaint/native/Source/WebCore/platform/graphics/skia/`
